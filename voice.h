#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
static const char roots[]=
#include "roots.inc"
;
static char transcript[2049];
static int voiceRng(void *ctx,unsigned char *p,size_t n){
    (void)ctx;return R_FAILED(sslcGenerateRandomData(p,n))?-1:0;
}
static int voiceSend(void *c,const unsigned char *p,size_t n){
    int r=ts3ds_conn_write(c,p,n);
    return r==TS3DS_ERR_AGAIN?MBEDTLS_ERR_SSL_WANT_WRITE:r;
}
static int voiceRead(void *c,unsigned char *p,size_t n){
    int r=ts3ds_conn_read(c,p,n);
    return r==TS3DS_ERR_AGAIN?MBEDTLS_ERR_SSL_WANT_READ:r;
}
static bool voiceWait(int rc,u64 until){
    if(osGetTime()>until || (rc!=MBEDTLS_ERR_SSL_WANT_READ && rc!=MBEDTLS_ERR_SSL_WANT_WRITE))return false;
    ts3ds_poll(node);svcSleepThread(2000000);return true;
}
static bool voiceWrite(mbedtls_ssl_context *tls,const void *data,size_t n,u64 until){
    const unsigned char *p=data;
    while(n){
        ts3ds_poll(node);
        int rc=mbedtls_ssl_write(tls,p,n>8192?8192:n);
        if(rc>0){n-=rc;p+=rc;}
        else if(!voiceWait(rc,until))return false;
    }
    return true;
}
// Called only after disconnectLive(), with no outstanding TCP handles.
// Reuse the registered identity. Never consume a second registration key.
static bool reconnectVoice(ts3ds_path_policy policy){
    ts3ds_config cfg;
    ts3ds_config_init(&cfg);
    cfg.max_peers=32;
    cfg.hostname="t3ds";
    cfg.state_path=DIR3 "node.state";
    cfg.path_policy=policy;
    ts3ds *fresh=ts3ds_new(&cfg);
    if(!fresh)return false;
    ts3ds_close(node);
    node=fresh;
    return ts3ds_up(node)==TS3DS_OK;
}
static bool transcribe(u8 *samples,u32 bytes){
    char ip[16],host[128],model[96],lang[12],key[512]={0};
    unsigned port;struct in_addr addr;
    FILE *f=fopen(DIR3 "voice.cfg","r");
    int fields=f?fscanf(f,"%15s %127s %u %95s %11s %511s",ip,host,&port,model,lang,key):0;
    if(f)fclose(f);
    if(fields!=6||port>65535||!inet_aton(ip,&addr)||(ntohl(addr.s_addr)>>22)!=401){
        strcpy(status,"Check voice.cfg");return false;
    }
    bool ok=false;
    ts3ds_conn *c=NULL;
    mbedtls_ssl_context tls;mbedtls_ssl_init(&tls);
    mbedtls_ssl_config cfg;mbedtls_ssl_config_init(&cfg);
    mbedtls_x509_crt ca;mbedtls_x509_crt_init(&ca);
    bool relay=false;
    for(int attempt=0;attempt<2;attempt++){
        int dial=ts3ds_dial_tcp(node,ip,port,&c);
        if(dial==TS3DS_OK)break;
        const char *why=ts3ds_last_error(node);
        if(!why)why="";
        const char *reason=
            strstr(why,"is not present in the")?"not in peer list":
            strstr(why,"not ready")?"relay not ready":
            strstr(why,"reset")?"TCP reset":
            strstr(why,"failed to add")?"peer limit":
            dial==TS3DS_ERR_MEMORY?"low memory":
            dial==TS3DS_ERR_STATE?"offline":
            strstr(why,"refused")?"port refused":
            strstr(why,"DERP")?"relay failed":
            dial==TS3DS_ERR_TIMEOUT?"timeout":"TCP failed";
        snprintf(status,sizeof status,"Voice: %s (%d)",reason,dial);
        if(attempt || dial==TS3DS_ERR_MEMORY)goto done;
        notice("Reconnecting via relay...");
        relay=true;
        if(!reconnectVoice(TS3DS_PATH_DERP)){
            strcpy(status,"Voice: relay login failed");
            goto done;
        }
    }
    strcpy(status,"Voice TLS failed. Check clock");
    if(mbedtls_x509_crt_parse(&ca,(const unsigned char*)roots,sizeof roots) ||
       mbedtls_ssl_config_defaults(&cfg,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT))goto done;
    mbedtls_ssl_conf_authmode(&cfg,MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&cfg,&ca,NULL);
    mbedtls_ssl_conf_rng(&cfg,voiceRng,NULL);
    if(mbedtls_ssl_setup(&tls,&cfg)||mbedtls_ssl_set_hostname(&tls,host))goto done;
    mbedtls_ssl_set_bio(&tls,c,voiceSend,voiceRead,NULL);
    u64 until=osGetTime()+90000;
    int rc;
    while((rc=mbedtls_ssl_handshake(&tls))!=0)if(!voiceWait(rc,until))goto done;
    char pre[600],header[1024];
    const char end[]="\r\n--T3DS--\r\n";
    int n=snprintf(pre,sizeof pre,"--T3DS\r\nContent-Disposition: form-data; name=\"model\"\r\n\r\n%s\r\n--T3DS\r\nContent-Disposition: form-data; name=\"language\"\r\n\r\n%s\r\n--T3DS\r\nContent-Disposition: form-data; name=\"file\"; filename=\"mic.wav\"\r\nContent-Type: audio/wav\r\n\r\n",model,lang);
    int h=snprintf(header,sizeof header,"POST /v1/audio/transcriptions HTTP/1.1\r\nHost: %s:%u\r\nAuthorization: Bearer %s\r\nContent-Type: multipart/form-data; boundary=T3DS\r\nConnection: close\r\nContent-Length: %u\r\n\r\n",host,port,key,(unsigned)(n+44+bytes+sizeof end-1));
    u32 wav[]={0x46464952,36+bytes,0x45564157,0x20746d66,16,0x00010001,16364,32728,0x00100002,0x61746164,bytes};
    strcpy(status,"Transcription failed");
    if(!voiceWrite(&tls,header,h,until)||!voiceWrite(&tls,pre,n,until)||!voiceWrite(&tls,wav,44,until)||
       !voiceWrite(&tls,samples,bytes,until)||!voiceWrite(&tls,end,sizeof end-1,until))goto done;
    size_t used=0;
    while(used<32767){
        rc=mbedtls_ssl_read(&tls,(unsigned char*)wire+used,32767-used);
        if(rc<=0){if(voiceWait(rc,until))continue;break;}
        used+=rc;wire[used]=0;
        char *payload=strstr(wire,"\r\n\r\n");
        if(!payload)continue;
        if(atoi(wire+9)!=200){snprintf(status,sizeof status,"Voice HTTP %d",atoi(wire+9));break;}
        json_t *response=json_loads(payload+4,0,NULL);
        if(!response)continue;
        const char *s=str(response,"text");
        if(!*s)strcpy(status,"No speech detected");
        else if(strlen(s)>512)strcpy(status,"Try a shorter message");
        else{strcpy(transcript,s);status[0]=0;ok=true;}
        json_decref(response);break;
    }
done:
    mbedtls_ssl_free(&tls);mbedtls_ssl_config_free(&cfg);mbedtls_x509_crt_free(&ca);
    if(c)ts3ds_conn_close(c);
    memset(key,0,sizeof key);
    if(relay){
        notice("Restoring chat...");
        if(!reconnectVoice(TS3DS_PATH_AUTO))
            strcpy(status,"Restart T3DS to reconnect");
    }
    return ok;
}
static bool dictate(void){
    const u32 capacity=1024*1024;
    u8 *buf=memalign(4096,capacity);
    if(!buf||R_FAILED(micInit(buf,capacity))){free(buf);strcpy(status,"Microphone unavailable");return false;}
    bool cancel=false;
    u32 bytes=0;
    if(R_SUCCEEDED(MICU_StartSampling(MICU_ENCODING_PCM16_SIGNED,MICU_SAMPLE_RATE_16360,0,micGetSampleDataSize(),false))){
        notice("Recording  /  A finish   B cancel");
        u64 until=osGetTime()+30000;
        while(osGetTime()<until){
            if(!aptMainLoop()){cancel=true;break;}
            hidScanInput();u32 k=hidKeysDown();
            if(k&(KEY_B|KEY_START)){cancel=true;break;}
            if(k&(KEY_A|KEY_TOUCH))break;
            ts3ds_poll(node);gspWaitForVBlank();
        }
        MICU_StopSampling();bytes=micGetLastSampleOffset()&~1u;
    }
    micExit();
    bool ok=false;
    if(!cancel && bytes>6000 && bytes<=capacity){
        notice("Transcribing Dutch...");
        ok=transcribe(buf,bytes);
    }else if(!cancel)strcpy(status,"No audio recorded");
    memset(buf,0,capacity);free(buf);return ok;
}
