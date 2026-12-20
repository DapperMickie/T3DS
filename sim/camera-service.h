/* A blocking camera service for the Linux transport tests. The camera
   worker really runs on another thread. Tests can deliver a frame, stop
   signaling the current receive, or raise the separate error interrupt.
   Holding back UI input must never prevent a new receive from being armed. */
#include <pthread.h>
#include <time.h>
typedef int16_t s16;
typedef int64_t s64;
typedef void (*ThreadFunc)(void *);
typedef struct CameraTestThread { pthread_t tid; ThreadFunc fn; void *arg; } *Thread;
typedef int LightLock;
enum {SELECT_OUT1=1,SELECT_NONE=0,SIZE_VGA,CONTEXT_A,OUTPUT_RGB_565,FRAME_RATE_15,PORT_CAM1};
enum {RESET_STICKY,CUR_THREAD_HANDLE,RD_TIMEOUT=1022};
enum {TEST_STOP=1,TEST_INTERRUPT=2,TEST_FRAME=3,TEST_DROP=-1};
#define R_DESCRIPTION(x) ((x)&1023)
#define U64_MAX UINT64_MAX
static pthread_mutex_t serviceLock=PTHREAD_MUTEX_INITIALIZER,frameLock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t serviceWake=PTHREAD_COND_INITIALIZER;
static struct {
    bool initialized,active,running,waiting,stop,done,hasStop,hasError,interrupt,failReceive;
    int event,clears,starts,stops,queued,overruns;
    u16 *pending;
    Handle receive;
    s64 timeout;
} service;
static void LightLock_Init(LightLock *v){*v=1;}
static void LightLock_Lock(LightLock *v){assert(*v==1);assert(!pthread_mutex_lock(&frameLock));}
static void LightLock_Unlock(LightLock *v){assert(*v==1);assert(!pthread_mutex_unlock(&frameLock));}
static Result svcGetThreadPriority(s32 *p,Handle thread){assert(thread==CUR_THREAD_HANDLE);*p=0x30;return 0;}
static void *cameraTestEntry(void *arg){
    Thread t=arg;
    t->fn(t->arg);
    pthread_mutex_lock(&serviceLock);service.done=true;pthread_cond_broadcast(&serviceWake);
    pthread_mutex_unlock(&serviceLock);return NULL;
}
static Thread threadCreate(ThreadFunc fn,void *arg,size_t bytes,int prio,int core,bool detached){
    assert(bytes>=16384&&prio>=0x18&&prio<0x30&&core==-2&&!detached);
    Thread t=calloc(1,sizeof *t);assert(t);t->fn=fn;t->arg=arg;
    assert(!pthread_create(&t->tid,NULL,cameraTestEntry,t));return t;
}
static Result threadJoin(Thread t,u64 delay){assert(delay==U64_MAX);return pthread_join(t->tid,NULL);}
static void threadFree(Thread t){assert(service.done);free(t);}
static Result svcCreateEvent(Handle *h,int type){
    assert(!service.hasStop&&type==RESET_STICKY);
    service.hasStop=true;service.stop=service.done=false;*h=TEST_STOP;return 0;
}
static Result svcSignalEvent(Handle h){
    pthread_mutex_lock(&serviceLock);assert(h==TEST_STOP&&service.hasStop);
    service.stop=true;pthread_cond_broadcast(&serviceWake);pthread_mutex_unlock(&serviceLock);return 0;
}
static void svcSleepThreadMock(int64_t delay){assert(delay>=0);}
#define svcSleepThread svcSleepThreadMock
static Result camInit(void){assert(!service.initialized);service.initialized=true;return 0;}
static void camExit(void){assert(service.initialized&&!service.active&&!service.running);service.initialized=false;}
static Result CAMU_Activate(int which){assert(service.initialized);service.active=which;return 0;}
static Result CAMU_StartCapture(int port){
    assert(port==PORT_CAM1&&service.active&&service.pending&&!service.interrupt);
    service.running=true;service.starts++;return 0;
}
static Result CAMU_StopCapture(int port){
    assert(service.active&&port==PORT_CAM1);service.running=false;service.stops++;return 0;
}
static Result CAMU_IsBusy(bool *busy,int port){assert(port==PORT_CAM1);*busy=service.running;return 0;}
static Result CAMU_GetMaxBytes(u32 *unit,int w,int h){assert(w==640&&h==480);*unit=5120;return 0;}
#define CAMU_SetSize(a,b,c) 0
#define CAMU_SetOutputFormat(a,b,c) 0
#define CAMU_SetFrameRate(a,b) 0
#define CAMU_SetAutoExposure(a,b) 0
#define CAMU_SetAutoWhiteBalance(a,b) 0
#define CAMU_SetNoiseFilter(a,b) 0
#define CAMU_SetTrimming(a,b) 0
#define CAMU_SetTransferBytes(a,b,c,d) 0
static Result CAMU_ClearBuffer(int port){
    assert(port==PORT_CAM1);service.interrupt=false;service.clears++;return 0;
}
static Result CAMU_GetBufferErrorInterruptEvent(Handle *h,int port){
    assert(port==PORT_CAM1&&service.active&&!service.hasError);
    service.hasError=true;*h=TEST_INTERRUPT;return 0;
}
static Result CAMU_SetReceiving(Handle *h,void *p,int port,u32 bytes,s16 unit){
    assert(!service.pending&&service.active&&port==PORT_CAM1&&bytes==640*480*2&&unit==5120);
    if(service.failReceive)return -1;
    service.pending=p;service.receive=TEST_FRAME+service.queued++;*h=service.receive;return 0;
}
static Result svcWaitSynchronizationN(s32 *index,const Handle *h,s32 n,bool all,s64 timeout){
    assert(n==3&&!all&&timeout>0&&timeout<=3000000000LL);
    assert(service.hasError&&service.running&&service.pending);
    assert(h[0]==TEST_STOP&&h[1]==TEST_INTERRUPT&&h[2]==service.receive);
    pthread_mutex_lock(&serviceLock);
    service.waiting=true;service.timeout=timeout;pthread_cond_broadcast(&serviceWake);
    while(!service.event&&!service.stop)pthread_cond_wait(&serviceWake,&serviceLock);
    int event=service.stop?TEST_STOP:service.event;
    service.event=0;service.waiting=false;
    pthread_mutex_unlock(&serviceLock);
    if(event==TEST_DROP)return RD_TIMEOUT-1024;
    if(event==TEST_INTERRUPT){service.running=false;service.interrupt=true;service.overruns++;}
    *index=event-TEST_STOP;return 0;
}
static void svcCloseHandle(Handle e){
    if(e==TEST_STOP){assert(service.hasStop);service.hasStop=false;}
    else if(e==TEST_INTERRUPT){assert(service.hasError);service.hasError=false;}
    else{assert(e==service.receive&&service.pending);service.pending=NULL;service.receive=0;}
}
static void GSPGPU_InvalidateDataCache(u16 *p,int n){assert(p&&n==640*480*2);}
#define GSPGPU_FlushDataCache(p,n) ((void)0)
static void waitCamera(void){
    struct timespec until={.tv_sec=time(NULL)+4};
    pthread_mutex_lock(&serviceLock);
    while(!service.done&&(!service.waiting||service.event))
        assert(!pthread_cond_timedwait(&serviceWake,&serviceLock,&until));
    pthread_mutex_unlock(&serviceLock);
}
static void cameraSignal(int event){
    pthread_mutex_lock(&serviceLock);assert(service.waiting&&!service.event&&!service.done);
    service.event=event;pthread_cond_broadcast(&serviceWake);pthread_mutex_unlock(&serviceLock);
    waitCamera();
}
