/* Browser controls travel on the same socket as the JPEGs. A viewer must
   explicitly request an interactive connection, then wait for the host to
   grant it. It never forwards input from another tab or an earlier grant. */
static bool browserOwns(void){
    return preview.active&&!preview.device&&!preview.error&&preview.interactive&&
           preview.controlKnown&&preview.canOperate&&preview.owner==VIEW_ME;
}
static void browserHint(const char *msg){
    COPY(preview.hint,msg);preview.hintUntil=osGetTime()+2400;preview.dirty=true;
}
static void closeBrowserMenu(void){
    json_decref(preview.menu);preview.menu=NULL;preview.menuIndex=0;
}
static bool browserCanAnswer(void){
    if(!browserOwns()||!preview.dialog)return false;
    const char *type=str(preview.dialog,"type");
    /* Never collect HTTP authentication credentials in a page prompt. */
    return !strcmp(type,"alert")||!strcmp(type,"confirm")||!strcmp(type,"beforeunload")||
        (!strcmp(type,"prompt")&&strlen(str(preview.dialog,"defaultValue"))<sizeof preview.prompt);
}
static void browserPacket(json_t *p){
    const char *type=str(p,"type");
    if(!strcmp(type,"control")){
        const char *controller=str(p,"controller");
        json_int_t generation=json_integer_value(GET(p,"generation"));
        if(!json_is_integer(GET(p,"generation"))||generation<preview.generation)return;
        int owner=!strcmp(controller,"you")?VIEW_ME:!strcmp(controller,"agent")?VIEW_AGENT:
                  !strcmp(controller,"another-viewer")?VIEW_OTHER:VIEW_FREE;
        bool can=preview.interactive&&json_is_true(GET(p,"canOperate"));
        bool grantChanged=generation!=preview.generation||owner!=preview.owner||can!=preview.canOperate;
        if(grantChanged){
            preview.down=preview.drag=preview.pointing=false;closeBrowserMenu();
        }
        preview.generation=generation;
        preview.controlKnown=true;preview.owner=owner;preview.canOperate=can;
        json_t *dialog=json_is_object(GET(p,"dialog"))?GET(p,"dialog"):NULL;
        if(grantChanged||(dialog!=preview.dialog&&!json_equal(dialog,preview.dialog))){
            preview.down=preview.dialogSent=preview.dialogAccept=false;preview.dialogLine=0;
            json_decref(preview.dialog);preview.dialog=json_incref(dialog);
            memset(preview.prompt,0,sizeof preview.prompt);
            if(dialog){
                closeBrowserMenu();
                if(browserCanAnswer())COPY(preview.prompt,str(dialog,"defaultValue"));
            }
        }
    }else if(!strcmp(type,"viewport")){
        json_int_t w=json_integer_value(GET(p,"width")),h=json_integer_value(GET(p,"height"));
        if(w<=0||h<=0||w>16384||h>16384)return;
        if(preview.vw!=w||preview.vh!=h){
            preview.vw=w;preview.vh=h;preview.x=w/2;preview.y=h/2;
            preview.pointing=preview.down=false;closeBrowserMenu();
        }
    }else if(!strcmp(type,"selectMenu")&&browserOwns()&&!preview.dialog){
        json_t *options=GET(p,"options");
        if(!*str(p,"id")||!json_is_array(options)||!json_array_size(options))return;
        closeBrowserMenu();preview.menu=json_incref(p);preview.down=false;
        json_int_t index=json_integer_value(GET(p,"selectedIndex"));
        if(index>0&&(size_t)index<json_array_size(options))preview.menuIndex=index;
    }else if(!strcmp(type,"selectMenuClosed")&&preview.menu&&
              !strcmp(str(p,"id"),str(preview.menu,"id"))){
        closeBrowserMenu();preview.down=false;
    }else if(!strcmp(type,"pointer")&&!browserOwns()){
        double x=json_number_value(GET(p,"x")),y=json_number_value(GET(p,"y"));
        if(x<0||y<0||x>=preview.vw||y>=preview.vh)return;
        preview.x=x;preview.y=y;preview.pointing=true;
    }else if(!strcmp(type,"hostSetup"))previewFail("Set up the browser on your host first");
    else if(!strcmp(type,"unavailable"))previewFail("Browser unavailable on this host");
    else if(!strcmp(type,"fileChooser"))browserHint("Choose files on the host");
    else if(!strcmp(type,"popup"))browserHint("New tab in Browser previews");
    else if(!strcmp(type,"download"))browserHint("Download started on host");
    else return;
    preview.dirty=true;
}
#ifdef T3DS_SIM
static void simulateBrowserInput(json_t *packet);
#endif
static bool browserSend(json_t *packet){
    if(!packet)return false;
    bool take=!strcmp(str(packet,"type"),"takeControl");
    bool release=!strcmp(str(packet,"type"),"releaseControl");
    bool answer=!strcmp(str(packet,"type"),"dialog");
    bool allowed=take?(preview.active&&!preview.error&&preview.interactive&&preview.canOperate&&
                       preview.controlKnown&&preview.owner!=VIEW_OTHER&&preview.owner!=VIEW_ME):browserOwns();
    if(preview.host!=current||!allowed||(answer&&(!browserCanAnswer()||preview.dialogSent))||
       (!answer&&!take&&!release&&preview.dialog)){
        json_decref(packet);return false;
    }
    bool ok=false;
#ifdef T3DS_SIM
    simulateBrowserInput(packet);ok=true;
#else
    if(preview.stream&&wslay_event_get_queued_msg_count(preview.stream)<24){
        char *data=json_dumps(packet,JSON_COMPACT);
        if(data){
            struct wslay_event_msg msg={WSLAY_TEXT_FRAME,(const uint8_t*)data,strlen(data)};
            ok=!wslay_event_queue_msg(preview.stream,&msg);
            free(data);
        }
    }
#endif
    json_decref(packet);
    if(!ok)browserHint("Host busy. Try again");
    if(release&&ok){
        preview.owner=VIEW_FREE;preview.pointing=preview.down=false;closeBrowserMenu();
    }
    return ok;
}
static bool browserAtPoint(void){
    return browserOwns()&&preview.ready&&preview.vw&&preview.vh&&!preview.dialog&&!preview.menu;
}
static void browserMouse(const char *action){
    if(!browserAtPoint())return;
    bool move=!strcmp(action,"move");
    preview.pointing=true;
    if(!browserSend(json_pack("{s:s,s:s,s:i,s:i,s:s,s:i,s:i,s:i}","type","mouse",
        "action",action,"x",preview.x,"y",preview.y,"button",move?"none":"left",
        "buttons",!strcmp(action,"down"),"clickCount",move?0:1,"modifiers",0))&&!move)
        previewFail("Click interrupted. Reconnect");
}
static void browserClick(void){
    if(!browserAtPoint())return;
    browserMouse("down");browserMouse("up");
}
static void browserWheel(int dx,int dy){
    if(!browserAtPoint()||(!dx&&!dy))return;
    browserSend(json_pack("{s:s,s:i,s:i,s:i,s:i,s:i}","type","wheel","x",preview.x,"y",preview.y,
                         "deltaX",dx,"deltaY",dy,"modifiers",0));
}
static void browserKey(const char *key,int number){
    if(!browserAtPoint())return;
    for(int i=0;i<2;i++){
        if(!browserSend(json_pack("{s:s,s:s,s:s,s:s,s:i,s:i}","type","key","action",i?"up":"down",
                 "key",key,"code",key,"keyCode",number,"modifiers",0))){
            previewFail("Key interrupted. Reconnect");break;
        }
    }
}
static json_t *browserSize(int w,int h){
    return json_pack("{s:s,s:i,s:i}","_tag","freeform","width",w,"height",h);
}
