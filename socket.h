#include <wslay/wslay.h>
#include <mbedtls/base64.h>
#include <mbedtls/sha1.h>
static wslay_event_context_ptr ws;
static ts3ds_conn *socket3;
static void closeSocket(void){
    if(ws)wslay_event_context_free(ws);
    if(socket3)ts3ds_conn_close(socket3);
    ws=NULL; socket3=NULL;
}
static bool serviceSocket(void){
    return wslay_event_recv(ws)==0 && wslay_event_send(ws)==0 && !broken;
}
static ssize_t ioResult(wslay_event_context_ptr ctx,ssize_t n){
    if(n>0)return n;
    wslay_event_set_error(ctx,n==TS3DS_ERR_AGAIN?WSLAY_ERR_WOULDBLOCK:WSLAY_ERR_CALLBACK_FAILURE);
    return -1;
}
static ssize_t receiveFrame(wslay_event_context_ptr ctx,uint8_t *p,size_t n,int flags,void *arg){
    (void)flags;return ioResult(ctx,ts3ds_conn_read(arg,p,n));
}
static ssize_t sendFrame(wslay_event_context_ptr ctx,const uint8_t *p,size_t n,int flags,void *arg){
    (void)flags;return ioResult(ctx,ts3ds_conn_write(arg,p,n));
}
static int maskFrame(wslay_event_context_ptr ctx,uint8_t *p,size_t n,void *arg){
    (void)ctx;(void)arg;return R_FAILED(sslcGenerateRandomData(p,n))?-1:0;
}
static void enqueue(const char *text){
    struct wslay_event_msg msg={WSLAY_TEXT_FRAME,(const uint8_t*)text,strlen(text)};
    if(wslay_event_queue_msg(ws,&msg))broken=true;
}
static void onFrame(wslay_event_context_ptr ctx,const struct wslay_event_on_msg_recv_arg *msg,void *arg){
    (void)ctx;(void)arg;
    if(msg->opcode==WSLAY_CONNECTION_CLOSE){broken=true;return;}
    if(msg->opcode!=WSLAY_TEXT_FRAME)return;
    json_t *root=json_loadb((const char*)msg->msg,msg->msg_length,0,NULL);
    if(root)receiveMessage(root);
    else broken=true;
    json_decref(root);
}
static bool openSocket(bool subscribe){
    Host *h=&hosts[current];
    unsigned char key[28],random[16],digest[20],expected[32];size_t n;
    if(maskFrame(NULL,random,sizeof random,NULL) || mbedtls_base64_encode(key,sizeof key,&n,random,sizeof random))return false;
    char challenge[80],buf[3072];
    snprintf(challenge,sizeof challenge,"%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11",key);
    if(mbedtls_sha1_ret((unsigned char*)challenge,strlen(challenge),digest) ||
       mbedtls_base64_encode(expected,sizeof expected,&n,digest,sizeof digest))return false;
    int len=snprintf(buf,sizeof buf,"GET /ws?orchestrationProtocol=2 HTTP/1.1\r\nHost: %s:%u\r\nAuthorization: Bearer %s\r\nConnection: Upgrade\r\nUpgrade: websocket\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: %s\r\n\r\n",h->ip,h->port,liveKeys[current],key);
    if(ts3ds_dial_tcp(node,h->ip,h->port,&socket3)!=TS3DS_OK || !transfer(socket3,buf,len,true))return false;
    size_t used=0;u64 until=osGetTime()+10000;
    while(used<sizeof buf-1 && osGetTime()<until){
        ts3ds_poll(node);
        ssize_t got=ts3ds_conn_read(socket3,buf+used,1);
        if(got==TS3DS_ERR_AGAIN){svcSleepThread(2000000);continue;}
        if(got!=1)return false;
        used++;if(used>=4&&!memcmp(buf+used-4,"\r\n\r\n",4))break;
    }
    buf[used]=0;
    if(strncmp(buf,"HTTP/1.1 101 ",13)||!strstr(buf,(char*)expected))return false;
    const struct wslay_event_callbacks callbacks={.recv_callback=receiveFrame,.send_callback=sendFrame,.genmask_callback=maskFrame,.on_msg_recv_callback=onFrame};
    if(wslay_event_context_client_init(&ws,&callbacks,socket3))return false;
    wslay_event_config_set_max_recv_msg_length(ws,4*1024*1024);
    messages=json_object();broken=false;pingAt=osGetTime()+15000;
    snprintf(buf,sizeof buf,"{\"_tag\":\"Request\",\"id\":\"1\",\"tag\":\"orchestration.subscribeThread\",\"payload\":{\"threadId\":\"%s\",\"acceptBoundedSnapshot\":true},\"headers\":[]}",thread);
    if(subscribe)enqueue(buf);
    return true;
}
