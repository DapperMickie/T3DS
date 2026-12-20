/* Run from sim/out. The UI and all touch / button logic come from main.c. */
#define T3DS_SIM
#ifndef T3DS_WEB
#define T3DS_TEST_HTTP
#endif
#include "../src/main.c"
CFNT_s *g_sharedFont; static CFNT_s font; static TGLP_s tg; static charWidthInfo_s cw[95];
static u8 sheet[16+95*3+256*512/2];
Result fontEnsureMapped(void){
#ifndef T3DS_WEB
    FILE *f=fopen("font.bin","rb");
    if(!f)return -1;
    size_t read=fread(sheet,1,sizeof sheet,f);fclose(f);
    if(read!=sizeof sheet)return -1;
#endif
    u16 h[8];memcpy(h,sheet,sizeof h);
    tg.sheetWidth=h[0];tg.sheetHeight=h[1];tg.cellWidth=h[2];tg.cellHeight=h[3];tg.baselinePos=h[4];tg.nRows=h[6];tg.nLines=h[7];
    font.finf.lineFeed=h[5];tg.sheetFmt=0xB;tg.sheetSize=h[0]*h[1]/2;
    if(tg.sheetSize!=sizeof sheet-16-95*3)return -1;
    for(int i=0;i<95;i++)memcpy(&cw[i],sheet+16+i*3,3);
    tg.sheetData=sheet+16+95*3;
    font.finf.tglp=&tg; g_sharedFont=&font; return 0;
}
int fontGlyphIndexFromCodePoint(CFNT_s*f,u32 c){(void)f;return c>=32&&c<127?(int)c-32:31;}
charWidthInfo_s*fontGetCharWidthInfo(CFNT_s*f,int i){(void)f;return &cw[i];}
static u8 bitmap[256*8]; static PrintConsole def={{bitmap,0,256},0};
PrintConsole*consoleGetDefault(void){return &def;}
PrintConsole*consoleSelect(PrintConsole*c){return c;} void consoleClear(void){}
static touchPosition touch;
static u32 held;
static char typed[512];
static u64 now=1000; u64 osGetTime(void){return now;} void svcSleepThread(int64_t n){(void)n;}
static char hint[128],initial[2049];
static bool interactive;
#ifdef T3DS_WEB
static bool asking;
#endif
void swkbdInit(SwkbdState*a,int b,int c,int d){(void)a;(void)b;(void)c;(void)d;}
void swkbdSetHintText(SwkbdState*a,const char*b){(void)a;COPY(hint,b);}
void swkbdSetInitialText(SwkbdState*a,const char*b){(void)a;COPY(initial,b);}
void swkbdSetButton(SwkbdState*a,int b,const char*c,bool d){(void)a;(void)b;(void)c;(void)d;}
int swkbdInputText(SwkbdState*a,char*b,size_t c){
    (void)a;
    if(!typed[0]&&interactive){
#ifdef T3DS_WEB
        asking=true;
#else
        printf("ASK %s\n%s\n",hint,initial);fflush(stdout);
        if(fgets(typed,sizeof typed,stdin))typed[strcspn(typed,"\r\n")]=0;
#endif
    }
    if(!typed[0])return 0;
    copy(b,c,typed);typed[0]=0;return SWKBD_BUTTON_RIGHT;
}
void hidScanInput(void){} u32 hidKeysDown(void){return 0;} u32 hidKeysDownRepeat(void){return 0;} u32 hidKeysHeld(void){return held;} u32 hidKeysUp(void){return 0;}
void hidTouchRead(touchPosition*t){*t=touch;} void hidSetRepeatParameters(u32 a,u32 b){(void)a;(void)b;}
void gfxInit(int a,int b,bool c){(void)a;(void)b;(void)c;} void gfxExit(void){} void gfxSetDoubleBuffering(int a,bool b){(void)a;(void)b;}
static u16 fbs[2][400*240]; u8*gfxGetFramebuffer(int s,int a,u16*b,u16*c){(void)a;(void)b;(void)c;return (u8*)fbs[s];}
void gfxFlushBuffers(void){} void gfxSwapBuffers(void){} void gspWaitForVBlank(void){} bool aptMainLoop(void){return false;}

