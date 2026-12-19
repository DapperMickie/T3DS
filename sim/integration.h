/* Walk real UI routes. Navigation is by the same selected option as a user
   pressing A, so missing rows and stale selection fail the test. */
static void expectPage(int kind){
    if(!onPage()||currentPage()->kind!=kind||waiting()||currentPage()->error[0]){
        fprintf(stderr,"Expected page %d. Found %s, depth %d, status %s\n",kind,onPage()?currentPage()->name:"(tabs)",depth,status);
        abort();
    }
    validate();
}
static int indexOf(int code,int occurrence){
    for(int i=0;i<optionCount;i++)if(options[i].code==code&&occurrence--==0)return i;
    return -1;
}
static void chooseNth(int code,int occurrence){
    int i=indexOf(code,occurrence);
    if(i<0){
        fprintf(stderr,"No action %d at %d on %s\n",code,occurrence,onPage()?currentPage()->name:"(tabs)");
        abort();
    }
    sel=i;currentPage()->scroll=0;ensureVisible();pageText();press(KEY_A);validate();
}
static void choose(int code){chooseNth(code,0);}
static void accept(void){
    expectPage(CONFIRM);assert(!sel&&optionCount==2);
    press(KEY_DDOWN);assert(sel==1);press(KEY_A);validate();
}
static void backTo(int kind){
    for(int i=0;i<12&&onPage()&&currentPage()->kind!=kind;i++)press(KEY_B);
    expectPage(kind);
}
static void locateSample(void){
    if(view==OVERLAY)leaveOverlay();
    chooseTab(PROJECT_TAB);assert(!strcmp(projs[0].id,"p0"));
    if(!projs[0].open)toggleProject(0);
    int j=0;while(j<projs[0].n&&strcmp(projs[0].t[j].id,"t0"))j++;
    assert(j<projs[0].n);openThread(0,j);tick();
    assert(view==CHAT&&!strcmp(thread,"t0")&&received);
}
static void testFileEditing(void){
    locateSample();press(KEY_DRIGHT);choose(W_AREA);choose(W_FILES);expectPage(FILES);
    choose(W_ENTRY);choose(W_ENTRY);expectPage(FILE_TEXT);
    int before=simFileWrites;
    press(KEY_X);expectPage(FILE_EDITOR);chooseNth(E_LINE,1);COPY(typed,"    return 17;");choose(E_REPLACE);
    assert(!strcmp(str(currentPage()->data,"contents"),"int main(void){\r\n    return 17;\r\n}\r\n"));
    press(KEY_X);expectPage(CONFIRM);press(KEY_A);expectPage(FILE_EDITOR);assert(before==simFileWrites);
    press(KEY_X);putString(simFiles,"src/app.c","Updated elsewhere");accept();
    assert(!simFileWrites&&currentPage()->kind==CONFIRM&&currentPage()->mode==1&&currentPage()->error[0]);
    assert(!strcmp(str(simFiles,"src/app.c"),"Updated elsewhere"));
    press(KEY_B);backTo(FILE_TEXT);press(KEY_Y);press(KEY_X);choose(E_LINE);
    COPY(typed,"After the change");choose(E_AFTER);choose(E_UNDO);
    assert(!strcmp(str(currentPage()->data,"contents"),"Updated elsewhere"));
    choose(E_LINE);COPY(typed,"New line");choose(E_BEFORE);
    press(KEY_X);accept();expectPage(FILE_TEXT);assert(simFileWrites==before+1);
    assert(!strcmp(str(simFiles,"src/app.c"),"New line\nUpdated elsewhere"));
    press(KEY_Y);assert(simFileWrites==before+1);
    press(KEY_B);COPY(typed,"notes.txt");choose(E_NEW);expectPage(FILE_TEXT);
    assert(json_is_false(GET(currentPage()->data,"exists")));
    press(KEY_X);choose(E_LINE);COPY(typed,"New file");choose(E_REPLACE);press(KEY_X);accept();
    assert(simFileWrites==before+2&&!strcmp(str(simFiles,"src/notes.txt"),"New file"));
    json_t *f=json_pack("{s:s,s:b}","contents","large","truncated",1);
    assert(!editableFile(f));json_object_del(f,"truncated");json_object_set_new(f,"readOnly",json_true());
    assert(!editableFile(f));json_decref(f);
    leaveOverlay();
}
static void testComposer(void){
    locateSample();int before=simSent,started=simCreated;
    touchTap(229,219);expectPage(SEND_DRAFT);
    COPY(typed,"Can you check this?");choose(D_TEXT);choose(D_MODE);choose(D_MODE);
    assert(NUM(currentPage()->args,"delivery")==2);choose(D_FRESH);assert(!NUM(currentPage()->args,"delivery"));
    choose(D_ATTACH);choose(ATT_SD);choose(ATT_ADD);expectPage(ATTACHMENTS);
    COPY(typed,"README.md");choose(ATT_HOST);choose(ATT_ADD);choose(ATT_DONE);
    assert(indexOf(D_MODE,0)<0&&json_array_size(GET(currentPage()->args,"attachments"))==2);
    press(KEY_R);press(KEY_L);touchTap(218,215);press(KEY_X);expectPage(CONFIRM);
    assert(!strcmp(currentPage()->command,"t3_thread_send_attachments")&&json_object_size(currentPage()->args)==3);
    press(KEY_Y);press(KEY_A);assert(simSent==before);
    press(KEY_X);accept();assert(simSent==before+1&&!json_array_size(drafts));
    press(KEY_B);assert(view==PROJECTS);selectRow(R_PROJECT,0,0);press(KEY_DRIGHT);
    choose(W_NEW_OPTIONS);COPY(typed,"Try a new layout");choose(D_TEXT);choose(D_MODEL);
    choose(TP_PROVIDER);choose(TP_CHOOSE);choose(TP_SETTING);chooseNth(TP_VALUE,3);press(KEY_X);
    expectPage(NEW_DRAFT);choose(D_WORKSPACE);COPY(typed,"origin/main");choose(D_BASE);choose(D_INTERACTION);
    press(KEY_X);expectPage(CONFIRM);
    json_t *payload=currentPage()->args,*m=GET(payload,"modelSelection");
    assert(!strcmp(str(m,"instanceId"),"codex-local")&&!strcmp(str(m,"model"),"atlas"));
    assert(!strcmp(str(json_array_get(GET(m,"options"),0),"value"),"high"));
    assert(!strcmp(str(payload,"interactionMode"),"plan")&&IS(GET(payload,"workspaceStrategy"),"startFromOrigin"));
    accept();assert(simCreated==started+1&&view==CHAT&&received);assert(!json_array_size(drafts));
}
static void testThreadActions(void){
    locateSample();press(KEY_DRIGHT);expectPage(CONTEXT);
    choose(W_SETTINGS);choose(TP_MODEL);choose(TP_PROVIDER);choose(TP_CHOOSE);choose(TP_SETTING);
    chooseNth(TP_VALUE,2);press(KEY_X);accept();expectPage(OPTIONS);
    assert(!strcmp(str(GET(currentPage()->data,"modelSelection"),"model"),"atlas"));press(KEY_B);
    choose(W_QUEUE);choose(TP_MESSAGE);COPY(typed,"Updated queued message");choose(TP_EDIT);accept();
    expectPage(QUEUE_PAGE);assert(!strcmp(str(json_array_get(GET(currentPage()->data,"items"),0),"text"),"Updated queued message"));
    press(KEY_B);choose(W_APPROVALS);expectPage(APPROVALS);
    choose(TP_REQUEST);choose(TP_DECISION);expectPage(CONFIRM);press(KEY_B);choose(TP_DECISION);accept();
    expectPage(APPROVALS);assert(indexOf(TP_REQUEST,1)<0);
    choose(TP_REQUEST);choose(TP_ANSWER);press(KEY_X);expectPage(THREAD_QUESTIONS);
    choose(TP_ANSWER);chooseNth(TP_ANSWER,1);press(KEY_X);accept();expectPage(APPROVALS);
    assert(indexOf(TP_REQUEST,0)<0);leaveOverlay();
}
