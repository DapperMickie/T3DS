#pragma once
#ifndef T3DS_SIM
#include "third_party/quirc/quirc.h"

enum { QR_W=640, QR_H=480, QR_BYTES=QR_W*QR_H*2 };

static void qrPreview(const u16 *frame){
    top.frameBuffer=(u16*)gfxGetFramebuffer(GFX_TOP,GFX_LEFT,NULL,NULL);
    bottom.frameBuffer=(u16*)gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,NULL,NULL);
    box(&top,0,0,400,240,0,BG);
    if(frame){
        // Fit VGA without cropping. The LCD framebuffer stores columns bottom first.
        for(int y=0;y<240;y++)
            for(int x=0;x<320;x++)
                top.frameBuffer[(x+40)*240+239-y]=frame[2*y*QR_W+2*x];
    }else centered(&top,0,96,400,48,"Opening camera...",BODY,SOFT);
    box(&bottom,0,0,320,240,0,DRAWER);
    centered(&bottom,10,14,300,38,"Scan pairing QR",LARGE,INK);
    centered(&bottom,10,64,300,26,"Keep all four corners in view.",BODY,INK);
    centered(&bottom,10,91,300,26,"Move closer and hold still.",BODY,SOFT);
    centered(&bottom,10,118,300,26,"Avoid glare on the screen.",BODY,SOFT);
    box(&bottom,20,174,280,48,12,RAISED);
    centered(&bottom,20,174,280,48,"B  /  Tap to cancel",BODY,INK);
    gfxFlushBuffers();
    gfxSwapBuffers();
    gspWaitForVBlank();
}

// Protocol validation belongs to the caller. Never display decoded data.
static const char *qrRead(struct quirc *q,char *out,size_t cap){
    quirc_end(q);
    for(int i=0;i<quirc_count(q);i++){
        struct quirc_code code;
        struct quirc_data data;
        quirc_extract(q,i,&code);
        if(quirc_decode(&code,&data)!=QUIRC_SUCCESS){
            quirc_flip(&code);
            if(quirc_decode(&code,&data)!=QUIRC_SUCCESS)continue;
        }
        size_t n=data.payload_len;
        if(n>2048||n>=cap)return "Pairing QR too long";
        if(!n||memchr(data.payload,0,n))return "Invalid pairing QR";
        memcpy(out,data.payload,n);
        out[n]=0;
        return "";
    }
    return NULL;
}

static bool scanPairingQr(char *out,size_t cap){
    const char *message="Camera unavailable";
    struct quirc *q=NULL;
    u16 *frame=NULL;
    Handle event=0;
    u32 unit=0;
    bool initialized=false,active=false,capturing=false;
    if(!out||!cap){message="Invalid QR buffer";goto done;}
    out[0]=0;
    qrPreview(NULL);
    q=quirc_new();
    frame=linearAlloc(QR_BYTES);
    if(!frame||!q||quirc_resize(q,QR_W,QR_H)<0){message="Low memory";goto done;}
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
    if(R_FAILED(CAMU_ClearBuffer(PORT_CAM1))||R_FAILED(CAMU_StartCapture(PORT_CAM1)))goto done;
    capturing=true;
    u64 start=osGetTime(),last=start;
    while(aptMainLoop()){
        hidScanInput();
        u32 keys=hidKeysDown();
        if(keys&KEY_TOUCH){
            touchPosition p;
            hidTouchRead(&p);
            if(p.px>=20&&p.px<300&&p.py>=174&&p.py<222)break;
        }
        if(keys&KEY_B)break;
        u64 now=osGetTime();
        if(now-start>=90000||now-last>=4000){message="Scan timed out";goto done;}
        if(!event&&R_FAILED(CAMU_SetReceiving(&event,frame,PORT_CAM1,QR_BYTES,(s16)unit)))goto done;
        Result r=svcWaitSynchronization(event,16000000LL);
        if(R_DESCRIPTION(r)==RD_TIMEOUT)continue;
        if(R_FAILED(r))goto done;
        svcCloseHandle(event);
        event=0;
        last=osGetTime();
        GSPGPU_InvalidateDataCache(frame,QR_BYTES);
        qrPreview(frame);
        u8 *gray=quirc_begin(q,NULL,NULL);
        for(int i=0;i<QR_W*QR_H;i++){
            u16 v=frame[i];
            gray[i]=((v>>11)*4+((v>>5)&63)*5+(v&31)*2)>>1;
        }
        // DMA may use the frame again while quirc processes its private copy.
        if(R_FAILED(CAMU_SetReceiving(&event,frame,PORT_CAM1,QR_BYTES,(s16)unit)))goto done;
        const char *result=qrRead(q,out,cap);
        if(result){message=result;goto done;}
    }
    message="Scan cancelled";
done:
    if(capturing)CAMU_StopCapture(PORT_CAM1);
    if(active){
        CAMU_ClearBuffer(PORT_CAM1);
        CAMU_Activate(SELECT_NONE);
    }
    if(event)svcCloseHandle(event);
    if(initialized)camExit();
    if(frame)linearFree(frame);
    if(q)quirc_destroy(q);
    snprintf(status,sizeof status,"%s",message);
    return !*message;
}
#endif
