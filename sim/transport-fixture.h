/* Script the native HTTP parser using fragmented reads and canned replies.
   This file only enters the host test build. It never opens a connection. */
#include <assert.h>
typedef struct {
    char request[8192];
    size_t sent,received,size;
    unsigned char response[65536];
} ts3ds_conn;
static ts3ds_conn fakeConnection;
static void *node;
#ifndef T3DS_TEST_PREVIEW
static const char *pendingLabel;
static u64 pendingSince;
static bool cancellable,pendingVisible,cancelled;
static bool keepWaiting(void){return true;}
#endif
#define TS3DS_OK 0
#define TS3DS_ERR_AGAIN (-2)
static void ts3ds_poll(void *n){(void)n;}
static int ts3ds_dial_tcp(void *n,const char *ip,unsigned port,ts3ds_conn **c){
    (void)n;assert(!strcmp(ip,"100.64.0.4")&&port==3773);
    *c=&fakeConnection;return 0;
}
static ssize_t ts3ds_conn_read(ts3ds_conn *c,void *buf,size_t n){
#ifdef T3DS_TEST_PREVIEW
    if(c->size==c->received)return TS3DS_ERR_AGAIN;
#endif
    if(n>c->size-c->received)n=c->size-c->received;
    if(n>17)n=17;
    memcpy(buf,c->response+c->received,n);c->received+=n;return n;
}
static bool transfer(ts3ds_conn *c,void *data,size_t n,bool writing){
    if(writing){
        assert(c->sent+n<sizeof c->request);
        memcpy(c->request+c->sent,data,n);c->sent+=n;
        return true;
    }
    if(n>c->size-c->received)return false;
    memcpy(data,c->response+c->received,n);c->received+=n;return true;
}
static void ts3ds_conn_close(ts3ds_conn *c){assert(c==&fakeConnection);}
