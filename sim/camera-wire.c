/* Exercise the handheld camera path with synthetic RGB565 DMA frames.
   No camera, SD card, network or real pairing data is used. */
#include <3ds.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <setjmp.h>
#include <string.h>
#include <jansson.h>
#include <jpeglib.h>
#include <mbedtls/base64.h>
#include "third_party/qrcodegen/qrcodegen.h"
#include "third_party/quirc/quirc.h"

typedef int16_t s16;
enum {SELECT_OUT1=1,SELECT_NONE=0,SIZE_VGA,CONTEXT_A,OUTPUT_RGB_565,FRAME_RATE_15,PORT_CAM1,RD_TIMEOUT};
static u16 *pending;
static Handle handle;
static int initialized,active,running,reviewed,added;
static bool complete,failReceive;
static u64 clockMs=100;
static u32 held;
static touchPosition touch;
u64 osGetTime(void){return clockMs;}
u32 hidKeysHeld(void){return held;}
void hidTouchRead(touchPosition *t){*t=touch;}
#define linearAlloc malloc
#define linearFree free
#define R_DESCRIPTION(x) (x)
static Result camInit(void){assert(!initialized);initialized=1;return 0;}
static void camExit(void){assert(initialized&&!active&&!running);initialized=0;}
static Result CAMU_Activate(int which){assert(initialized);active=which;return 0;}
static Result CAMU_StartCapture(int port){assert(port==PORT_CAM1&&active);running=1;return 0;}
static void CAMU_StopCapture(int port){assert(running&&port==PORT_CAM1);running=0;}
static Result CAMU_GetMaxBytes(u32 *unit,int w,int h){assert(w==640&&h==480);*unit=5120;return 0;}
#define CAMU_SetSize(a,b,c) 0
#define CAMU_SetOutputFormat(a,b,c) 0
#define CAMU_SetFrameRate(a,b) 0
#define CAMU_SetAutoExposure(a,b) 0
#define CAMU_SetTrimming(a,b) 0
#define CAMU_SetTransferBytes(a,b,c,d) 0
static Result CAMU_ClearBuffer(int port){assert(port==PORT_CAM1);return 0;}
static Result CAMU_SetReceiving(Handle *event,u16 *p,int port,int bytes,s16 unit){
    assert(!pending&&running&&port==PORT_CAM1&&bytes==640*480*2&&unit==5120);
    if(failReceive)return -1;
    pending=p;*event=++handle;complete=false;return 0;
}
static Result svcWaitSynchronization(Handle e,int timeout){
    assert(e==handle&&pending&&timeout==0);return complete?0:RD_TIMEOUT;
}
static void svcCloseHandle(Handle e){assert(e==handle&&pending);pending=NULL;}
static void GSPGPU_InvalidateDataCache(u16 *p,int n){assert(complete&&p&&n==640*480*2);}
static u16 pixels[400*240];
static PrintConsole top={.frameBuffer=pixels},bottom;
enum {BG,SOFT,DRAWER,ACCENT,IC_CAMERA,IC_QRCODE,LARGE,INK,RAISED,BODY,SMALL,RED,MUTED};
static void box(PrintConsole *c,int x,int y,int w,int h,int radius,int color){
    (void)radius;
    if(c==&top)for(int i=x;i<x+w;i++)for(int j=y;j<y+h;j++)pixels[i*240+239-j]=color;
}
#define icon(...) ((void)0)
#define text(...) ((void)0)
#define centered(c,x,y,w,h,t,s,k) ((void)(t),(void)(k))
#define COPY(a,b) snprintf(a,sizeof(a),"%s",b)
static char status[96];
static void wipeBytes(void *p,size_t n){memset(p,0,n);}
typedef struct {struct jpeg_error_mgr base;jmp_buf jump;} PreviewJpegError;
static void previewJpegFail(j_common_ptr c){longjmp(((PreviewJpegError*)c->err)->jump,1);}
static void previewQuiet(j_common_ptr c){(void)c;}
static struct TestPage {int kind;json_t *args;} page={.kind=1};
static struct TestPage *currentPage(void){return &page;}
static const char link[]="http://100.64.0.4:3773/pair#token=offline-example";
static bool readPairingLink(const char *s){return !strcmp(link,s);}
static void discardPairing(void){}
static void reviewPairing(void){reviewed++;}
static void renderPage(void){}
static bool linkedPrompt(const char *s,char *out,size_t cap){
    (void)s;(void)out;(void)cap;return false;
}
enum {CAM_IDLE,CAM_PAIR,CAM_PROMPT,CAM_PHOTO,INSERT_IMPORT};
static void showPage(int kind,json_t *v){(void)kind;json_decref(v);assert(0);}
static int cameraMode;
static json_t *attachmentItem(const char *name,size_t n){
    assert(strstr(name,".jpg")&&n);return json_object();
}
static void addDraftFile(json_t *args,json_t *item,bool photo){
    assert(photo&&args==page.args&&!added);
    json_t *b64=json_object_get(item,"photo");size_t n=json_string_length(b64),used=0;
    unsigned char *data=malloc(n);
    assert(data&&mbedtls_base64_decode(data,n,&used,(const unsigned char *)json_string_value(b64),n)==0);
    struct jpeg_decompress_struct j={0};struct jpeg_error_mgr err;
    j.err=jpeg_std_error(&err);jpeg_create_decompress(&j);jpeg_mem_src(&j,data,used);
    assert(jpeg_read_header(&j,TRUE)==JPEG_HEADER_OK);
    assert(j.image_width==640&&j.image_height==480);
    j.out_color_space=JCS_RGB;jpeg_start_decompress(&j);
    unsigned char rgb[640*3];JSAMPROW row=rgb;
    assert(jpeg_read_scanlines(&j,&row,1)==1);
    /* Green was in the frozen front buffer. The queued one is red. */
    assert(rgb[0]<10&&rgb[1]>245&&rgb[2]<10);
    jpeg_destroy_decompress(&j);free(data);json_decref(item);added++;
}