#ifndef T3DS_WEB
static void frame(FILE *file){
    draw();
    static u8 pixels[488][400][3];
    for(int y=0;y<488;y++)for(int x=0;x<400;x++){
        u16 p=0;
        if(y<240)p=fbs[0][x*240+239-y];
        else if(y>=248&&x>=40&&x<360)p=fbs[1][(x-40)*240+239-(y-248)];
        pixels[y][x][0]=((p>>11)*255+15)/31;
        pixels[y][x][1]=((p>>5&63)*255+31)/63;
        pixels[y][x][2]=((p&31)*255+15)/31;
    }
    assert(fwrite(pixels,1,sizeof pixels,file)==sizeof pixels);fflush(file);
}
#endif
static void step(u32 k){
    now+=17;
    update();
    input(k);
}
static void tick(void){for(int i=0;i<18;i++)step(0);}
static void press(u32 k){step(k);tick();}
static void stylus(int x,int y,bool down){
    touch=(touchPosition){x,y};
    u32 k=down&&!held?KEY_TOUCH:0;held=down?KEY_TOUCH:0;step(k);
}
static void touchTap(int x,int y){stylus(x,y,true);stylus(x,y,false);tick();}
static u32 button(const char *line){
    static const struct { const char *name; u32 k; } keys[]={
        {"a",KEY_A},{"b",KEY_B},{"x",KEY_X},{"y",KEY_Y},{"l",KEY_L},{"r",KEY_R},
        {"zl",KEY_ZL},{"zr",KEY_ZR},{"select",KEY_SELECT},{"up",KEY_DUP},{"down",KEY_DDOWN},
        {"left",KEY_DLEFT},{"right",KEY_DRIGHT},{"cup",KEY_CPAD_UP},{"cdown",KEY_CPAD_DOWN},
        {"cleft",KEY_CPAD_LEFT},{"cright",KEY_CPAD_RIGHT}
    };
    for(unsigned i=0;i<sizeof keys/sizeof *keys;i++)if(!strcmp(line,keys[i].name))return keys[i].k;
    return 0;
}
static void start(void){
    top.frameBuffer=fbs[0];bottom.frameBuffer=fbs[1];
    strcpy(session,"simulation");strcpy(hosts[0].name,"Desktop");strcpy(hosts[1].name,"Studio");count=2;
    strcpy(hosts[0].ip,"100.64.0.1");strcpy(hosts[1].ip,"100.64.0.2");hosts[0].port=hosts[1].port=3773;
    strcpy(liveKeys[0],"offline");strcpy(liveKeys[1],"offline");
    simData();loadProjects(false);readPreferences();chooseTab(firstTab);tick();
}
#include "stream-fixture.h"
#ifdef T3DS_WEB
#include "web.h"
#else
#include "checks.h"
int main(int argc,char **argv){
    start();
    interactive=argc>1&&!strcmp(argv[1],"--gui");
    if(argc>1&&!strcmp(argv[1],"--test"))checks();
    else {
        char line[1024];
        while(fgets(line,sizeof line,stdin)){
            line[strcspn(line,"\r\n")]=0;
            int x,y;
            if(sscanf(line,"tap %d %d",&x,&y)==2)touchTap(x,y);
            else if(sscanf(line,"hold %d %d",&x,&y)==2)stylus(x,y,true);
            else if(!strcmp(line,"release")){stylus(0,0,false);tick();}
            else if(!strncmp(line,"type ",5))COPY(typed,line+5);
            else if(!strcmp(line,"offline"))simOffline=!simOffline;
            else if(!strcmp(line,"stream"))demoStart();
            else if(!strcmp(line,"rich"))demoRich();
            else if(!strcmp(line,"activity"))demoActivity();
            else if(!strcmp(line,"sidebar"))demoSidebar();
            else if(!strcmp(line,"inbox"))demoInbox(false);
            else if(!strcmp(line,"chunk")){demoAdvance();demoSidebarStep();}
            else if(!strcmp(line,"wait")){now+=3500;tick();}
            else press(button(line));
            frame(stdout);
        }
    }
    resetNavigation();disconnectLive();json_decref(catalog);freeProjects();
    json_decref(sampleProjects);json_decref(sampleThreads);
    return 0;
}
#endif
