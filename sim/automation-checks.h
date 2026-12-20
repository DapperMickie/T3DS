/* These tests run against the in-memory service. Nothing here registers
   a task or executes JavaScript on a real machine. */
static void testTaskEditor(void){
    locateSample();press(KEY_DRIGHT);choose(W_TASKS);press(KEY_X);expectPage(SCHEDULE_EDIT);
    assert(!IS(currentPage()->args,"enabled"));press(KEY_X);expectPage(SCHEDULE_EDIT);
    COPY(typed,"Summarize changes");choose(AU_TITLE);COPY(typed,"Read today's commits.");choose(AU_PROMPT);
    choose(AU_PROMPT_LINES);choose(E_LINE);COPY(typed,"Group by project.");choose(E_AFTER);press(KEY_X);
    expectPage(SCHEDULE_EDIT);assert(strstr(str(currentPage()->args,"prompt"),"\nGroup by project."));
    choose(AU_TRIGGER);chooseNth(AU_SET_TRIGGER,2);expectPage(SCHEDULE_EDIT);
    COPY(typed,"2032-02-31 13:15");choose(AU_TIME);assert(strstr(status,"valid future"));
    COPY(typed,"2032-02-28 13:15");choose(AU_TIME);
    assert(!strcmp(str(GET(currentPage()->args,"schedule"),"runAt"),"2032-02-28T13:15:00Z"));
    choose(AU_TRIGGER);choose(AU_SET_TRIGGER);COPY(typed,"45");choose(AU_TIME);
    choose(AU_TARGET);choose(AU_DEST);choose(AU_PROJECT);choose(AU_THREAD);choose(AU_BIND);
    expectPage(TASK_TARGET);assert(taskMode(currentPage()->args)==1&&*str(currentPage()->args,"threadId"));
    choose(AU_UNBIND);choose(AU_SPACE);COPY(typed,"main");choose(AU_BASE);choose(AU_REMOTE);choose(AU_KEEP);
    choose(AU_MODEL);choose(TP_PROVIDER);choose(TP_CHOOSE);choose(TP_SAVE);expectPage(SCHEDULE_EDIT);
    press(KEY_X);expectPage(CONFIRM);json_t *a=currentPage()->args;
    assert(!GET(a,"id")&&!GET(a,"requireExisting")&&!GET(a,"runtimeModes")&&!GET(a,"unbindThread"));
    assert(!IS(a,"enabled")&&NUM(GET(a,"schedule"),"everyMs")==2700000);
    assert(IS(GET(a,"workspaceStrategy"),"startFromOrigin")&&!strcmp(str(GET(a,"modelSelection"),"model"),"atlas"));
    accept();expectPage(SCHEDULES);chooseNth(AU_TASK,3);choose(AU_RUN_NOW);press(KEY_B);expectPage(TASK_INFO);
    choose(AU_RUN_NOW);accept();expectPage(SCHEDULES);chooseNth(AU_TASK,3);assert(indexOf(AU_RUN_NOW,0)<0);
    choose(AU_DELETE);accept();expectPage(SCHEDULES);assert(indexOf(AU_TASK,3)<0);
    chooseNth(AU_TASK,2);choose(AU_DELIVERIES);choose(AU_DELIVERY);chooseNth(AU_CONTENT,2);
    assert(strstr(str(GET(currentPage()->data,"delivery"),"body"),"opened"));
    backTo(TASK_INFO);choose(AU_ROTATE);accept();expectPage(SCHEDULES);
    chooseNth(AU_TASK,2);choose(AU_ADDRESS);expectPage(DISPLAY_QR);
    decodeDisplay("https://example.invalid/hooks/rotated");press(KEY_B);choose(AU_EDIT);
    choose(AU_HOOK);choose(AU_FILTERS);choose(AU_FILTER);choose(AU_OP);choose(AU_OP);choose(AU_OP);
    COPY(typed,"opened, reopened");choose(AU_COMPARE);choose(AU_KEEP);choose(AU_KEEP);
    COPY(typed,"{{body.id}}");choose(AU_REPLAY);COPY(typed,"240");choose(AU_MAX_AGE);choose(AU_KEEP);
    press(KEY_X);expectPage(CONFIRM);
    json_t *s=GET(currentPage()->args,"schedule");
    assert(NUM(s,"maxDeliveryAgeMinutes")==240&&!GET(GET(s,"signature"),"secret"));
    assert(!strstr(str(currentPage()->data,"preview"),"/hooks/")&&!GET(currentPage()->args,"webhook"));
    assert(json_array_size(GET(json_array_get(GET(s,"filters"),0),"value"))==2);
    accept();expectPage(SCHEDULES);chooseNth(AU_TASK,2);choose(AU_CLONE);choose(AU_SAVE);
    expectPage(SCHEDULE_EDIT);assert(strstr(status,"secret"));backTo(CONTEXT);press(KEY_B);
}
static void testWorkflowEditor(void){
    locateSample();press(KEY_DRIGHT);choose(W_WORKFLOWS);press(KEY_X);expectPage(FLOW_FILES);
    press(KEY_B);choose(AU_FILES);COPY(typed,"../bad");press(KEY_X);expectPage(FLOW_FILES);
    COPY(typed,"morning");press(KEY_X);expectPage(FLOW_DOCUMENT);
    assert(!strcmp(str(currentPage()->args,"relativePath"),"morning.ts"));choose(AU_DOCUMENT_REVIEW);accept();
    expectPage(FLOW_FILES);assert(flowNamed(currentPage()->data,"morning.ts"));
    chooseNth(AU_DOCUMENT,1);choose(AU_DEFINITION_EDIT);chooseNth(E_LINE,3);
    COPY(typed,"  () => Effect.succeed(\"Edited\"),");choose(E_REPLACE);press(KEY_X);
    expectPage(CONFIRM);assert(!strcmp(currentPage()->command,"workflows.saveDefinition"));
    json_t *remote=flowNamed(sampleDefinitions,"morning.ts");putString(remote,"source","// Remote edit");
    accept();assert(currentPage()->kind==CONFIRM&&currentPage()->mode==1&&!strcmp(str(remote,"source"),"// Remote edit"));
    backTo(FLOW_FILES);press(KEY_Y);chooseNth(AU_DOCUMENT,1);choose(AU_DEFINITION_EDIT);
    choose(E_LINE);COPY(typed,"// Local edit");choose(E_REPLACE);press(KEY_X);accept();
    expectPage(FLOW_FILES);assert(!strcmp(str(remote,"source"),"// Local edit"));
    chooseNth(AU_DOCUMENT,1);choose(AU_DEFINITION_DELETE);accept();expectPage(FLOW_FILES);
    assert(!flowNamed(sampleDefinitions,"morning.ts"));backTo(CONTEXT);press(KEY_B);
}
