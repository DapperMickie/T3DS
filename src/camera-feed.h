#pragma once
/* The camera service can interrupt capture if the next receive isn't
   posted promptly. Wait on both camera events outside the render loop.
   Each buffer has exactly one owner. The UI can keep its displayed frame
   indefinitely, even while the worker is receiving and publishing others. */
typedef struct {
    Thread worker;
    Handle stop;
    u16 *front;                 /* UI only */
    u16 *target;                /* camera worker only */
    LightLock lock;
    u16 *latest;                /* exchange under lock */
    bool fresh,failed;
} CameraFeed;

static void stopCameraPort(void){
    CAMU_StopCapture(PORT_CAM1);
    /* Do not reuse the destination until outstanding transfers drain. */
    for(int i=0;i<200;i++){
        bool busy=false;
        if(R_FAILED(CAMU_IsBusy(&busy,PORT_CAM1))||!busy)break;
        svcSleepThread(1000000);
    }
}

static void cameraReceive(void *arg){
    CameraFeed *c=arg;
    enum { CANCEL, INTERRUPT, COMPLETE };
    Handle events[3]={c->stop,0,0};
    bool initialized=false,active=false,running=false,canceled=false;
    u32 unit=0;
    unsigned retries=0;
    if(R_FAILED(camInit()))goto done;
    initialized=true;
    if(R_FAILED(CAMU_SetSize(SELECT_OUT1,SIZE_VGA,CONTEXT_A))||
       R_FAILED(CAMU_SetOutputFormat(SELECT_OUT1,OUTPUT_RGB_565,CONTEXT_A))||
       R_FAILED(CAMU_SetFrameRate(SELECT_OUT1,FRAME_RATE_15))||
       R_FAILED(CAMU_SetAutoExposure(SELECT_OUT1,true))||
       R_FAILED(CAMU_SetTrimming(PORT_CAM1,false))||
       R_FAILED(CAMU_GetMaxBytes(&unit,QR_W,QR_H))||!unit||unit>32767||
       R_FAILED(CAMU_SetTransferBytes(PORT_CAM1,unit,QR_W,QR_H))||
       R_FAILED(CAMU_Activate(SELECT_OUT1)))goto done;
    active=true;
    if(R_FAILED(CAMU_GetBufferErrorInterruptEvent(&events[INTERRUPT],PORT_CAM1)))goto done;
    for(;;){
        bool starting=!running;
        if(starting&&R_FAILED(CAMU_ClearBuffer(PORT_CAM1)))break;
        if(R_FAILED(CAMU_SetReceiving(&events[COMPLETE],c->target,PORT_CAM1,QR_BYTES,(s16)unit)))break;
        if(starting){
            if(R_FAILED(CAMU_StartCapture(PORT_CAM1)))break;
            running=true;
        }
        /* Allow extra time for the sensor to start. A missing event
           during a live stream should cost less than a second. */
        s32 which=-1;
        Result r=svcWaitSynchronizationN(&which,events,3,false,starting?1500000000LL:500000000LL);
        bool silent=R_DESCRIPTION(r)==RD_TIMEOUT;
        if(R_FAILED(r)&&!silent)break;
        if(!silent&&which==CANCEL){canceled=true;break;}
        if(silent||which==INTERRUPT){
            /* The error interrupt stops capture itself. A silent timeout
               leaves a receive in flight, so stop the port explicitly. */
            if(silent)stopCameraPort();
            running=false;
            svcCloseHandle(events[COMPLETE]);events[COMPLETE]=0;
            if(++retries>3)break;
            continue;
        }
        if(which!=COMPLETE)break;
        svcCloseHandle(events[COMPLETE]);events[COMPLETE]=0;
        retries=0;
        LightLock_Lock(&c->lock);
        u16 *spare=c->latest;c->latest=c->target;c->target=spare;
        c->fresh=true;
        LightLock_Unlock(&c->lock);
    }
done:
    if(running)stopCameraPort();
    if(active){CAMU_ClearBuffer(PORT_CAM1);CAMU_Activate(SELECT_NONE);}
    if(events[COMPLETE])svcCloseHandle(events[COMPLETE]);
    if(events[INTERRUPT])svcCloseHandle(events[INTERRUPT]);
    if(initialized)camExit();
    if(!canceled){
        LightLock_Lock(&c->lock);c->failed=true;LightLock_Unlock(&c->lock);
    }
}

static void cameraClose(CameraFeed *c){
    if(c->worker){
        svcSignalEvent(c->stop);
        threadJoin(c->worker,UINT64_MAX);
        threadFree(c->worker);
    }
    if(c->stop)svcCloseHandle(c->stop);
    if(c->front)linearFree(c->front);
    if(c->latest)linearFree(c->latest);
    if(c->target)linearFree(c->target);
    memset(c,0,sizeof *c);
}

static bool cameraStart(CameraFeed *c){
    LightLock_Init(&c->lock);
    c->front=linearAlloc(QR_BYTES);
    c->latest=linearAlloc(QR_BYTES);
    c->target=linearAlloc(QR_BYTES);
    if(!c->front||!c->latest||!c->target)return false;
    if(R_FAILED(svcCreateEvent(&c->stop,RESET_STICKY)))return false;
    s32 priority=0x30;
    svcGetThreadPriority(&priority,CUR_THREAD_HANDLE);
    if(priority>0x18)priority--;
    else priority=0x18;
    /* Use the default application core, including on original 3DS. */
    c->worker=threadCreate(cameraReceive,c,32768,priority,-2,false);
    return c->worker!=NULL;
}

static bool cameraPoll(CameraFeed *c,bool *changed){
    LightLock_Lock(&c->lock);
    bool ok=!c->failed;
    *changed=ok&&c->fresh;
    if(*changed){
        u16 *old=c->front;c->front=c->latest;c->latest=old;
        c->fresh=false;
    }
    LightLock_Unlock(&c->lock);
    if(*changed)GSPGPU_InvalidateDataCache(c->front,QR_BYTES);
    return ok;
}
