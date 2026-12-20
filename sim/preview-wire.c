/* Non-networked test of the native wslay and JPEG/PNG path. This target
   deliberately omits T3DS_SIM so a fake image can only appear after decoding. */
#define _GNU_SOURCE
#define T3DS_TEST_PREVIEW
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <jansson.h>
#include "transport-fixture.h"

#define GET json_object_get
#define COPY(d,s) snprintf(d,sizeof(d),"%s",s)
#define THREAD_CAP 320
typedef struct { char ip[16];unsigned port; } Host;
static Host hosts[]={{"100.64.0.4",3773}};
static int current;
static char liveKeys[][16]={"example"};
static json_t *messages;
static bool broken;
static u64 pingAt,clockMs;
u64 osGetTime(void){return clockMs;}
void svcSleepThread(int64_t n){clockMs+=n/1000000;}
static const char *str(json_t *v,const char *k){
    const char *s=json_string_value(GET(v,k));return s?s:"";
}
static ssize_t ts3ds_conn_write(ts3ds_conn *c,const void *data,size_t n){
    if(n>31)n=31;
    return transfer(c,(void*)data,n,true)?(ssize_t)n:-1;
}
Result sslcGenerateRandomData(u8 *out,u32 n){
    assert(n==16||n==4);memcpy(out,"the sample nonce",n);return 0;
}
static int rpcCount;
static void subscribeThread(bool first){assert(first);}
static void receiveMessage(json_t *part){assert(!strcmp(str(part,"_tag"),"Pong"));rpcCount++;}
#include "src/socket.h"
#include "src/preview-stream.h"

static const char upgrade[]="HTTP/1.1 101 Switching Protocols\r\nConnection: Upgrade\r\n"
    "Upgrade: websocket\r\nSec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n\r\n";
