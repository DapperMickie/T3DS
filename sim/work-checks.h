static void testWorkTools(void){
    locateSample();press(KEY_DRIGHT);choose(W_HUB);expectPage(WORK_HUB);
    choose(WK_GOAL);expectPage(WORK_GOAL);choose(WK_PAUSE);
    expectPage(CONFIRM);assert(!strcmp(str(currentPage()->args,"message"),"/goal pause"));
    press(KEY_A);expectPage(WORK_GOAL);choose(WK_PAUSE);accept();expectPage(WORK_HUB);
    choose(WK_GOAL);assert(!strcmp(str(currentPage()->args,"status"),"paused"));choose(WK_RESUME);accept();
    choose(WK_HANDOFF);expectPage(WORK_HANDOFF);chooseNth(WK_DEST,1);expectPage(WORK_HANDOFF);
    choose(WK_DEST);expectPage(WORK_DESTINATION);chooseNth(WK_GO,1);expectPage(CONFIRM);
    assert(!strcmp(str(currentPage()->args,"projectId"),"dest-2"));accept();expectPage(WORK_HUB);
    choose(WK_HANDOFF);choose(WK_CANCEL);assert(!strcmp(str(currentPage()->args,"handoffId"),"move-1"));accept();
    choose(WK_AGENT);expectPage(WORK_AGENT);choose(WK_SEND);expectPage(SEND_DRAFT);
    assert(!strcmp(str(currentPage()->args,"threadId"),"t1"));press(KEY_B);choose(WK_FORWARD);accept();
    choose(WK_AGENT);assert(!strcmp(str(currentPage()->args,"completionWake"),"always"));
    choose(WK_STOP);expectPage(CONFIRM);assert(!strcmp(str(currentPage()->args,"subagentId"),"task-search"));press(KEY_B);
    choose(WK_OPEN);assert(!strcmp(thread,"t1"));replyOptions();choose(D_ACTIVITY);
    choose(WK_GUEST);choose(WK_MSG);choose(WK_ACCEPT);assert(!strcmp(str(currentPage()->args,"guestMessageId"),"message-1"));
    accept();expectPage(WORK_HUB);backTo(SEND_DRAFT);leaveOverlay();locateSample();
    press(KEY_DRIGHT);choose(W_HUB);choose(WK_GUEST);choose(WK_SHARE);accept();
    expectPage(WORK_SHARE_LINK);assert(*str(currentPage()->args,"url"));press(KEY_B);expectPage(WORK_HUB);
    COPY(typed,"Search details");choose(WK_SIDE);expectPage(CONFIRM);assert(IS(currentPage()->args,"sideChat"));
    accept();assert(!strcmp(title,"Search details"));replyOptions();choose(D_ACTIVITY);
    choose(WK_RETURN);expectPage(CONFIRM);assert(!strcmp(str(currentPage()->args,"targetThreadId"),"t0"));press(KEY_B);
    choose(WK_PARENT);assert(!strcmp(thread,"t0"));locateSample();press(KEY_DRIGHT);choose(W_ORGANIZE);choose(W_CUSTOM_TIME);
    expectPage(WORK_SNOOZE);press(KEY_DRIGHT);assert(NUM(pageState(currentPage()),"minutes")==1530);
    COPY(typed,"2032-02-31 13:15");choose(WK_EXACT);assert(!GET(currentPage()->local,"until"));
    char date[32];dateLabel(date,sizeof date,time(NULL)+86400,"%Y-%m-%d %H:%M");
    COPY(typed,date);choose(WK_EXACT);press(KEY_X);expectPage(CONFIRM);
    assert(stamp(str(currentPage()->args,"snoozedUntil"))>time(NULL));backTo(ORGANIZE);
    char place[ORDER_CAP],old[16],recent[16];orderAt(old,100);orderAt(recent,101);
    assert(!placeBetween(place,"cn","bc")&&placeBetween(place,recent,old));
    assert(strcmp(place,recent)>0&&strcmp(place,old)<0);
    json_t *snapshot=json_pack("{s:O,s:[{s:s,s:s,s:s,s:s},{s:s,s:s,s:s,s:s,s:{s:s,s:s}},{s:s,s:s,s:{s:s,s:b}}],s:i}",
        "projects",sampleProjects,"threads","id","t0","projectId","p0","createdAt","2026-02-01","title","First",
        "id","t1","projectId","p0","createdAt","2026-02-02","title","Second","group","id","ios","name","Mobile",
        "id","chat","projectId","p0","lineage","parentThreadId","t0","sideChat",1,"snapshotSequence",80);
    assert(mobileSnapshot(snapshot));json_decref(snapshot);
    assert(GET(mobileChildren,"chat")&&json_is_false(GET(mobileById,"chat")));
    choose(W_ARRANGE);expectPage(WORK_ARRANGE);choose(WK_UP);expectPage(CONFIRM);
    assert(validPlace(str(currentPage()->args,"orderKey")));press(KEY_B);
    choose(WK_GROUP);choose(WK_ASSIGN);assert(!strcmp(str(GET(currentPage()->args,"group"),"id"),"ios"));
    backTo(WORK_ARRANGE);COPY(typed,"release");choose(WK_TAG);
    assert(IS(currentPage()->args,"tagged")&&!strcmp(str(currentPage()->args,"tag"),"release"));
    leaveOverlay();forgetMobileShell();tick();
}
