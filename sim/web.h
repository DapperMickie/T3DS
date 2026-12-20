/* WASI reactor for a self-contained, network-free preview of the same UI.
   The host just copies the font in, forwards HID and reads the RGB565 buffers. */
#define EXPORT(name) __attribute__((export_name(#name)))
static int lastX,lastY;
static char key[64],lastKey[64];
EXPORT(pageName) const char *pageName(void){
    if(cameraMode)return cameraMode!=CAM_PHOTO?"QR viewfinder":lens.frozen?"Review photo":"Camera";
    if(preview.active)return !preview.device?"Browser preview":preview.interactive?"Control device":"Device screen";
    if(termPage()&&term.keyboard)return "Terminal keys";
    if(onPage())return currentPage()->name;
    if(view==OVERLAY)return panel==MACHINES?"Environments":panel==HOME?"Settings":"Overlay";
    if(usageOpen())return metricName[metric];
    if(trackerOpen())return ticketTitle();
    return view==CHAT?"Conversation":tabName[tab];
}
EXPORT(fontSheet) u8 *fontSheet(void){return sheet;}
EXPORT(keyBuffer) char *keyBuffer(void){return key;}
EXPORT(textBuffer) char *textBuffer(void){return typed;}
EXPORT(initialText) char *initialText(void){return initial;}
EXPORT(promptTitle) char *promptTitle(void){return asking?hint:NULL;}
EXPORT(pixels) u16 *pixels(int screen){return fbs[screen==1];}
EXPORT(boot) void boot(void){interactive=true;start();draw();}
EXPORT(streaming) int streaming(void){return demoStreaming()||(demoClock>=0&&sidebar.synced);}
EXPORT(nextChunk) void nextChunk(void){demoAdvance();demoSidebarStep();draw();}
EXPORT(dispatch) void dispatch(int x,int y,int elapsed){
    if(elapsed>0)now+=elapsed;
    asking=false;
    if(!strcmp(key,"stream"))demoStart();
    else if(!strcmp(key,"sidebar"))demoSidebar();
    else if(!strcmp(key,"inbox"))demoInbox(false);
    else if(!strcmp(key,"rich"))demoRich();
    else if(!strcmp(key,"activity"))demoActivity();
    else if(!strcmp(key,"hold")){
        lastX=x;lastY=y;
        stylus(x,y,true);
    }else if(!strcmp(key,"release")){
        COPY(lastKey,"tap");stylus(0,0,false);tick();
    }else if(!strcmp(key,"submit")){
        if(!strcmp(lastKey,"tap"))touchTap(lastX,lastY);
        else press(button(lastKey));
        typed[0]=0;
    }else if(!strcmp(key,"cancel")){
        typed[0]=0;
    }else{
        COPY(lastKey,key);press(button(key));
    }
    draw();
}