static void append(const void *p,size_t n){
    assert(fakeConnection.size+n<=sizeof fakeConnection.response);
    if(n)memcpy(fakeConnection.response+fakeConnection.size,p,n);
    fakeConnection.size+=n;
}
static void frame(unsigned opcode,const void *data,size_t n){
    assert(n<65536);
    u8 header[]={0x80|opcode,n<126?(u8)n:126,(u8)(n>>8),(u8)n};
    append(header,n<126?2:4);append(data,n);
}
static void packet(const char *text){frame(1,text,strlen(text));}
static size_t readPos;
static void expectMessage(const char *type,const char *action){
    const u8 *p=(const u8*)fakeConnection.request+readPos;
    assert(readPos+6<=fakeConnection.sent&&p[0]==0x81&&(p[1]&128));
    size_t n=p[1]&127;
    assert(n<126&&readPos+6+n<=fakeConnection.sent);
    char body[126];
    for(size_t i=0;i<n;i++)body[i]=p[6+i]^p[2+i%4];
    json_t *msg=json_loadb(body,n,0,NULL);
    assert(msg&&!strcmp(str(msg,"type"),type)&&!strcmp(str(msg,"action"),action));
    json_decref(msg);readPos+=6+n;
}
static void jpegFrame(void){
    struct jpeg_compress_struct c={0};
    struct jpeg_error_mgr errors;
    c.err=jpeg_std_error(&errors);jpeg_create_compress(&c);
    unsigned char *data=NULL;unsigned long size=0;
    jpeg_mem_dest(&c,&data,&size);
    c.image_width=400;c.image_height=240;c.input_components=3;c.in_color_space=JCS_RGB;
    jpeg_set_defaults(&c);jpeg_start_compress(&c,TRUE);
    u8 row[1200]={0};JSAMPROW ptr=row;
    for(int y=0;y<240;y++){
        for(int x=0;x<400;x++){row[x*3]=y<120?255:0;row[x*3+1]=y<120?0:255;}
        jpeg_write_scanlines(&c,&ptr,1);
    }
    jpeg_finish_compress(&c);jpeg_destroy_compress(&c);
    frame(2,data,size);free(data);
}
static void pump(void){for(int i=0;i<80;i++){clockMs+=8;previewTick();}}
static void startBrowser(bool interactive){
    memset(&fakeConnection,0,sizeof fakeConnection);
    previewStart("test /","a&b",NULL,interactive);pump();
    assert(strstr(fakeConnection.request,"threadId=test%20%2F&tabId=a%26b"));
    assert(strstr(fakeConnection.request,interactive?"interactive=true":"interactive=false"));
    readPos=fakeConnection.sent;
    append(upgrade,strlen(upgrade));frame(2,NULL,0);
    packet("{\"type\":\"control\",\"generation\":1,\"controller\":\"you\",\"canOperate\":true}");
    packet("{\"type\":\"viewport\",\"width\":400,\"height\":240}");
    jpegFrame();pump();
    assert(!preview.error&&preview.ready&&preview.fw==400&&preview.fh==240);
    assert(preview.pixels[10*240+235]==0xf800&&preview.pixels[10*240+20]==0x07e0);
    expectMessage("ack","");expectMessage("ack","");
}
static void pngFrame(void){
    memset(&fakeConnection,0,sizeof fakeConnection);
    previewStart("phone","id","android",false);pump();
    png_image im={.version=PNG_IMAGE_VERSION,.width=2,.height=4,.format=PNG_FORMAT_RGB};
    u8 pixels[24],encoded[1024];memset(pixels,255,sizeof pixels);
    size_t n=sizeof encoded;
    assert(png_image_write_to_memory(&im,encoded,&n,0,pixels,0,NULL));
    char header[144];snprintf(header,sizeof header,
        "HTTP/1.1 200 OK\r\nContent-Type: image/png\r\nContent-Length: %zu\r\n\r\n",n);
    append(header,strlen(header));append(encoded,n);pump();
    assert(preview.device&&preview.ready&&!preview.error&&!browserOwns());
    assert(preview.fw==120&&preview.fh==240&&preview.pixels[200*240+120]==0xffff&&!preview.pixels[0]);
    previewStop();
}
static void checkDevice(bool ios){
    memset(&fakeConnection,0,sizeof fakeConnection);
    preview.active=preview.ready=preview.device=preview.interactive=true;
    deviceStart("desk 1","one&two",ios?"ios":"android");
    append(upgrade,strlen(upgrade));
    for(int i=0;i<80;i++)assert(devicePump());
    assert(deviceReady()==!ios);
    assert(strstr(fakeConnection.request,ios?"serve-sim/helper/ws?device=one%26two&hostId=desk%201":
        "serve-emu/ws?device=one%26two&video=0&hostId=desk%201"));
    readPos=fakeConnection.sent;
    if(ios){
        const char config[]="\x82{\"orientation\":\"landscape_left\",\"height\":830,\"width\":380}";
        frame(2,config,sizeof config-1);frame(2,"\x83",1);
        for(int i=0;i<6;i++)assert(devicePump());
        assert(deviceReady()&&deviceBus.orientation==1);
    }
    deviceTouch("begin",4500,3200);deviceTouch("move",5000,3500);deviceTouch("end",5000,3500);
    for(int i=0;i<8;i++)assert(devicePump());
    if(ios){
        const unsigned char *p=(unsigned char*)fakeConnection.request+readPos;
        assert(p[0]==0x82&&(p[6]^p[2])==3);
        const char unavailable[]="\x82{\"inputUnavailable\":true}";
        frame(2,unavailable,sizeof unavailable-1);
        for(int i=0;i<5;i++)assert(devicePump());
        assert(!deviceReady());
        size_t n=fakeConnection.sent;deviceTouch("begin",0,0);assert(fakeConnection.sent==n);
    }else{
        expectMessage("touch","down");expectMessage("touch","move");expectMessage("touch","up");
    }
    previewStop();assert(!deviceBus.conn&&!deviceReady());
}
int main(void){
    append(upgrade,strlen(upgrade));packet("{\"_tag\":\"Pong\"}");
    assert(openSocket(false));enqueue("{\"_tag\":\"Ping\"}");
    assert(serviceSocket()&&rpcCount==1);closeSocket();json_decref(messages);
    startBrowser(false);
    browserClick();pump();assert(!browserOwns()&&readPos==fakeConnection.sent);
    startBrowser(true);
    assert(browserOwns()&&preview.x==200&&preview.y==120);
    browserClick();browserWheel(0,20);browserKey("Enter",13);
    browserSend(json_pack("{s:s,s:o}","type","viewport","setting",browserSize(800,480)));
    pump();
    expectMessage("mouse","down");expectMessage("mouse","up");expectMessage("wheel","");
    expectMessage("key","down");expectMessage("key","up");expectMessage("viewport","");
    packet("{\"type\":\"control\",\"generation\":3,\"controller\":\"agent\",\"canOperate\":true}");
    packet("{\"type\":\"control\",\"generation\":2,\"controller\":\"you\",\"canOperate\":true}");
    pump();browserClick();pump();assert(!browserOwns()&&readPos==fakeConnection.sent);
    frame(2,"invalid",7);pump();assert(preview.error&&!preview.ready&&!preview.conn);
    pngFrame();checkDevice(false);checkDevice(true);
    puts("PASS native RPC, fragmented browser handshake, frame acknowledgements, JPEG and PNG, input and permission changes");
    return 0;
}
