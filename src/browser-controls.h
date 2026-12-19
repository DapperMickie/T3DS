/* The lower LCD mirrors the actual framebuffer, including its letterbox.
   Translate taps through that rectangle, then into the host's CSS viewport. */
enum { PAD_X=8,PAD_Y=40,PAD_W=250,PAD_H=150 };
static bool onBrowserPad(int x,int y){
    return x>=PAD_X&&x<PAD_X+PAD_W&&y>=PAD_Y&&y<PAD_Y+PAD_H;
}
static bool browserPosition(int x,int y){
    if(!onBrowserPad(x,y)||!browserAtPoint()||!preview.fw||!preview.fh)return false;
    int px=(2*(x-PAD_X)+1)*400/(2*PAD_W)-(400-preview.fw)/2;
    int py=(2*(y-PAD_Y)+1)*240/(2*PAD_H)-(240-preview.fh)/2;
    if(px<0||py<0||px>=preview.fw||py>=preview.fh)return false;
    preview.x=(2*px+1)*preview.vw/(2*preview.fw);
    preview.y=(2*py+1)*preview.vh/(2*preview.fh);
    return true;
}
static void browserText(bool url){
    if(!browserAtPoint())return;
    if(!keyboardButton(url?"Address on host":"Type into the selected field",url?"https://":"",url?"Go":"Insert"))return;
    if(url&&!browserURL(entry))browserHint("Use an http or https URL");
    else browserSend(json_pack("{s:s,s:s}","type",url?"navigate":"text",url?"url":"text",entry));
    memset(entry,0,sizeof entry);
}
static void browserResize(void){
    if(!browserAtPoint())return;
    int scale=(preview.vw==400&&preview.vh==240)?2:1;
    browserSend(json_pack("{s:s,s:o}","type","viewport","setting",browserSize(400*scale,240*scale)));
}
static void browserAccess(void){
    if(preview.error){reloadPage();return;}
    if(preview.owner==VIEW_OTHER){browserHint("Waiting for the other viewer");return;}
    if(!preview.interactive){
        currentPage()->mode=1;reloadPage();return;
    }
    if(!preview.controlKnown||!preview.canOperate){browserHint("Preview permission required");return;}
    bool release=browserOwns();
    if(browserSend(json_pack("{s:s}","type",release?"releaseControl":"takeControl")))currentPage()->mode=!release;
}
static int browserMenuStart(void){
    int n=(int)json_array_size(GET(preview.menu,"options"));
    return maxInt(0,minInt(n-5,preview.menuIndex-2));
}
static void browserMenuChoose(int index){
    json_t *row=json_array_get(GET(preview.menu,"options"),index);
    if(!row||IS(row,"disabled"))return;
    if(browserSend(json_pack("{s:s,s:s,s:i}","type","selectMenu","id",str(preview.menu,"id"),"index",index)))
        closeBrowserMenu();
}
enum { BROWSER_DIALOG_LINES=6 };
static void browserAnswer(bool accept){
    if(!browserCanAnswer()||preview.dialogSent)return;
    json_t *p=json_pack("{s:s,s:b}","type","dialog","accept",accept);
    if(accept&&!strcmp(str(preview.dialog,"type"),"prompt"))putString(p,"promptText",preview.prompt);
    if(browserSend(p)&&preview.dialog)preview.dialogSent=true;
}
static void browserPrompt(void){
    if(preview.dialogSent||strcmp(str(preview.dialog,"type"),"prompt"))return;
    if(keyboardButton("Reply to page",preview.prompt,"Done"))COPY(preview.prompt,entry);
    memset(entry,0,sizeof entry);
}
static void browserPress(u32 k){
    if(preview.menu){
        int n=(int)json_array_size(GET(preview.menu,"options"));
        if(k&KEY_B)closeBrowserMenu();
        else if(k&KEY_DUP)preview.menuIndex=maxInt(0,preview.menuIndex-1);
        else if(k&KEY_DDOWN)preview.menuIndex=minInt(n-1,preview.menuIndex+1);
        else if(k&KEY_A)browserMenuChoose(preview.menuIndex);
        return;
    }
    if(k&KEY_B){previousPage();return;}
    if(preview.error){if(k&KEY_Y)reloadPage();return;}
    if(!browserOwns()){if(k&KEY_A)browserAccess();return;}
    if(browserCanAnswer()){
        if(k&(KEY_DDOWN|KEY_DUP))preview.dialogLine=maxInt(0,minInt(inspector.length-BROWSER_DIALOG_LINES,
                preview.dialogLine+(k&KEY_DUP?-1:1)));
        else if(k&(KEY_DLEFT|KEY_DRIGHT))preview.dialogAccept=(k&KEY_DRIGHT)!=0;
        else if(k&KEY_X)browserPrompt();
        else if(k&KEY_A)browserAnswer(preview.dialogAccept);
        return;
    }
    if(preview.dialog){browserHint("Answer the dialog on the host");return;}
    if(!browserAtPoint())return;
    if(k&KEY_A)browserClick();
    else if(k&KEY_X)browserText(false);
    else if(k&KEY_Y)browserSend(json_pack("{s:s}","type","reload"));
    else if(k&KEY_SELECT)browserResize();
    else if(k&KEY_ZL)browserKey("Backspace",8);
    else if(k&KEY_ZR)browserKey("Enter",13);
    else if(k&(KEY_L|KEY_R))browserSend(json_pack("{s:s,s:i}","type","history","delta",k&KEY_L?-1:1));
    else if(k&(KEY_DUP|KEY_DDOWN|KEY_DLEFT|KEY_DRIGHT)){
        int dx=!!(k&KEY_DRIGHT)-!!(k&KEY_DLEFT),dy=!!(k&KEY_DDOWN)-!!(k&KEY_DUP);
        browserWheel(dx*maxInt(32,preview.vw/5),dy*maxInt(36,preview.vh/4));
    }else{
        int dx=!!(k&KEY_CPAD_RIGHT)-!!(k&KEY_CPAD_LEFT);
        int dy=!!(k&KEY_CPAD_DOWN)-!!(k&KEY_CPAD_UP);
        if(!dx&&!dy)return;
        preview.x=minInt(preview.vw-1,maxInt(0,preview.x+dx*maxInt(2,preview.vw/80)));
        preview.y=minInt(preview.vh-1,maxInt(0,preview.y+dy*maxInt(2,preview.vh/48)));
        browserMouse("move");
    }
}
static void browserTap(int x,int y){
    if(preview.menu){
        if(y<40||y>=210){closeBrowserMenu();return;}
        browserMenuChoose(browserMenuStart()+(y-40)/34);return;
    }
    if(y<37){
        if(x<55)browserPress(KEY_B);
        else if(x>=207)browserAccess();
        return;
    }
    if(browserCanAnswer()){
        if(y>=195&&y<235)browserAnswer(x>=160);
        else if(y>=152&&y<189)browserPrompt();
        return;
    }
    if(!browserOwns()){
        browserHint(preview.owner==VIEW_OTHER?"Waiting for the other viewer":
                    preview.interactive&&!preview.canOperate?"This session is view only":"Choose Control to interact");
        return;
    }
    if(onBrowserPad(x,y)){
        if(browserPosition(x,y))browserClick();
    }else if(y>=PAD_Y&&y<PAD_Y+PAD_H&&x>=263){
        if(y<90)browserText(true);
        else browserPress(y<140?KEY_ZL:KEY_ZR);
    }else if(y>=195){
        browserPress(x<52?KEY_L:x<98?KEY_R:x<144?KEY_Y:x<214?KEY_SELECT:KEY_X);
    }
}
static bool browserInput(u32 k){
    if(k&KEY_TOUCH){
        touchPosition t;hidTouchRead(&t);
        preview.tx=preview.prevX=t.px;preview.ty=preview.prevY=t.py;
        preview.down=true;preview.drag=false;return true;
    }
    if(preview.down){
        if(!(hidKeysHeld()&KEY_TOUCH)){
            preview.down=false;
            if(!preview.drag)browserTap(preview.tx,preview.ty);
            return true;
        }
        touchPosition t;hidTouchRead(&t);
        if(!preview.drag&&abs(t.px-preview.tx)<5&&abs(t.py-preview.ty)<5)return false;
        if(!preview.drag)preview.pointing=browserPosition(preview.tx,preview.ty);
        preview.drag=true;
        if(!preview.pointing||!onBrowserPad(preview.tx,preview.ty)||!browserAtPoint())return false;
        int dx=preview.prevX-t.px,dy=preview.prevY-t.py;
        if(!dx&&!dy)return false;
        preview.prevX=t.px;preview.prevY=t.py;
        int w=maxInt(1,preview.fw*PAD_W/400),h=maxInt(1,preview.fh*PAD_H/240);
        browserWheel(dx*preview.vw/w,dy*preview.vh/h);return true;
    }
    if(!k)return false;
    browserPress(k);return true;
}
