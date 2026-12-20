/* Include after live.h. Call previewTick once per main loop after ts3ds_poll.
   All transport state belongs to this viewer, never the RPC socket. */
enum { VIEW_FREE,VIEW_ME,VIEW_AGENT,VIEW_OTHER };
static struct {
    bool active,device,ready,dirty;
    bool interactive,controlKnown,canOperate,down,drag,pointing;
    int owner,vw,vh,fw,fh,x,y,tx,ty,prevX,prevY,menuIndex;
    json_int_t generation;
    json_t *menu,*dialog;
    int dialogLine;
    bool dialogAccept,dialogSent;
    char prompt[2049];
    u64 hintUntil;
    char hint[96];
    int host;
    const char *error;
    u16 pixels[400*240];
#ifndef T3DS_SIM
    ts3ds_conn *conn;
    wslay_event_context_ptr stream;
    char path[2048],http[8192],accept[32];
    size_t sent,length,offset,used,budget;
    unsigned char *body;
    size_t received,expected;
    u64 deadline,next;
#endif
} preview;

#ifndef T3DS_SIM
#include <setjmp.h>
#include <jpeglib.h>
#include <png.h>

static void previewRelease(void){
    if(preview.stream)wslay_event_context_free(preview.stream);
    if(preview.conn)ts3ds_conn_close(preview.conn);
    free(preview.body);
    preview.stream=NULL;preview.conn=NULL;preview.body=NULL;
    memset(preview.http,0,sizeof preview.http);
    preview.sent=preview.length=preview.offset=preview.used=preview.received=preview.expected=0;
}
#endif
#include "device-wire.h"
static void previewStop(void){
    if(deviceBus.pressed)deviceTouch("end",deviceBus.px,deviceBus.py);
    deviceClear();
#ifndef T3DS_SIM
    previewRelease();
#endif
    json_decref(preview.menu);
    json_decref(preview.dialog);
    memset(&preview,0,sizeof preview);
}
static void previewFail(const char *reason){
    preview.error=reason;preview.dirty=true;preview.ready=false;
    preview.down=false;json_decref(preview.menu);preview.menu=NULL;
}
#include "browser-stream.h"
#ifdef T3DS_SIM
#include "sim/preview-fixtures.h"
#else
/* Decode one scanline at a time. No full-size phone framebuffer. */
typedef struct {
    unsigned width,height,w,h,y;
    unsigned char row[4096*3];
} PreviewScale;
static bool previewSize(PreviewScale *s,unsigned w,unsigned h){
    if(!w||!h||w>4096||h>4096||w*h>9000000)return false;
    s->width=w;s->height=h;s->y=0;
    s->w=w*240>h*400?400:w*240/h;
    s->h=w*240>h*400?h*400/w:240;
    if((int)s->w!=preview.fw||(int)s->h!=preview.fh)memset(preview.pixels,0,sizeof preview.pixels);
    preview.fw=s->w;preview.fh=s->h;
    return s->w&&s->h;
}
static void previewRow(PreviewScale *s,unsigned line){
    while(s->y<s->h && (2*s->y+1)*s->height/(2*s->h)==line){
        unsigned y=(240-s->h)/2+s->y++;
        for(unsigned x=0;x<s->w;x++){
            unsigned char *p=s->row+3*((2*x+1)*s->width/(2*s->w));
            preview.pixels[((400-s->w)/2+x)*240+239-y]=
                (u16)((p[0]>>3)<<11|(p[1]>>2)<<5|(p[2]>>3));
        }
    }
}
typedef struct {struct jpeg_error_mgr base;jmp_buf jump;} PreviewJpegError;
static void previewJpegFail(j_common_ptr c){
    longjmp(((PreviewJpegError*)c->err)->jump,1);
}
static void previewQuiet(j_common_ptr c){(void)c;}
static bool previewJpeg(const unsigned char *data,size_t n){
    PreviewScale s;
    struct jpeg_decompress_struct c={0};
    PreviewJpegError err;
    c.err=jpeg_std_error(&err.base);
    err.base.error_exit=previewJpegFail;err.base.output_message=previewQuiet;
    if(setjmp(err.jump)){jpeg_destroy_decompress(&c);return false;}
    jpeg_create_decompress(&c);
    jpeg_mem_src(&c,data,n);
    bool ok=jpeg_read_header(&c,TRUE)==JPEG_HEADER_OK&&!jpeg_has_multiple_scans(&c)
        &&c.image_width<=2048&&c.image_height<=2048;
    if(ok){
        c.out_color_space=JCS_RGB;c.do_fancy_upsampling=FALSE;c.dct_method=JDCT_IFAST;
        while(c.scale_denom<8 && c.image_width>=800*c.scale_denom && c.image_height>=480*c.scale_denom)
            c.scale_denom*=2;
        ok=jpeg_start_decompress(&c)&&c.output_components==3&&previewSize(&s,c.output_width,c.output_height);
        JSAMPROW row=s.row;
        while(ok&&c.output_scanline<c.output_height){
            ok=jpeg_read_scanlines(&c,&row,1)==1;
            if(ok)previewRow(&s,c.output_scanline-1);
        }
        ok=ok&&jpeg_finish_decompress(&c)&&!err.base.num_warnings;
    }
    jpeg_destroy_decompress(&c);
    return ok;
}
static void previewPngRead(png_structp p,png_bytep dst,png_size_t n){
    if(n>preview.received-preview.offset)png_error(p,"Short image");
    memcpy(dst,preview.body+preview.offset,n);preview.offset+=n;
}
static void previewPngError(png_structp p,png_const_charp msg){(void)msg;png_longjmp(p,1);}
static void previewPngQuiet(png_structp p,png_const_charp msg){(void)p;(void)msg;}
static bool previewPng(void){
    PreviewScale s;
    png_structp p=png_create_read_struct(PNG_LIBPNG_VER_STRING,NULL,previewPngError,previewPngQuiet);
    if(!p)return false;
    png_infop info=png_create_info_struct(p);
    if(!info||setjmp(png_jmpbuf(p))){png_destroy_read_struct(&p,&info,NULL);return false;}
    preview.offset=0;
    png_set_read_fn(p,NULL,previewPngRead);
    png_set_user_limits(p,4096,4096);
    png_set_chunk_malloc_max(p,256*1024);
    png_set_chunk_cache_max(p,32);
    png_read_info(p,info);
    if(png_get_interlace_type(p,info)||!previewSize(&s,png_get_image_width(p,info),png_get_image_height(p,info)))
        png_error(p,"Unsupported image");
    png_set_expand(p);png_set_strip_16(p);png_set_gray_to_rgb(p);png_set_strip_alpha(p);
    png_read_update_info(p,info);
    if(png_get_rowbytes(p,info)!=s.width*3)png_error(p,"Unsupported color");
    for(unsigned i=0;i<s.height;i++){png_read_row(p,s.row,NULL);previewRow(&s,i);}
    png_read_end(p,NULL);
    png_destroy_read_struct(&p,&info,NULL);
    return true;
}
static ssize_t previewRead(wslay_event_context_ptr ctx,uint8_t *p,size_t n,int flags,void *arg){
    (void)flags;
    if(preview.offset<preview.used){
        if(n>preview.used-preview.offset)n=preview.used-preview.offset;
        memcpy(p,preview.http+preview.offset,n);preview.offset+=n;return n;
    }
    if(!preview.budget||preview.error)return ioResult(ctx,TS3DS_ERR_AGAIN);
    if(n>preview.budget)n=preview.budget;
    ssize_t got=ts3ds_conn_read(arg,p,n);
    if(got>0)preview.budget-=got;
    return ioResult(ctx,got);
}
static void previewMessage(wslay_event_context_ptr ctx,const struct wslay_event_on_msg_recv_arg *m,void *arg){
    (void)arg;
    if(preview.error)return;
    if(m->opcode==WSLAY_TEXT_FRAME){
        if(m->msg_length<=65536){
            json_t *data=json_loadb((const char*)m->msg,m->msg_length,0,NULL);
            if(data)browserPacket(data);
            json_decref(data);
        }
        return;
    }
    if(m->opcode==WSLAY_CONNECTION_CLOSE){previewFail("Browser stream closed");return;}
    if(m->opcode!=WSLAY_BINARY_FRAME||preview.error)return;
    /* Empty binary latency probes also require an acknowledgement. */
    static const uint8_t ack[]="{\"type\":\"ack\"}";
    struct wslay_event_msg reply={WSLAY_TEXT_FRAME,ack,sizeof ack-1};
    if(wslay_event_get_queued_msg_count(ctx)>32||wslay_event_queue_msg(ctx,&reply)){
        previewFail("Browser stream stalled");return;
    }
    if(!m->msg_length)return;
    preview.budget=0;
    if(!previewJpeg(m->msg,m->msg_length)){previewFail("Unsupported browser frame");return;}
    preview.ready=preview.dirty=true;
}
static bool previewEncode(char *out,const char *id){
    static const char hex[]="0123456789ABCDEF";
    if(!id||!*id||strlen(id)>=THREAD_CAP)return false;
    for(const unsigned char *p=(const unsigned char*)id;*p;p++){
        unsigned c=*p;
        if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||strchr("-_.~",c))*out++=c;
        else{*out++='%';*out++=hex[c>>4];*out++=hex[c&15];}
    }
    *out=0;return true;
}
static bool previewDial(void){
    Host *h=&hosts[current];
    unsigned char nonce[16],key[28],hash[20];size_t n;
    char challenge[80],extra[256]="Connection: close\r\n";
    if(!preview.device){
        if(maskFrame(NULL,nonce,sizeof nonce,NULL)||mbedtls_base64_encode(key,sizeof key,&n,nonce,sizeof nonce))return false;
        snprintf(challenge,sizeof challenge,"%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11",key);
        if(mbedtls_sha1_ret((unsigned char*)challenge,strlen(challenge),hash)||
           mbedtls_base64_encode((unsigned char*)preview.accept,sizeof preview.accept,&n,hash,sizeof hash))return false;
        snprintf(extra,sizeof extra,"Connection: Upgrade\r\nUpgrade: websocket\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: %s\r\n",key);
    }
    const char *token=liveKeys[current];
    if(!*token||strpbrk(token,"\r\n")||strpbrk(h->ip,"\r\n"))return false;
    int len=snprintf(preview.http,sizeof preview.http,
        "GET %s HTTP/1.1\r\nHost: %s:%u\r\nAuthorization: Bearer %s\r\n%s\r\n",preview.path,h->ip,h->port,token,extra);
    if(len<=0||(size_t)len>=sizeof preview.http)return false;
    preview.length=len;preview.deadline=osGetTime()+20000;
    return ts3ds_dial_tcp(node,h->ip,h->port,&preview.conn)==TS3DS_OK;
}
/* The screenshot proxy returns a fixed-length uint8Array. Reject redirects,
   transfer encodings and oversized images before allocating. */
