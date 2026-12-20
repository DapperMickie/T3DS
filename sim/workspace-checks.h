static void testTracker(void){
    locateSample();
    press(KEY_L);press(KEY_L);assert(tab==PR_TAB&&nrows);
    press(KEY_A);expectPage(ITEM);choose(Q_ACTIVITY);expectPage(DISCUSSION);
    choose(Q_DISCUSS);backTo(ITEM);choose(Q_CHECKS);expectPage(CHECKS);press(KEY_B);
    choose(Q_PATCH);expectPage(PATCH);choose(Q_DIFF_FILE);assert(currentPage()->mode);
    backTo(ITEM);choose(Q_REVIEW);expectPage(REVIEW);
    COPY(typed,"Reviewed the fix");chooseNth(Q_SUBMIT,1);expectPage(CONFIRM);
    assert(*str(currentPage()->args,"expectedHeadSha")&&!strcmp(str(currentPage()->args,"verdict"),"approve"));
    press(KEY_Y);assert(!sel&&currentPage()->kind==CONFIRM);
    press(KEY_A);expectPage(REVIEW);backTo(ITEM);
    COPY(typed,"A test comment");press(KEY_X);expectPage(CONFIRM);
    assert(!strcmp(currentPage()->command,"pullRequests.comment"));accept();expectPage(ITEM);
    press(KEY_B);assert(trackerOpen());
    touchTap(295,59);expectPage(PR_PROJECT);choose(PC_PROJECT);expectPage(PR_CREATE);
    choose(PC_TREES);expectPage(PR_BASE);chooseNth(PC_TREE,1);expectPage(PR_ACTIONS);
    choose(PC_LOG);expectPage(PR_ACTIONS);press(KEY_B);
    choose(PC_REVIEW);expectPage(CONFIRM);assert(!strcmp(str(currentPage()->args,"expectedBranch"),"fix/cache"));
    press(KEY_B);expectPage(PR_ACTIONS);
    putString(currentPage()->data,"refName","moved");renderPage();assert(indexOf(PC_REVIEW,0)==-1);
    press(KEY_Y);choose(PC_REVIEW);accept();expectPage(RESULT);
    assert(!strcmp(currentPage()->name,"Pull request created"));press(KEY_B);
    press(KEY_R);assert(tab==ISSUE_TAB&&nrows);press(KEY_A);expectPage(ITEM);
    choose(Q_ACTIVITY);choose(Q_DISCUSS);backTo(ITEM);choose(Q_EDIT);expectPage(EDIT_ITEM);
    COPY(typed,"Revised title");choose(Q_TITLE);expectPage(CONFIRM);
    assert(!strcmp(currentPage()->command,"issues.update"));backTo(ITEM);
    press(KEY_B);touchTap(295,59);expectPage(SCOPE);choose(Q_SCOPE);expectPage(NEW_ISSUE);
    COPY(typed,"Keep the selection");choose(Q_TITLE);COPY(typed,"Use the saved position");choose(Q_BODY);
    press(KEY_X);expectPage(CONFIRM);assert(!strcmp(currentPage()->command,"issues.create"));accept();
    expectPage(ITEM);press(KEY_B);press(KEY_B);assert(view==CHAT&&ws&&!strcmp(thread,"t0"));
}
static void testGit(void){
    locateSample();press(KEY_DRIGHT);choose(W_AREA);choose(W_DIFF);expectPage(CHANGES);
    choose(SC_FILE);expectPage(LOCAL_DIFF);press(KEY_B);choose(SC_COMMIT);expectPage(LOCAL_COMMIT);
    choose(SC_TOGGLE);COPY(typed,"Check views");choose(SC_MESSAGE);choose(SC_SEND);expectPage(CONFIRM);
    assert(!strcmp(currentPage()->command,"git.runStackedAction"));
    press(KEY_B);expectPage(LOCAL_COMMIT);choose(SC_SEND);accept();
    if(currentPage()->kind==CONFIRM)press(KEY_B);
    backTo(WORK_AREA);choose(W_BRANCH);choose(SC_REFS);chooseNth(SC_REF,1);expectPage(LOCAL_TREE);
    COPY(typed,"docs/handheld");choose(SC_WORKTREE);expectPage(CONFIRM);
    assert(!strcmp(str(currentPage()->args,"refName"),"main"));accept();expectPage(CONFIRM);
    assert(!strcmp(str(currentPage()->args,"type"),"thread.metadata.update"));
    assert(*str(currentPage()->args,"worktreePath"));accept();expectPage(BRANCHES);
    leaveOverlay();
    /* Never end a Git write after the first progress chunk. */
    for(int i=0;i<3;i++){
        request("git.runStackedAction",json_object(),true);
        COPY(foreground.id,"77");
        json_t *event=json_loads("{\"_tag\":\"Chunk\",\"requestId\":\"77\",\"values\":[{\"kind\":\"action_started\"}]}",0,NULL);
        receiveRemote(event);assert(!foreground.done&&saving());
        if(i==2){
            putString(event,"_tag","Exit");
            json_object_set_new(event,"exit",json_pack("{s:s}","_tag","Success"));
        }else putString(json_array_get(GET(event,"values"),0),"kind",i?"action_failed":"action_finished");
        receiveRemote(event);json_decref(event);
        assert(foreground.done&&!!*foreground.error==(i!=0));stopRemote();
    }
}
static void testMachine(void){
    locateSample();press(KEY_DRIGHT);expectPage(CONTEXT);
    int browser=indexOf(W_BROWSE,0),emulator=indexOf(W_DEVICES,0);
    assert(browser>=0&&emulator==browser+1&&indexOf(W_BROWSE,1)<0&&indexOf(W_DEVICES,1)<0);
    assert(!strcmp(options[emulator].label,"Emulator previews"));
    choose(W_AREA);expectPage(WORK_AREA);
    assert(indexOf(W_BROWSE,0)<0&&indexOf(W_DEVICES,0)<0);
    assert(optionCount==4&&indexOf(W_FILES,0)==0&&indexOf(W_DIFF,0)==1&&indexOf(W_BRANCH,0)==2);
    choose(W_TERMINAL);expectPage(TERMINAL);
    choose(M_SESSION);expectPage(REMOTE_TERM);assert(*terminalSubscription);
    json_t *e=json_pack("{s:s,s:s,s:[{s:s,s:s,s:s,s:s}]}","_tag","Chunk","requestId",terminalSubscription,"values",
                        "threadId","t1","terminalId","build","type","output","data","Status update");
    json_t *terminal=GET(currentPage()->data,"snapshot");
    receiveRemote(e);assert(!strstr(str(terminal,"history"),"Status update"));
    putString(json_array_get(GET(e,"values"),0),"threadId","t0");receiveRemote(e);json_decref(e);
    assert(strstr(str(terminal,"history"),"Status update"));
    COPY(typed,"Sample only");choose(M_WRITE);expectPage(CONFIRM);press(KEY_B);expectPage(REMOTE_TERM);
    press(KEY_B);assert(!*terminalSubscription);backTo(CONTEXT);choose(W_BROWSE);
    choose(M_TAB);choose(M_VIEW);expectPage(REMOTE_VIEW);assert(preview.active);press(KEY_B);
    assert(!preview.active);backTo(CONTEXT);assert(sel==browser);
    press(KEY_DDOWN);assert(sel==emulator);press(KEY_A);expectPage(DEVICES);
    assert(!strcmp(currentPage()->name,"Emulator previews")&&!strcmp(machineThread(),"t0"));
    choose(M_DEVICE);choose(M_VIEW);
    expectPage(REMOTE_VIEW);assert(preview.active);press(KEY_L);assert(!preview.active&&view==CHAT);
}
static void testAutomation(void){
    locateSample();press(KEY_DRIGHT);choose(W_TASKS);expectPage(SCHEDULES);choose(AU_TASK);
    expectPage(TASK_INFO);choose(AU_EDIT);expectPage(SCHEDULE_EDIT);
    COPY(typed,"Review the dashboard");choose(AU_PROMPT);choose(AU_SAVE);expectPage(CONFIRM);
    press(KEY_B);backTo(TASK_INFO);choose(AU_ENABLE);expectPage(CONFIRM);accept();
    backTo(CONTEXT);choose(W_WORKFLOWS);expectPage(WORKFLOWS);
    choose(AU_RUN);expectPage(WORKFLOW_INFO);choose(AU_ASK);expectPage(FLOW_QUESTION);
    choose(AU_CHOICE);expectPage(CONFIRM);accept();backTo(CONTEXT);press(KEY_B);
}
static void testProjects(void){
    locateSample();press(KEY_DRIGHT);choose(W_ORGANIZE);COPY(typed,"Test title");choose(W_RENAME);
    expectPage(PROJECT_ACTIONS);choose(PJ_REVIEW);expectPage(CONFIRM);press(KEY_B);
    backTo(ORGANIZE);COPY(typed,"A second thread");choose(W_FORK);choose(PJ_REVIEW);expectPage(CONFIRM);
    assert(!strcmp(currentPage()->command,"t3_thread_transfer"));backTo(CONTEXT);press(KEY_B);
    selectRow(R_PROJECT,0,0);press(KEY_DRIGHT);choose(W_PROJECT_SETTINGS);expectPage(PROJECT_OPTIONS);
    choose(PJ_PULL);expectPage(CONFIRM);press(KEY_B);backTo(CONTEXT);choose(W_ADD);
    expectPage(PROJECT_ADD);choose(PJ_CLONE);COPY(typed,"https://example.invalid/repo.git");choose(PJ_URL);
    COPY(typed,"/sample/add");choose(PJ_PATH);choose(PJ_REVIEW);expectPage(CONFIRM);
    accept();expectPage(NEW_PROJECT_PATH);assert(IS(currentPage()->args,"cloned"));
    choose(PJ_REVIEW);expectPage(CONFIRM);assert(!strcmp(currentPage()->command,"t3_project_create"));
    leaveOverlay();assert(view==CHAT&&ws);
}
static void testLiveQuestions(void){
    locateSample();
    json_t *req=json_pack("{s:s,s:s,s:s}","kind","user_input","status","pending","id","ask");
    updateRequirement(req);updateRequirement(req);assert(pendingCount()==1);
    putString(req,"status","resolved");updateRequirement(req);assert(!pendingCount());
    json_decref(req);
    chooseTab(STATUS_TAB);tick();assert(selectRow(R_INBOX,0,0)||nrows);
    for(int i=0;i<nrows;i++)if(rowv[i].kind==R_INBOX&&!strcmp(inbox[rowv[i].t].th.id,"t2")){sel=i;break;}
    press(KEY_A);assert(pendingCount()&&!strcmp(thread,"t2"));touchTap(224,220);
    expectPage(APPROVALS);press(KEY_B);assert(view==CHAT);
}