#define __3DS__
#include "src/qr-camera.h"

static void fill(u16 color){
    assert(pending&&pending!=lens.front&&!complete);
    for(int i=0;i<QR_W*QR_H;i++)pending[i]=color;
    clockMs+=67;complete=true;
}
static void feedQr(void){
    uint8_t tmp[qrcodegen_BUFFER_LEN_MAX],qr[qrcodegen_BUFFER_LEN_MAX];
    assert(qrcodegen_encodeText(link,tmp,qr,qrcodegen_Ecc_LOW,1,20,qrcodegen_Mask_AUTO,true));
    fill(0xffff);
    int side=qrcodegen_getSize(qr),scale=QR_H/(side+10);
    for(int y=0;y<side*scale;y++)for(int x=0;x<side*scale;x++)
        if(qrcodegen_getModule(qr,x/scale,y/scale))
            pending[((QR_H-side*scale)/2+y)*QR_W+(QR_W-side*scale)/2+x]=0;
}
static void closed(void){
    assert(!cameraMode&&!initialized&&!running&&!pending&&!lens.front&&!lens.back&&!lens.event);
}
static void input(u32 down,u32 holding){held=holding;viewfinderInput(down);}
int main(void){
    openViewfinder(CAM_PAIR);input(0,KEY_A);
    assert(pending&&!lens.ready);
    fill(0x001f);input(0,KEY_A);drawViewfinder();
    assert(lens.ready&&!lens.armed&&pixels[200*240+100]==0x001f);
    feedQr();input(0,KEY_A);assert(!lens.armed&&!reviewed);
    input(0,0);assert(lens.armed&&!reviewed);
    /* A new DMA frame has finished, but it has not been displayed. */
    fill(0);input(KEY_A,KEY_A);closed();assert(reviewed==1);

    openViewfinder(CAM_PAIR);input(0,0);fill(0xffff);input(0,0);input(0,0);
    input(KEY_R,KEY_R);assert(*lens.hint&&cameraMode==CAM_PAIR&&reviewed==1);
    feedQr();input(0,0);assert(lens.armed);
    touch=(touchPosition){200,180};input(KEY_TOUCH,KEY_TOUCH);
    touch.py=50;input(0,KEY_TOUCH);input(0,0);assert(reviewed==1&&lens.armed);
    touch.py=180;input(KEY_TOUCH,KEY_TOUCH);input(0,0);closed();assert(reviewed==2);

    openViewfinder(CAM_PHOTO);input(0,0);fill(0x001f);input(0,0);input(0,0);
    input(KEY_A,KEY_A);assert(lens.frozen&&!added);
    fill(0xf800);input(0,0);drawViewfinder();assert(pixels[200*240+100]==0x001f);
    input(KEY_B,KEY_B);assert(!lens.frozen&&!added);
    fill(0x07e0);input(0,0);drawViewfinder();assert(pixels[200*240+100]==0x07e0);
    input(KEY_R,KEY_R);fill(0xf800);input(0,0);input(KEY_A,KEY_A);
    closed();assert(added==1);
    openViewfinder(CAM_PAIR);input(0,0);input(KEY_B,KEY_B);closed();
    openViewfinder(CAM_PAIR);input(0,0);clockMs+=7000;input(0,0);closed();assert(strstr(status,"timed out"));
    failReceive=true;openViewfinder(CAM_PAIR);input(0,0);closed();assert(*status);
    puts("PASS native camera frames, manual QR scan, drag cancellation, JPEG retake, timeout and cleanup");
}