static bool previewHeaders(char *end){
    char *buf=preview.http;
    preview.offset=end-buf+4;
    *end=0;
    if(strncmp(buf,preview.device?"HTTP/1.1 200 ":"HTTP/1.1 101 ",13)){
        previewFail(!strncmp(buf,"HTTP/1.1 40",11)?"Preview unavailable or denied":"Host cannot provide preview");
        return false;
    }
    bool accepted=false,png=false;
    char *line=strstr(buf,"\r\n");
    while(line){
        line+=2;
        char *next=strstr(line,"\r\n");
        if(next)*next=0;
        char *value=strchr(line,':');
        if(!value)return false;
        *value++=0;
        while(*value==' '||*value=='\t')value++;
        if(!strcasecmp(line,"Sec-WebSocket-Accept"))accepted=!strcmp(value,preview.accept);
        if(!strcasecmp(line,"Transfer-Encoding"))return false;
        if(!strcasecmp(line,"Content-Type"))png=!strcasecmp(value,"image/png");
        if(!strcasecmp(line,"Content-Length")){
            char *tail;
            unsigned long bytes=strtoul(value,&tail,10);
            if(*tail||bytes>4*1024*1024||preview.expected)return false;
            preview.expected=bytes;
        }
        line=next;
    }
    if(preview.device){
        if(!png||!preview.expected||preview.used-preview.offset>preview.expected)return false;
        preview.body=malloc(preview.expected);
        if(!preview.body)return false;
        preview.received=preview.used-preview.offset;
        memcpy(preview.body,buf+preview.offset,preview.received);
        return true;
    }
    const struct wslay_event_callbacks cb={.recv_callback=previewRead,.send_callback=sendFrame,
        .genmask_callback=maskFrame,.on_msg_recv_callback=previewMessage};
    if(!accepted||wslay_event_context_client_init(&preview.stream,&cb,preview.conn))return false;
    wslay_event_config_set_max_recv_msg_length(preview.stream,512*1024);
    return true;
}
static bool previewPump(void){
    u64 now=osGetTime();
    if(!preview.conn)return now<preview.next||previewDial();
    if((!preview.stream||!preview.ready)&&now>preview.deadline)return false;
    if(preview.sent<preview.length){
        ssize_t n=ts3ds_conn_write(preview.conn,preview.http+preview.sent,preview.length-preview.sent);
        if(n==TS3DS_ERR_AGAIN)return true;
        if(n<=0)return false;
        preview.sent+=n;
        if(preview.sent==preview.length)memset(preview.http,0,sizeof preview.http);
        return true;
    }
    if(!preview.stream&&!preview.body){
        size_t room=sizeof preview.http-preview.used-1;
        if(!room)return false;
        ssize_t n=ts3ds_conn_read(preview.conn,preview.http+preview.used,room);
        if(n==TS3DS_ERR_AGAIN)return true;
        if(n<=0)return false;
        preview.used+=n;
        char *end=strstr(preview.http,"\r\n\r\n");
        if(!end)return true;
        if(!previewHeaders(end))return false;
    }
    if(preview.stream){
        preview.budget=65536;
        return !wslay_event_recv(preview.stream)&&!wslay_event_send(preview.stream)
            &&wslay_event_want_read(preview.stream);
    }
    size_t budget=65536;
    while(budget&&preview.received<preview.expected){
        size_t left=preview.expected-preview.received;
        ssize_t n=ts3ds_conn_read(preview.conn,preview.body+preview.received,left<budget?left:budget);
        if(n==TS3DS_ERR_AGAIN)return true;
        if(n<=0)return false;
        budget-=n;preview.received+=n;
    }
    if(preview.received==preview.expected){
        if(!previewPng()){previewFail("Unsupported device screenshot");return false;}
        previewRelease();
        preview.ready=preview.dirty=true;
        preview.next=osGetTime()+(preview.interactive?900:2000);
    }
    return true;
}
#endif
/* Browser takes threadId, tabId. Device takes hostId, deviceId, platform.
   Pass NULL as platform for a browser. Call only for an explicit viewer open. */
