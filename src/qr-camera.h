#pragma once
/* The viewfinder runs in the regular frame loop. The opening tap or A
   press must be released before a new press can latch the visible image.
   No QR scan, JPEG encoding or draft change happens during preview. */
enum { QR_W=640, QR_H=480, QR_BYTES=QR_W*QR_H*2 };
static struct {
    int owner;
    bool ready,armed,frozen,touch;
    int button;
    char hint[80];
    u64 last;
#ifdef __3DS__
    u16 *front,*back;
    Handle event;
    u32 unit;
    bool initialized,active,capturing;
#endif
} lens;
#ifdef __3DS__
#include "third_party/quirc/quirc.h"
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
static bool startLens(void){
    lens.front=linearAlloc(QR_BYTES);
    lens.back=linearAlloc(QR_BYTES);
    if(!lens.front||!lens.back){strcpy(status,"Low memory for camera");return false;}
    if(R_FAILED(camInit()))return false;
    lens.initialized=true;
    if(R_FAILED(CAMU_SetSize(SELECT_OUT1,SIZE_VGA,CONTEXT_A))||
       R_FAILED(CAMU_SetOutputFormat(SELECT_OUT1,OUTPUT_RGB_565,CONTEXT_A))||
       R_FAILED(CAMU_SetFrameRate(SELECT_OUT1,FRAME_RATE_15))||
       R_FAILED(CAMU_SetAutoExposure(SELECT_OUT1,true))||
       R_FAILED(CAMU_SetTrimming(PORT_CAM1,false))||
       R_FAILED(CAMU_GetMaxBytes(&lens.unit,QR_W,QR_H))||!lens.unit||lens.unit>32767||
       R_FAILED(CAMU_SetTransferBytes(PORT_CAM1,lens.unit,QR_W,QR_H))||
       R_FAILED(CAMU_Activate(SELECT_OUT1)))return false;
    lens.active=true;
    if(R_FAILED(CAMU_ClearBuffer(PORT_CAM1))||R_FAILED(CAMU_StartCapture(PORT_CAM1)))return false;
    lens.capturing=true;return true;
}
static const char *scanVisibleQr(char *out,size_t cap){
    struct quirc *q=quirc_new();
    if(!q||quirc_resize(q,QR_W,QR_H)<0){if(q)quirc_destroy(q);return "Low memory for QR";}
    u8 *gray=quirc_begin(q,NULL,NULL);
    for(int i=0;i<QR_W*QR_H;i++){
        u16 v=lens.front[i];
        gray[i]=((v>>11)*4+((v>>5)&63)*5+(v&31)*2)>>1;
    }
    const char *error=qrRead(q,out,cap);quirc_destroy(q);
    return error?error:"No code found. Move closer and try again.";
}
#else
/* The demonstration never uses a webcam or a real environment link. */
static const char *scanVisibleQr(char *out,size_t cap){
    snprintf(out,cap,"%s",cameraMode==CAM_PAIR?"http://100.64.0.3:3773/pair#token=sample-only":
             "https://demo.invalid/new?prompt=Check+the+search+results.");
    return "";
}
#endif
static void closeViewfinder(void){
#ifdef __3DS__
    if(lens.capturing)CAMU_StopCapture(PORT_CAM1);
    if(lens.active){CAMU_ClearBuffer(PORT_CAM1);CAMU_Activate(SELECT_NONE);}
    if(lens.event)svcCloseHandle(lens.event);
    if(lens.initialized)camExit();
    if(lens.front)linearFree(lens.front);
    if(lens.back)linearFree(lens.back);
#else
    wipeBytes(qrPixels,sizeof qrPixels);
#endif
    cameraMode=CAM_IDLE;memset(&lens,0,sizeof lens);
}
static void openViewfinder(int mode){
    if(cameraMode||!currentPage())return;
    status[0]=0;
    cameraMode=mode;lens.owner=currentPage()->kind;lens.last=osGetTime();
#ifdef T3DS_SIM
    uint8_t tmp[qrcodegen_BUFFER_LEN_MAX];
    if(mode!=CAM_PHOTO)qrcodegen_encodeText("T3DS demo",tmp,qrPixels,qrcodegen_Ecc_LOW,
        1,4,qrcodegen_Mask_AUTO,true);
#endif
}
static bool nextViewfinderFrame(void){
#ifdef __3DS__
    if(!lens.initialized){
        if(!startLens())goto fail;
        lens.last=osGetTime();
    }
    if(osGetTime()-lens.last>=6000){strcpy(status,"Camera timed out. Try opening again");goto fail;}
    bool changed=false;
    if(lens.event){
        Result r=svcWaitSynchronization(lens.event,0);
        if(R_DESCRIPTION(r)==RD_TIMEOUT)return false;
        if(R_FAILED(r))goto fail;
        svcCloseHandle(lens.event);lens.event=0;
        lens.last=osGetTime();
        if(!lens.frozen){
            GSPGPU_InvalidateDataCache(lens.back,QR_BYTES);
            u16 *old=lens.front;lens.front=lens.back;lens.back=old;
            lens.ready=changed=true;
        }
    }
    if(R_FAILED(CAMU_SetReceiving(&lens.event,lens.back,PORT_CAM1,QR_BYTES,(s16)lens.unit)))goto fail;
    return changed;
fail:
    closeViewfinder();if(!*status)strcpy(status,"Camera unavailable");return true;
#elif defined(T3DS_SIM)
    if(!lens.ready){lens.ready=true;return true;}
    return false;
#else
    closeViewfinder();strcpy(status,"No camera");return true;
#endif
}
static void takePicture(void){
    if(cameraMode==CAM_PHOTO){
        if(!lens.frozen){lens.frozen=true;lens.armed=false;return;}
#ifdef __3DS__
        json_t *photo=cameraFrame(lens.front);
#else
        json_t *photo=attachmentItem("camera-demo.jpg",3);putString(photo,"photo","/9j/");
#endif
        if(!photo){COPY(lens.hint,"Could not save this photo");return;}
        closeViewfinder();addDraftFile(currentPage()->args,photo,true);renderPage();
        return;
    }
    char link[2049]={0};const char *error=scanVisibleQr(link,sizeof link);
    if(*error)COPY(lens.hint,error);
    else if(cameraMode==CAM_PAIR){
        if(readPairingLink(link)){closeViewfinder();reviewPairing();}
        else{discardPairing();COPY(lens.hint,"Use a T3 Code pairing QR. Try again.");}
    }else{
        char content[2049]={0};
        if(linkedPrompt(link,content,sizeof content)){
            closeViewfinder();showPage(INSERT_IMPORT,json_pack("{s:s}","prompt",content));
        }else COPY(lens.hint,"Use a T3 prompt QR. Try again.");
        wipeBytes(content,sizeof content);
    }
    wipeBytes(link,sizeof link);
}
static int lensButton(void){
    touchPosition t;hidTouchRead(&t);
    if(t.py<161||t.py>=219)return 0;
    if(t.px>=14&&t.px<114)return -1;
    if(t.px>=122&&t.px<306)return 1;
    return 0;
}
static bool viewfinderInput(u32 keys){
    if(!currentPage()||lens.owner!=currentPage()->kind){closeViewfinder();return true;}
    u32 held=hidKeysHeld();int button=(keys&KEY_B)?-1:0;
    bool redraw=false;
    if(!lens.armed&&lens.ready&&!((held|keys)&(KEY_A|KEY_L|KEY_R|KEY_TOUCH))){
        lens.armed=true;redraw=true;
    }
    if(keys&KEY_TOUCH){
        lens.touch=true;lens.button=lensButton();redraw=true;
        if(!lens.armed&&lens.button>0)lens.button=0;
    }else if(lens.touch){
        if(held&KEY_TOUCH){
            if(lens.button!=lensButton()){lens.button=0;redraw=true;}
        }else{
            if(!button)button=lens.button;
            lens.touch=false;lens.button=0;redraw=true;
        }
    }
    if(!button&&lens.armed&&(keys&(KEY_A|KEY_R|KEY_L)))button=1;
    if(button<0){
        if(lens.frozen){lens.frozen=lens.armed=false;lens.hint[0]=0;}
        else closeViewfinder();
        return true;
    }
    if(button>0&&lens.ready&&lens.armed){
        lens.armed=false;lens.hint[0]=0;
        takePicture();return true;
    }
    return nextViewfinderFrame()||redraw;
}
static void drawViewfinder(void){
    bool photo=cameraMode==CAM_PHOTO;
    box(&top,0,0,400,240,0,BG);
    if(lens.ready){
#ifdef __3DS__
        /* Show the whole 4:3 image without clipping any corner of a QR. */
        for(int y=0;y<240;y++)for(int x=0;x<320;x++)
            top.frameBuffer[(x+40)*240+239-y]=lens.front[2*y*QR_W+2*x];
#else
        box(&top,40,0,320,240,0,0x21c9);
        if(photo){icon(&top,200,101,IC_CAMERA,20,0xffff);centered(&top,60,122,280,24,"Sample photo",BODY,0xffff);}
        else{
            int n=qrcodegen_getSize(qrPixels);
            box(&top,105,25,190,190,2,0xffff);
            for(int y=0;y<n;y++)for(int x=0;x<n;x++)if(qrcodegen_getModule(qrPixels,x,y))
                box(&top,200-7*n/2+7*x,120-7*n/2+7*y,7,7,0,0);
        }
#endif
        for(int j=0;j<4;j++){
            int x=j&1?348:49,y=j&2?227:10;
            box(&top,x-(j&1?15:0),y,18,3,0,0xffff);
            box(&top,x,y-(j&2?15:0),3,18,0,0xffff);
        }
    }else centered(&top,0,96,400,48,"Opening camera…",BODY,SOFT);
    box(&bottom,0,0,320,240,0,DRAWER);
    icon(&bottom,30,31,photo?IC_CAMERA:IC_QRCODE,20,ACCENT);
    text(&bottom,52,20,lens.frozen?"Review photo":photo?"Camera":cameraMode==CAM_PAIR?"Pair environment":"Import prompt",LARGE,INK,255);
    box(&bottom,14,55,292,1,0,RAISED);
    centered(&bottom,8,66,304,26,lens.frozen?"Use this photo in the draft?":photo?"Frame your photo on the top screen.":"Keep all four QR corners in view.",BODY,INK);
    centered(&bottom,8,95,304,24,lens.frozen?"Nothing has been sent.":"Press A or R, or tap below.",BODY,SOFT);
    if(*lens.hint)centered(&bottom,4,126,312,24,lens.hint,SMALL,RED);
#ifdef T3DS_SIM
    else centered(&bottom,4,126,312,24,"Simulated viewfinder",SMALL,MUTED);
#endif
    box(&bottom,14,161,100,58,12,lens.button<0?ACCENT:RAISED);
    centered(&bottom,14,161,100,58,lens.frozen?"B  Retake":"B  Cancel",BODY,lens.button<0?BG:INK);
    bool active=lens.ready&&(lens.armed||lens.frozen);
    box(&bottom,122,161,184,58,12,active?(lens.button>0?INK:ACCENT):RAISED);
    centered(&bottom,122,161,184,58,lens.frozen?"A  Use photo":photo?"A  Take photo":"A  Scan QR",BODY,active?BG:MUTED);
}
