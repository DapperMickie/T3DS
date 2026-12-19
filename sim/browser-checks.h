static void testBrowser(void){
    locateSample();press(KEY_DRIGHT);choose(W_BROWSE);expectPage(PREVIEWS);
    assert(!browserURL("file:///private")&&!browserURL("https://a@b/")&&!browserURL("https://"));
    COPY(typed,"https://example.invalid/path");choose(M_URL);expectPage(CONFIRM);
    json_t *args=currentPage()->args;
    assert(!strcmp(str(args,"runtime"),"server")&&!strcmp(str(args,"threadId"),thread));
    assert(NUM(GET(args,"viewport"),"width")==400&&NUM(GET(args,"viewport"),"height")==240);
    accept();expectPage(REMOTE_VIEW);assert(preview.active&&browserOwns()&&browserAtPoint());
    /* Pick the second checklist row. Both axes map from the lower LCD to
       the upper image, then to the live CSS size supplied by the host. */
    touchTap(30,130);assert(sampleWeb.click==1&&sampleWeb.selected[1]);
    touchTap(133,115);assert(abs(preview.x-200)<2&&abs(preview.y-120)<2);
    int clicks=sampleWeb.click;
    stylus(130,152,true);stylus(130,92,true);stylus(130,92,false);tick();
    assert(sampleWeb.click==clicks&&sampleWeb.scroll>0&&sampleWeb.wheels==1);
    press(KEY_L);assert(sampleWeb.history==-1);press(KEY_R);assert(!sampleWeb.history);
    press(KEY_ZR);assert(sampleWeb.keys==1);press(KEY_ZL);assert(sampleWeb.keys==2);
    COPY(typed,"Enter a test note");press(KEY_X);assert(sampleWeb.inputs==1&&!*entry);
    press(KEY_SELECT);assert(preview.vw==800&&preview.vh==480);
    touchTap(133,115);assert(abs(preview.x-400)<4&&abs(preview.y-240)<4);
    int old=preview.x;press(KEY_CPAD_RIGHT);assert(preview.x>old);
    press(KEY_A);assert(sampleWeb.click==clicks+2);
    preview.fw=120;preview.fh=240;
    assert(!browserPosition(PAD_X+1,PAD_Y+73)&&browserPosition(133,115));
    preview.fw=400;press(KEY_SELECT);assert(preview.vw==400);
    stylus(21,101,true);simBrowserControl("agent",true);stylus(0,0,false);tick();
    assert(!browserOwns()&&sampleWeb.click==clicks+2);
    int n=sampleWeb.n;
    touchTap(33,130);press(KEY_X);press(KEY_DUP);press(KEY_ZR);
    assert(sampleWeb.n==n);touchTap(242,20);assert(browserOwns());
    json_t *menu=json_pack("{s:s,s:s,s:[{s:s,s:b},{s:s}],s:i}","type","selectMenu","id","one","options",
                          "label","No","disabled",1,"label","Yes","selectedIndex",0);
    browserPacket(menu);json_decref(menu);press(KEY_A);assert(preview.menu);
    press(KEY_DDOWN);press(KEY_A);assert(!preview.menu&&!strcmp(sampleWeb.type,"selectMenu"));
    json_t *question=json_pack("{s:s,s:s,s:b,s:I,s:{s:s,s:s,s:s,s:s}}",
        "type","control","controller","you","canOperate",1,"generation",preview.generation,
        "dialog","type","prompt","dialogId","question","message","What should this list be called?","defaultValue","New list");
    n=sampleWeb.n;stylus(246,211,true);browserPacket(question);stylus(0,0,false);tick();
    assert(browserCanAnswer()&&!preview.dialogAccept&&sampleWeb.n==n&&!strcmp(preview.prompt,"New list"));
    COPY(typed,"Checklist");press(KEY_X);browserPacket(question);press(KEY_DRIGHT);press(KEY_A);
    assert(preview.dialogSent&&sampleWeb.n==n+1&&!strcmp(sampleWeb.type,"dialog")&&!strcmp(sampleWeb.text,"Checklist"));
    press(KEY_A);press(KEY_Y);touchTap(212,217);assert(sampleWeb.n==n+1);
    json_object_set_new(question,"dialog",json_pack("{s:s,s:s}","type","auth","message","Sign in"));
    browserPacket(question);json_decref(question);
    assert(!browserCanAnswer()&&!*preview.prompt);press(KEY_A);assert(sampleWeb.n==n+1);
    simBrowserControl("you",true);assert(!preview.dialog&&browserAtPoint());
    simBrowserControl("unclaimed",false);n=sampleWeb.n;press(KEY_A);assert(sampleWeb.n==n);
    simBrowserControl("another-viewer",true);
    press(KEY_A);touchTap(242,20);assert(!browserOwns()&&sampleWeb.n==n);
    assert(!browserSend(json_pack("{s:s}","type","takeControl")));
    simBrowserControl("you",true);touchTap(240,15);assert(!browserOwns());
    press(KEY_B);assert(!preview.active);expectPage(REMOTE_BROWSER);
    choose(M_VIEW);assert(!browserOwns()&&!preview.interactive);
    touchTap(32,100);assert(!sampleWeb.click);
    press(KEY_A);assert(browserOwns());
    simOffline=true;step(0);assert(!ws&&browserOwns());simOffline=false;
    press(KEY_B);press(KEY_B);now+=2000;tick();assert(ws&&feed.haveSnapshot);
    expectPage(PREVIEWS);
    json_t *desk=simMachineTab(thread,"desk","https://example.invalid/path");
    json_object_del(desk,"runtime");showPage(REMOTE_BROWSER,desk);
    assert(indexOf(M_VIEW,0)<0&&indexOf(M_CONTROL,0)<0);choose(M_COPY);expectPage(CONFIRM);
    assert(!strcmp(str(currentPage()->args,"runtime"),"server"));
    press(KEY_B);leaveOverlay();assert(!preview.active);
}
