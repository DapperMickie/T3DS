#include <wslay/wslay.h>
#include <mbedtls/base64.h>
#include <mbedtls/sha1.h>
static wslay_event_context_ptr ws;
static ts3ds_conn *socket3;
static char liveKeys[8][1025];
static json_t *messages,*usageExit;
static bool changed,broken;
static u64 pingAt;
static void disconnectLive(void){
    if(ws)wslay_event_context_free(ws);
    if(socket3)ts3ds_conn_close(socket3);
    ws=NULL; socket3=NULL;
    json_decref(messages);messages=NULL;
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
static void updateMessage(json_t *item){
    const char *type=str(item,"type"),*id=str(item,"id");
    bool user=!strcmp(type,"user_message");
    if(!*id || (!user && (strcmp(type,"assistant_message") || !strcmp(str(item,"phase"),"commentary"))))return;
    if(user && !strcmp(str(item,"createdBy"),"system"))return;
    json_object_set_new(messages,id,json_pack("{s:b,s:s}","user",user,"text",str(item,"text")));
    if(json_object_size(messages)>64)json_object_del(messages,json_object_iter_key(json_object_iter(messages)));
    changed=true;
}
static void onFrame(wslay_event_context_ptr ctx,const struct wslay_event_on_msg_recv_arg *msg,void *arg){
    (void)ctx;(void)arg;
    if(msg->opcode==WSLAY_CONNECTION_CLOSE){broken=true;return;}
    if(msg->opcode!=WSLAY_TEXT_FRAME)return;
    json_t *root=json_loadb((const char*)msg->msg,msg->msg_length,0,NULL);
    if(!strcmp(str(root,"requestId"),"2")&&!strcmp(str(root,"_tag"),"Exit")){
        json_decref(usageExit);usageExit=json_incref(GET(root,"exit"));json_decref(root);return;
    }
    if(!root || !strcmp(str(root,"_tag"),"Exit"))broken=true;
    size_t i,j;json_t *part,*item;
    json_array_foreach(GET(root,"values"),i,part){
        json_t *projection=GET(part,"projection"),*event=GET(part,"event");
        if(projection){
            json_object_clear(messages);
            COPY(state,str(GET(projection,"thread"),"status"));
            json_array_foreach(GET(projection,"turnItems"),j,item)updateMessage(item);
            changed=true;
        }else if(!strcmp(str(event,"type"),"turn-item.updated"))updateMessage(GET(event,"payload"));
        else if(!strcmp(str(event,"type"),"run.updated")){
            COPY(state,str(GET(event,"payload"),"status"));changed=true;
        }
    }
    if(!strcmp(str(root,"_tag"),"Chunk"))enqueue("{\"_tag\":\"Ack\",\"requestId\":\"1\"}");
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
static bool pumpLive(void){
    if(!ws)return false;
    if(view!=CHAT){disconnectLive();return false;}
    if(osGetTime()>pingAt){enqueue("{\"_tag\":\"Ping\"}");pingAt=osGetTime()+15000;}
    if(wslay_event_recv(ws)||wslay_event_send(ws)||broken){
        disconnectLive();strcpy(status,"Stream lost. Y reconnects");return true;
    }
    if(!changed)return false;
    changed=false;
    bool follow=scroll+24>=lines;
    lines=0;
    const char *id;json_t *m;
    json_object_foreach(messages,id,m){
        (void)id;append(json_is_true(GET(m,"user"))?"YOU":"T3");append(str(m,"text"));append("\n");
    }
    if(follow || scroll+24>lines)scroll=lines>24?lines-24:0;
    return true;
}
