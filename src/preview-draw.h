/* The LCD is the browser canvas. All chrome stays on the touch screen. */
#ifdef T3DS_SIM
static void drawSampleBrowser(void){
    const u16 paper=RGB(248,248,245),inkColor=RGB(35,44,55),ocean=RGB(5,112,101);
    box(&top,0,0,400,240,0,paper);
    int dy=-sampleWeb.scroll,countDone=0;
    for(int i=0;i<3;i++)countDone+=sampleWeb.selected[i];
    text(&top,18,dy+43,"Release checklist",LARGE,inkColor,300);
    char progress[24];snprintf(progress,sizeof progress,"%d of 3 ready",countDone);
    rightText(&top,382,dy+48,progress,SMALL,ocean,94);
    box(&top,18,dy+72,364,4,2,RGB(219,224,224));
    if(countDone)box(&top,18,dy+72,364*countDone/3,4,2,ocean);
    const char *names[]={"Update the sidebar","Check the mobile layout","Publish the demo"};
    for(int i=0;i<3;i++){
        int y=dy+84+i*40;
        box(&top,16,y,368,36,6,RGB(234,237,235));
        box(&top,28,y+9,18,18,5,sampleWeb.selected[i]?ocean:RGB(179,188,191));
        if(sampleWeb.selected[i]){
            for(int j=0;j<10;j++)box(&top,32+j,y+20-abs(j-3),2,2,0,INK);
        }else box(&top,30,y+11,14,14,3,paper);
        text(&top,58,MID(y,36,BODY),names[i],BODY,inkColor,315);
    }
    text(&top,18,dy+217,"Release notes",BODY,inkColor,300);
    box(&top,17,dy+242,366,46,7,RGB(222,229,226));
    text(&top,28,dy+257,*sampleWeb.text?sampleWeb.text:"Add a note with X",BODY,inkColor,340);
    box(&top,0,0,400,34,0,RGB(22,59,61));
    text(&top,18,9,"Atlas",BODY,INK,90);
    rightText(&top,382,10,"Workspace   /   May release",SMALL,RGB(183,225,209),245);
}
#endif
static void previewDraw(void){
    if(!preview.active)return;
    if(preview.ready){
#ifdef T3DS_SIM
        if(!preview.device)drawSampleBrowser();else
#endif
        memcpy(top.frameBuffer,preview.pixels,sizeof preview.pixels);
        if(preview.pointing&&preview.vw&&preview.vh&&!preview.device){
            int x=(400-preview.fw)/2+(2*preview.x+1)*preview.fw/(2*preview.vw);
            int y=(240-preview.fh)/2+(2*preview.y+1)*preview.fh/(2*preview.vh);
            dot(&top,x,y,6,BG);dot(&top,x,y,5,INK);dot(&top,x,y,3,browserOwns()?ACCENT:TEAL);
        }
        return;
    }
    box(&top,0,0,400,240,0,BG);
    text(&top,18,93,preview.device?"Device screenshot":"Browser preview",LARGE,INK,364);
    text(&top,18,125,preview.error?preview.error:"Waiting for first frame...",BODY,
         preview.error?AMBER:SOFT,364);
}
static void browserButton(int x,int y,int w,int h,const char *label,bool enabled,bool primary){
    box(&bottom,x,y,w,h,7,!enabled?PANEL:primary?ACCENT:RAISED);
    centered(&bottom,x,y,w,h,label,SMALL,!enabled?MUTED:primary?BG:INK);
}
static void drawBrowserKey(int x,int y,int w,int h,int id,const char *label,bool enabled){
    box(&bottom,x,y,w,h,7,enabled?RAISED:PANEL);
    icon(&bottom,x+w/2,y+(label?14:h/2),id,20,enabled?INK:MUTED);
    if(label)centered(&bottom,x,y+25,w,17,label,SMALL,enabled?SOFT:MUTED);
}
static void browserPanel(void){
    box(&bottom,0,0,320,240,0,DRAWER);
    if(preview.menu&&!preview.error){
        json_t *rows=GET(preview.menu,"options");int n=(int)json_array_size(rows),start=browserMenuStart();
        text(&bottom,10,9,"Choose an option",BODY,INK,255);
        for(int i=0;i<5&&i+start<n;i++){
            int y=40+i*34;json_t *it=json_array_get(rows,i+start);
            if(i+start==preview.menuIndex)box(&bottom,7,y,306,32,8,SELECTED);
            text(&bottom,17,y+8,str(it,"label"),BODY,IS(it,"disabled")?MUTED:INK,288);
        }
        buttonHint(&bottom,12,225,"B","Cancel",125);
        buttonHint(&bottom,182,225,"A","Choose",120);return;
    }
    bool own=browserOwns(),enable=browserAtPoint();
    bool access=preview.error||(preview.controlKnown&&preview.owner!=VIEW_OTHER&&(!preview.interactive||preview.canOperate));
    browserButton(7,4,44,30,"B Exit",true,false);
    const char *label=preview.error?"Disconnected":!preview.controlKnown?"Connecting":
        own?"In control":preview.owner==VIEW_AGENT?"Agent in control":
        preview.owner==VIEW_OTHER?"Other viewer":preview.interactive&&!preview.canOperate?"Read-only":"Watching";
    dot(&bottom,63,12,3,own?TEAL:preview.error?RED:ACCENT);
    text(&bottom,72,4,label,SMALL,INK,131);
    text(&bottom,60,19,preview.error?"Y to retry":browserCanAnswer()?"Page dialog":own?"Tap or drag to scroll":!access?"View only":"A to control",SMALL,MUTED,145);
    browserButton(211,4,102,30,preview.error?"Retry":own?"Release":
                  preview.interactive&&preview.canOperate?"Take control":"Control",access,!own&&access);
    if(browserCanAnswer()){
        inspector.length=0;
        wrapLog(&inspector,str(preview.dialog,"message"),PLAIN,290);
        box(&bottom,8,39,304,108,7,PANEL);
        for(int i=0;i<BROWSER_DIALOG_LINES&&i+preview.dialogLine<inspector.length;i++)
            text(&bottom,15,43+17*i,inspector.text[i+preview.dialogLine],BODY,INK,290);
        if(inspector.length>BROWSER_DIALOG_LINES)
            scrollBar(&bottom,40,104,preview.dialogLine*104/BROWSER_DIALOG_LINES,inspector.length*104/BROWSER_DIALOG_LINES);
        if(!strcmp(str(preview.dialog,"type"),"prompt")){
            box(&bottom,8,152,304,36,7,RAISED);
            text(&bottom,17,163,"X  Reply",SMALL,ACCENT,66);
            text(&bottom,84,163,preview.prompt,SMALL,INK,220);
        }else centered(&bottom,8,152,304,36,"Left / right to choose     A to confirm",SMALL,MUTED);
        browserButton(8,195,148,39,"Dismiss",!preview.dialogSent,!preview.dialogAccept);
        browserButton(164,195,148,39,preview.dialogSent?"Waiting...":"Accept",!preview.dialogSent,preview.dialogAccept);
        return;
    }
    box(&bottom,PAD_X-1,PAD_Y-1,PAD_W+2,PAD_H+2,1,RAISED);
    /* Copy exactly what the top panel displays, preserving aspect ratio. */
    if(preview.ready){
        for(int x=0;x<PAD_W;x++){
            int sx=(2*x+1)*400/(2*PAD_W);
            for(int y=0;y<PAD_H;y++){
                int sy=(2*y+1)*240/(2*PAD_H);
                bottom.frameBuffer[(x+PAD_X)*240+239-PAD_Y-y]=top.frameBuffer[sx*240+239-sy];
            }
        }
    }else centered(&bottom,PAD_X,PAD_Y,PAD_W,PAD_H,preview.error?"Check the top screen":"Waiting for video",BODY,MUTED);
    drawBrowserKey(264,40,49,46,IC_LINK,"URL",enable);
    drawBrowserKey(264,92,49,46,IC_BACKSPACE,"Del",enable);
    drawBrowserKey(264,144,49,46,IC_CORNER_DOWN_LEFT,"Enter",enable);
    drawBrowserKey(8,197,40,36,IC_ARROW_LEFT,NULL,enable);
    drawBrowserKey(54,197,40,36,IC_ARROW_RIGHT,NULL,enable);
    drawBrowserKey(100,197,40,36,IC_REFRESH,NULL,enable);
    browserButton(146,197,64,36,preview.vw==400&&preview.vh==240?"Wide":"Fit 3DS",enable,false);
    box(&bottom,216,197,97,36,7,enable?ACCENT:PANEL);
    icon(&bottom,234,215,IC_KEYBOARD,20,enable?BG:MUTED);
    centered(&bottom,246,197,58,36,"X  Type",SMALL,enable?BG:MUTED);
    if(preview.hint[0]||preview.dialog){
        box(&bottom,10,156,246,30,6,BG);
        centered(&bottom,14,156,238,30,preview.dialog?"Answer the dialog on the host":preview.hint,SMALL,INK);
    }
}
