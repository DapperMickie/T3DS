/* T3 uses ordinary HTTP inside the end-to-end encrypted tailnet. Never
   follow a redirect with credentials, or send them to a DNS/LAN target. */
#if !defined(T3DS_SIM) || defined(T3DS_TEST_HTTP)
#include <zlib.h>

typedef struct {
    ts3ds_conn *conn;
    size_t unread,produced;
    bool gzip,done;
    z_stream z;
    u8 compressed[8192];
} MobileBody;

static size_t readMobileBody(void *out,size_t cap,void *opaque){
    MobileBody *b=opaque;
    if(b->done)return 0;
    if(!b->gzip){
        if(cap>b->unread)cap=b->unread;
        if(!transfer(b->conn,out,cap,false))return (size_t)-1;
        b->unread-=cap;b->done=b->unread==0;
        return cap;
    }
    b->z.next_out=out;b->z.avail_out=cap;
    while(b->z.avail_out){
        if(!b->z.avail_in&&b->unread){
            size_t n=b->unread<sizeof b->compressed?b->unread:sizeof b->compressed;
            if(!transfer(b->conn,b->compressed,n,false))return (size_t)-1;
            b->unread-=n;b->z.next_in=b->compressed;b->z.avail_in=n;
        }
        int rc=inflate(&b->z,Z_NO_FLUSH);
        if(rc==Z_STREAM_END){b->done=true;break;}
        if(rc!=Z_OK)return (size_t)-1;
    }
    size_t n=cap-b->z.avail_out;
    b->produced+=n;
    return b->produced>8*1024*1024?(size_t)-1:n;
}

static json_t *mobileHttp(const Host *h,const char *bearer,const char *form,int *code){
    *code=0;
    if(!isTailAddress(h->ip)||!h->port||h->port>65535)return NULL;
    char header[2048];
    int n=form?snprintf(header,sizeof header,
        "POST /oauth/token HTTP/1.1\r\nHost: %s:%u\r\nUser-Agent: T3DS\r\n"
        "Content-Type: application/x-www-form-urlencoded\r\nAccept: application/json\r\n"
        "Connection: close\r\nContent-Length: %u\r\n\r\n",h->ip,h->port,(unsigned)strlen(form)):
        snprintf(header,sizeof header,
        "GET /api/orchestration/shell?compactShell=1&omitIdleSubagents=1 HTTP/1.1\r\nHost: %s:%u\r\n"
        "Authorization: Bearer %s\r\nx-t3-orchestration-protocol: 2\r\nAccept-Encoding: gzip\r\n"
        "User-Agent: T3DS\r\nConnection: close\r\n\r\n",h->ip,h->port,bearer);
    ts3ds_conn *c=NULL;
    bool ok=n>0&&n<(int)sizeof header&&ts3ds_dial_tcp(node,h->ip,h->port,&c)==TS3DS_OK&&
            transfer(c,header,n,true)&&(!form||transfer(c,(char*)form,strlen(form),true));
    wipeBytes(header,sizeof header);
    json_t *v=NULL;
    char incoming[8192];
    size_t used=0;
    u64 limit=osGetTime()+45000;
    while(ok&&used<sizeof incoming-1&&osGetTime()<limit&&keepWaiting()){
        ts3ds_poll(node);
        ssize_t got=ts3ds_conn_read(c,incoming+used,sizeof incoming-1-used);
        if(got==TS3DS_ERR_AGAIN){svcSleepThread(3000000);continue;}
        if(got<=0)break;
        used+=got;incoming[used]=0;
        char *payload=strstr(incoming,"\r\n\r\n");
        if(!payload)continue;
        *payload=0;payload+=4;
        if(sscanf(incoming,"HTTP/1.%*d %3d",code)!=1)break;
        char *cl=strcasestr(incoming,"\r\ncontent-length:");
        if(!cl||strcasestr(incoming,"\r\ntransfer-encoding:"))break;
        size_t len=strtoul(cl+strlen("\r\ncontent-length:"),NULL,10);
        size_t have=used-(size_t)(payload-incoming);
        if(!len||have>len||len>(form?16384:8*1024*1024))break;
        MobileBody b={.conn=c,.unread=len-have,.gzip=strcasestr(incoming,"\r\ncontent-encoding: gzip")!=NULL};
        if(b.gzip){
            b.z.next_in=(u8*)payload;b.z.avail_in=have;
            if(inflateInit2(&b.z,16+MAX_WBITS)!=Z_OK)break;
            v=json_load_callback(readMobileBody,&b,0,NULL);
            if(!b.done||b.unread||b.z.avail_in){json_decref(v);v=NULL;}
            inflateEnd(&b.z);
        }else{
            char *raw=malloc(len);
            if(!raw)break;
            memcpy(raw,payload,have);
            if(transfer(c,raw+have,len-have,false))v=json_loadb(raw,len,0,NULL);
            if(form)wipeBytes(raw,len);
            free(raw);
        }
        break;
    }
    wipeBytes(incoming,sizeof incoming);
    if(c)ts3ds_conn_close(c);
    return v;
}
#endif