static void previewStart(const char *owner,const char *id,const char *platform,bool interactive){
    previewStop();
    preview.host=current;preview.active=preview.dirty=true;preview.device=platform!=NULL;
    preview.interactive=interactive;
    if(!owner||!*owner||!id||!*id){previewFail("Missing preview ID");return;}
    if(platform&&strcmp(platform,"ios")&&strcmp(platform,"android")){
        previewFail("Unsupported device");return;
    }
    if(platform&&interactive)deviceStart(owner,id,platform);
#ifdef T3DS_SIM
    previewFixture();
#else
    char a[3*THREAD_CAP],b[3*THREAD_CAP];
    if(!previewEncode(a,owner)||!previewEncode(b,id)){previewFail("Invalid preview ID");return;}
    if(!liveKeys[current][0]){previewFail("Add live.cfg to use previews");return;}
    if(platform)snprintf(preview.path,sizeof preview.path,
        "/api/device-hub/vendor/%s/api/screenshot?hostId=%s&device=%s",
        !strcmp(platform,"ios")?"serve-sim":"serve-emu",a,b);
    else snprintf(preview.path,sizeof preview.path,
        "/api/preview-stream/ws?threadId=%s&tabId=%s&maxWidth=400&maxHeight=240&quality=83&interactive=%s",
        a,b,preview.interactive?"true":"false");
#endif
}
static bool previewTick(void){
    if(!preview.active)return false;
    if(current!=preview.host){previewStop();return true;}
    if(preview.hintUntil&&osGetTime()>preview.hintUntil){
        preview.hintUntil=0;preview.hint[0]=0;preview.dirty=true;
    }
#ifndef T3DS_SIM
    if(!preview.error&&!previewPump()&&!preview.error)previewFail("Preview connection failed");
    if(preview.error&&preview.conn)previewRelease();
    if(preview.device&&preview.interactive&&!deviceBus.failed&&(preview.error||!devicePump()))deviceFailed();
#endif
    bool dirty=preview.dirty;preview.dirty=false;return dirty;
}
