/* T3's device hub has a dedicated input socket beside the screenshot
   connection. Never interpret a button in Watch as remote input. */
static struct {
    bool ios,admitted,unavailable,failed,pressed,pad;
    int orientation,px,py,tx,ty;
    char typing[513];size_t index;
    u64 deadline,lastMotion;
#ifndef T3DS_SIM
    ts3ds_conn *conn;
    wslay_event_context_ptr stream;
    char http[6144],accept[32];
    size_t sent,total,used,readAt,budget;
#else
    char event[340];int tag,packets;
#endif
} deviceBus;
static bool deviceReady(void){
    return preview.active&&preview.device&&preview.interactive&&preview.ready&&!preview.error&&
           deviceBus.admitted&&!deviceBus.unavailable&&!deviceBus.failed;
}
static void deviceClear(void){
#ifndef T3DS_SIM
    if(deviceBus.stream)wslay_event_context_free(deviceBus.stream);
    if(deviceBus.conn)ts3ds_conn_close(deviceBus.conn);
#endif
    memset(&deviceBus,0,sizeof deviceBus);
}
static void deviceFailed(void){
    deviceClear();deviceBus.failed=true;preview.dirty=true;
}
static bool deviceSend(int tag,json_t *object){
    char *value=deviceReady()?json_dumps(object,JSON_COMPACT):NULL;
    json_decref(object);if(!value)return false;
    bool ok=true;
#ifdef T3DS_SIM
    deviceBus.tag=tag;deviceBus.packets++;COPY(deviceBus.event,value);
#else
    unsigned char data[2100];size_t n=strlen(value);
    if(n>=sizeof data-1||!deviceBus.stream||wslay_event_get_queued_msg_count(deviceBus.stream)>80)ok=false;
    else{
        data[0]=(unsigned char)tag;memcpy(data+1,value,n);
        struct wslay_event_msg msg={deviceBus.ios?WSLAY_BINARY_FRAME:WSLAY_TEXT_FRAME,
                                    data+(deviceBus.ios?0:1),n+(deviceBus.ios?1:0)};
        ok=!wslay_event_queue_msg(deviceBus.stream,&msg)&&!wslay_event_send(deviceBus.stream);
        memset(data,0,sizeof data);
    }
#endif
    memset(value,0,strlen(value));free(value);
    if(!ok){deviceFailed();return false;}
#ifndef T3DS_SIM
    if(!preview.conn)preview.next=osGetTime()+150;
#endif
    return true;
}
static void deviceTouch(const char *phase,int x,int y){
    if(!deviceReady())return;
    if(x<0)x=0;
    if(y<0)y=0;
    if(x>10000)x=10000;
    if(y>10000)y=10000;
    if(deviceBus.pressed&&!strcmp(phase,"begin"))return;
    if(!deviceBus.pressed&&strcmp(phase,"begin"))return;
    deviceBus.px=x;deviceBus.py=y;deviceBus.pressed=strcmp(phase,"end")!=0;
    double a=x/10000.,b=y/10000.;
    if(deviceBus.ios){
        double rawX=deviceBus.orientation==1?b:deviceBus.orientation==2?1-b:deviceBus.orientation==3?1-a:a;
        double rawY=deviceBus.orientation==1?1-a:deviceBus.orientation==2?a:deviceBus.orientation==3?1-b:b;
        deviceSend(3,json_pack("{s:s,s:f,s:f}","type",phase,"x",rawX,"y",rawY));
    }else{
        const char *action=!strcmp(phase,"begin")?"down":!strcmp(phase,"move")?"move":"up";
        deviceSend(0,json_pack("{s:s,s:s,s:f,s:f}","type","touch","action",action,"x",a,"y",b));
    }
}
#ifndef T3DS_SIM
static bool previewEncode(char *out,const char *id);
static ssize_t deviceRead(wslay_event_context_ptr ctx,uint8_t *p,size_t n,int flags,void *arg){
    (void)flags;
    if(deviceBus.readAt<deviceBus.used){
        if(n>deviceBus.used-deviceBus.readAt)n=deviceBus.used-deviceBus.readAt;
        memcpy(p,deviceBus.http+deviceBus.readAt,n);deviceBus.readAt+=n;return n;
    }
    if(!deviceBus.budget)return ioResult(ctx,TS3DS_ERR_AGAIN);
    if(n>deviceBus.budget)n=deviceBus.budget;
    ssize_t got=ts3ds_conn_read(arg,p,n);
    if(got>0)deviceBus.budget-=got;
    return ioResult(ctx,got);
}
static void devicePacket(wslay_event_context_ptr ctx,const struct wslay_event_on_msg_recv_arg *m,void *arg){
    (void)ctx;(void)arg;
    if(m->opcode==WSLAY_CONNECTION_CLOSE){deviceBus.failed=true;return;}
    if(!deviceBus.ios||m->opcode!=WSLAY_BINARY_FRAME||!m->msg_length)return;
    if(m->msg[0]==0x83){deviceBus.admitted=true;preview.dirty=true;return;}
    if(m->msg[0]!=0x82)return;
    json_t *v=json_loadb((char*)m->msg+1,m->msg_length-1,0,NULL);
    if(!v)return;
    deviceBus.unavailable=json_is_true(GET(v,"inputUnavailable"));
    const char *s=str(v,"orientation");
    deviceBus.orientation=json_integer_value(GET(v,"width"))>json_integer_value(GET(v,"height"))?0:
         !strcmp(s,"landscape_left")?1:!strcmp(s,"landscape_right")?2:!strcmp(s,"portrait_upside_down")?3:0;
    if(deviceBus.unavailable){deviceBus.pressed=false;deviceBus.pad=false;}
    json_decref(v);preview.dirty=true;
}
static bool deviceConnect(const char *owner,const char *id){
    char host[3*THREAD_CAP],device[3*THREAD_CAP],challenge[80];
    unsigned char nonce[16],key[28],hash[20];size_t n;
    if(!previewEncode(host,owner)||!previewEncode(device,id)||!liveKeys[current][0]||
       strpbrk(liveKeys[current],"\r\n")||strpbrk(hosts[current].ip,"\r\n"))return false;
    if(maskFrame(NULL,nonce,sizeof nonce,NULL)||mbedtls_base64_encode(key,sizeof key,&n,nonce,sizeof nonce))return false;
    snprintf(challenge,sizeof challenge,"%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11",key);
    if(mbedtls_sha1_ret((unsigned char*)challenge,strlen(challenge),hash)||
       mbedtls_base64_encode((unsigned char*)deviceBus.accept,sizeof deviceBus.accept,&n,hash,sizeof hash))return false;
    Host *h=&hosts[current];
    int len=snprintf(deviceBus.http,sizeof deviceBus.http,"GET /api/device-hub/vendor/%s/ws?device=%s%s&hostId=%s HTTP/1.1\r\n"
       "Host: %s:%u\r\nAuthorization: Bearer %s\r\nConnection: Upgrade\r\nUpgrade: websocket\r\n"
       "Sec-WebSocket-Version: 13\r\nSec-WebSocket-Key: %s\r\n\r\n",
       deviceBus.ios?"serve-sim/helper":"serve-emu",device,deviceBus.ios?"":"&video=0",host,h->ip,h->port,liveKeys[current],key);
    if(len<=0||len>=(int)sizeof deviceBus.http)return false;
    deviceBus.total=len;deviceBus.deadline=osGetTime()+16000;
    return ts3ds_dial_tcp(node,h->ip,h->port,&deviceBus.conn)==TS3DS_OK;
}
static bool devicePump(void){
    if(!deviceBus.conn||deviceBus.failed)return false;
    if(!deviceBus.admitted&&osGetTime()>deviceBus.deadline)return false;
    if(deviceBus.sent<deviceBus.total){
        ssize_t n=ts3ds_conn_write(deviceBus.conn,deviceBus.http+deviceBus.sent,deviceBus.total-deviceBus.sent);
        if(n==TS3DS_ERR_AGAIN)return true;
        if(n<=0)return false;
        deviceBus.sent+=n;
        if(deviceBus.sent==deviceBus.total)memset(deviceBus.http,0,sizeof deviceBus.http);
        return true;
    }
    if(!deviceBus.stream){
        size_t room=sizeof deviceBus.http-deviceBus.used-1;if(!room)return false;
        ssize_t n=ts3ds_conn_read(deviceBus.conn,deviceBus.http+deviceBus.used,room);
        if(n==TS3DS_ERR_AGAIN)return true;
        if(n<=0)return false;
        deviceBus.used+=n;
        char *end=strstr(deviceBus.http,"\r\n\r\n");if(!end)return true;
        deviceBus.readAt=end-deviceBus.http+4;*end=0;
        if(strncmp(deviceBus.http,"HTTP/1.1 101 ",13))return false;
        char *proof=strcasestr(deviceBus.http,"\r\nSec-WebSocket-Accept:");if(!proof)return false;
        proof+=strlen("\r\nSec-WebSocket-Accept:");proof+=strspn(proof," \t");proof[strcspn(proof,"\r\n")]=0;
        if(strcmp(proof,deviceBus.accept))return false;
        const struct wslay_event_callbacks cb={.recv_callback=deviceRead,.send_callback=sendFrame,
                 .genmask_callback=maskFrame,.on_msg_recv_callback=devicePacket};
        if(wslay_event_context_client_init(&deviceBus.stream,&cb,deviceBus.conn))return false;
        wslay_event_config_set_max_recv_msg_length(deviceBus.stream,65536);
        deviceBus.admitted=!deviceBus.ios;preview.dirty=true;
    }
    deviceBus.budget=16384;
    return !wslay_event_recv(deviceBus.stream)&&!wslay_event_send(deviceBus.stream)&&
           wslay_event_want_read(deviceBus.stream)&&!deviceBus.failed;
}
#endif
static void deviceStart(const char *host,const char *device,const char *platform){
    deviceClear();deviceBus.ios=!strcmp(platform,"ios");deviceBus.px=deviceBus.py=5000;
#ifdef T3DS_SIM
    (void)host;(void)device;deviceBus.admitted=true;
#else
    if(!deviceConnect(host,device))deviceFailed();
#endif
}
