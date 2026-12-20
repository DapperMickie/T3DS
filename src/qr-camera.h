#pragma once
#ifndef T3DS_SIM
#include "third_party/quirc/quirc.h"

enum { QR_W=640, QR_H=480, QR_BYTES=QR_W*QR_H*2 };

static void qrPreview(const u16 *frame,bool photo){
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
    centered(&bottom,10,14,300,38,photo?"Take a photo":"Scan QR code",LARGE,INK);
    centered(&bottom,10,64,300,26,photo?"A or R to capture":"Keep all four corners in view.",BODY,INK);
    centered(&bottom,10,91,300,26,photo?"Use the outer camera.":"Move closer and hold still.",BODY,SOFT);
    centered(&bottom,10,118,300,26,photo?"Only saved in this draft.":"Avoid glare on the screen.",BODY,SOFT);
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
        if(n>2048||n>=cap)return "QR code too long";
        if(!n||memchr(data.payload,0,n))return "Invalid QR code";
        memcpy(out,data.payload,n);
        out[n]=0;
        return "";
    }
    return NULL;
}

/* Store a compressed image with the draft. No SD file or upload is
   needed until the user confirms a send. */
typedef struct {
    struct jpeg_compress_struct jpeg;
    unsigned char *data;
    unsigned long size;
} CameraJpeg;
static json_t *cameraFrame(const u16 *pixels){
    CameraJpeg *photo=calloc(1,sizeof *photo);if(!photo)return NULL;
    struct jpeg_compress_struct *c=&photo->jpeg;
    PreviewJpegError err;
    c->err=jpeg_std_error(&err.base);
    err.base.error_exit=previewJpegFail;err.base.output_message=previewQuiet;
    if(setjmp(err.jump)){jpeg_destroy_compress(c);free(photo->data);free(photo);return NULL;}
    jpeg_create_compress(c);jpeg_mem_dest(c,&photo->data,&photo->size);
    c->image_width=QR_W;c->image_height=QR_H;c->input_components=3;c->in_color_space=JCS_RGB;
    jpeg_set_defaults(c);jpeg_set_quality(c,85,TRUE);jpeg_start_compress(c,TRUE);
    unsigned char row[QR_W*3];JSAMPROW scan=row;
    while(c->next_scanline<QR_H){
        const u16 *line=pixels+c->next_scanline*QR_W;
        for(int i=0;i<QR_W;i++){
            int v=line[i];row[i*3]=(v>>11)*255/31;row[i*3+1]=((v>>5)&63)*255/63;row[i*3+2]=(v&31)*255/31;
        }
        jpeg_write_scanlines(c,&scan,1);
    }
    jpeg_finish_compress(c);jpeg_destroy_compress(c);
    size_t capacity=4*((photo->size+2)/3)+1,len=0;
    unsigned char *enc=malloc(capacity);json_t *item=NULL;
    if(enc&&!mbedtls_base64_encode(enc,capacity,&len,photo->data,photo->size)){
        char name[64];snprintf(name,sizeof name,"camera-%llu.jpg",(unsigned long long)osGetTime());
        item=attachmentItem(name,photo->size);
        if(json_object_set_new(item,"photo",json_stringn((const char*)enc,len))){json_decref(item);item=NULL;}
    }
    free(enc);free(photo->data);free(photo);return item;
}
static bool cameraSession(char *out,size_t cap,json_t **photo){
    const char *message="Camera unavailable";
    struct quirc *q=NULL;
    u16 *frame=NULL;
    Handle event=0;
    u32 unit=0;
    bool initialized=false,active=false,capturing=false;
    bool shutter=false;
    if(!photo&&(!out||!cap)){message="Invalid QR buffer";goto done;}
    if(out)out[0]=0;
    qrPreview(NULL,photo!=NULL);
    if(!photo)q=quirc_new();
    frame=linearAlloc(QR_BYTES);
    if(!frame||(!photo&&(!q||quirc_resize(q,QR_W,QR_H)<0))){message="Low memory";goto done;}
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
        if(keys&(KEY_A|KEY_R))shutter=true;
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
        qrPreview(frame,photo!=NULL);
        if(photo){
            if(!shutter)continue;
            *photo=cameraFrame(frame);message=*photo?"":"Photo could not be saved";goto done;
        }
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
    message=photo?"Photo cancelled":"Scan cancelled";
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
static bool scanPairingQr(char *out,size_t cap){return cameraSession(out,cap,NULL);}
static json_t *captureAttachment(void){
    json_t *result=NULL;cameraSession(NULL,0,&result);return result;
}
#endif
