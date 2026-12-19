static int sampleGroup(const char *id){
    for(int j=0;j<total;j++)if(!strcmp(inbox[j].th.id,id))return inbox[j].group;
    return -1;
}
static void samplePatch(const char *id,json_t *fields){
    pushSidebar(json_pack("{s:s,s:I,s:s,s:s,s:o}","kind","thread.patched",
        "sequence",sidebar.sequence+1,"threadId",id,"location","active","patch",fields));
}
static void largeLiveInbox(void){
    json_t *rows=json_array();
    for(int i=0;i<220;i++){
        char id[24];snprintf(id,sizeof id,"recent-%03d",i);
        json_array_append_new(rows,json_pack("{s:s,s:s,s:s,s:s,s:s}",
            "id",id,"projectId","p0","title",id,"settledOverride","settled","createdAt","2026-03-01"));
    }
    json_array_append_new(rows,json_pack("{s:s,s:s,s:s,s:s,s:s}","id","old","projectId","p0","status","running",
                                         "createdAt","2025-01-01","title","An old thread that is working"));
    json_array_append_new(rows,json_pack("{s:s,s:s,s:s,s:{s:s}}","id","child","projectId","p0",
        "status","running","lineage","relationshipToParent","subagent"));
    json_t *snapshot=json_pack("{s:O,s:o,s:i}","projects",sampleProjects,"threads",rows,"snapshotSequence",540);
    assert(mobileSnapshot(snapshot));json_decref(snapshot);
    sidebarReplaceThread("child",NULL,true,false);assert(!sidebar.repair);
    assert(liveInbox(NULL)&&sectionPages&&groupCount[3]==220&&groupCount[1]==1);
    assert(sampleGroup("child")==-1&&sampleGroup("old")==1&&sampleGroup("recent-218")==-1);
    chooseTab(STATUS_TAB);bool was=folded[3];folded[3]=false;build();
    for(int j=0;j<12;j++){
        int i=0;while(i<nrows&&rowv[i].kind!=R_PAGE)i++;
        assert(i<nrows&&rowv[i].t==5);sel=i;activateRow(i);
    }
    assert(inboxSize>100&&total==127&&sampleGroup("recent-108")==3&&sampleGroup("old")==1);
    json_t *failed=json_pack("{s:s}","status","failed");
    sidebarReplaceThread("old",failed,true,false);json_decref(failed);
    assert(liveInbox(NULL)&&sampleGroup("old")==0);
    for(int j=0;j<10;j++){
        char id[32];snprintf(id,sizeof id,"run-%d",j);
        json_t *row=json_pack("{s:s,s:s,s:s}","status","running","projectId","p0",
                                 "latestUserAuthoredMessageAt","2026-04-04");
        sidebarReplaceThread(id,row,false,false);json_decref(row);
    }
    json_t *again=json_pack("{s:s,s:s,s:s}","status","running","latestUserAuthoredMessageAt","2025-01-01",
                            "updatedAt","2027-01-12");
    sidebarReplaceThread("old",again,true,false);json_decref(again);
    assert(liveInbox(NULL)&&sampleGroup("old")==-1);
    assert(liveInbox("old")&&sampleGroup("old")==1&&groupLimit[1]==11);
    folded[3]=was;chooseTab(PROJECT_TAB);resetInbox();inboxFetched=total=0;
}
static void testSidebar(void){
    locateSample();
    demoActivity();
    assert(workCount==1&&!strcmp(work[0].label,"Get-Content"));
    assert(chat.kind[chat.length-1]==ACTIVITY&&!inChat("Hidden output")&&!inChat("sidebar.ts"));
    int lines=chat.length;
    pushEvent((int)feed.sequence+1,"turn-item.updated",json_pack("{s:s,s:s,s:s,s:s}",
        "type","dynamic_tool","id","other","toolName","mcp__tools__fetch","status","running"));tick();
    assert(workCount==2&&!strcmp(work[1].label,"fetch")&&chat.length==lines);
    pushEvent((int)feed.sequence+1,"turn-item.updated",json_pack("{s:s,s:s,s:s}",
        "type","dynamic_tool","id","other","status","completed"));tick();
    assert(workCount==1&&!strcmp(work[0].label,"Get-Content"));
    pushEvent((int)feed.sequence+1,"turn-item.updated",json_pack("{s:s,s:s,s:s,s:s}",
        "type","command_execution","id","demo-tool","status","completed","output","Hidden output"));tick();
    assert(!workCount&&chat.length==lines-1);
    char label[48];commandLabel(label,sizeof label,"/bin/bash -lc 'git status'");assert(!strcmp(label,"git"));
    commandLabel(label,sizeof label,"NAME=secret tool");assert(!strcmp(label,"command"));
    chooseTab(STATUS_TAB);demoSidebar();
    assert(ws&&feed.haveSnapshot&&sidebar.synced&&sidebar.sequence==45&&sampleGroup("t3")==0);
    /* Marked repository metadata can precede both replay and live updates. */
    json_t *cache=mobileThreads,*sample=GET(mobileById,"t3");
    pushSidebar(json_pack("{s:s,s:b,s:[s],s:{s:i,s:[{s:s}]}}",
        "kind","snapshot","compactShell",1,"resolvedRepositoryIdentityRoots","/atlas",
        "snapshot","snapshotSequence",70,"projects","id","p0"));tick();
    assert(!sidebar.repair&&sidebar.synced&&sidebar.sequence==45&&mobileThreads==cache&&GET(mobileById,"t3")==sample);
    pushSidebar(json_pack("{s:s,s:[s],s:{s:i,s:[],s:[]}}",
        "kind","snapshot","resolvedRepositoryIdentityRoots","/atlas",
        "snapshot","snapshotSequence",81,"projects","threads"));tick();
    assert(!sidebar.repair&&sidebar.synced&&sidebar.sequence==45&&mobileThreads==cache);
    int which=0;while(which<nrows&&strcmp(sidebarRowId(rowv[which]),"t3"))which++;
    assert(which<nrows);sel=which;ensureVisible();
    void *connection=ws;
    json_t *exit=json_pack("{s:s,s:s,s:{s:s}}","_tag","Exit","requestId",feed.request,"exit","_tag","Failure");
    receiveMessage(exit);json_decref(exit);tick();
    assert(!*feed.request&&!feed.haveSnapshot&&ws==connection&&sidebar.synced&&!broken);
    latest();tick();assert(ws==connection&&feed.haveSnapshot&&sidebar.synced);
    int acks=simAcks;
    for(int i=0;i<8;i++)demoSidebarStep();
    assert(simAcks==acks+1&&sampleGroup("t3")==1&&!strcmp(sidebarRowId(rowv[sel]),"t3"));
    assert(working(projs[0].t[0].status)&&!strcmp(projs[0].t[0].id,"t3"));
    expectVisible();
    pushSidebar(json_pack("{s:s,s:i,s:s,s:{s:s}}","kind","thread.patched","sequence",44,
                            "threadId","t3","patch","status","failed"));tick();
    assert(sampleGroup("t3")==1&&sidebar.sequence==46);
    int y=LIST_TOP+rowTop(sel)-listY+12;stylus(112,y,true);
    samplePatch("t3",json_pack("{s:{s:s}}","pendingRuntimeRequest","id","one"));
    tick();assert(sampleGroup("t3")==1&&sidebar.dirty);
    stylus(112,y+14,true);stylus(0,0,false);tick();
    assert(sampleGroup("t3")==0&&!strcmp(thread,"t0"));
    samplePatch("t3",json_pack("{s:n,s:s}","pendingRuntimeRequest","title","Renamed on PC"));
    tick();assert(sampleGroup("t3")==1&&!strcmp(projs[0].t[0].title,"Renamed on PC"));
    for(int i=8;i<33;i++)demoSidebarStep();
    assert(sampleGroup("t3")==1&&!working(projs[0].t[0].status));
    for(int i=33;i<41;i++)demoSidebarStep();
    assert(sampleGroup("t3")==0);
    samplePatch("t3",json_pack("{s:s}","snoozedUntil","2037-01-01T00:00:00Z"));tick();
    assert(sampleGroup("t3")==2);
    samplePatch("t3",json_pack("{s:n,s:s}","snoozedUntil","settledOverride","settled"));tick();
    assert(sampleGroup("t3")==3);
    press(KEY_SELECT);
    pushSidebar(json_pack("{s:s,s:i,s:s,s:{s:s,s:s,s:s,s:s,s:s}}",
        "kind","thread.updated","sequence",78,"location","active","thread",
        "id","new-on-pc","projectId","p0","title","Live from PC","status","running","updatedAt","2031-02-01"));
    tick();assert(sampleGroup("new-on-pc")==-1&&sidebar.dirty);
    press(KEY_B);assert(sampleGroup("new-on-pc")==1&&!strcmp(projs[0].t[0].id,"new-on-pc"));
    pushSidebar(json_pack("{s:s,s:i,s:s,s:s}","kind","thread.removed","sequence",79,
                        "location","active","threadId","new-on-pc"));tick();
    assert(sampleGroup("new-on-pc")==-1&&ws==connection&&feed.haveSnapshot);
    pushSidebar(json_pack("{s:s,s:i,s:{s:s,s:s}}","kind","project.updated","sequence",80,
        "project","id","p0","title","Renamed project"));tick();
    assert(!strcmp(projs[0].title,"Renamed project")&&!strcmp(projectTitle,"Renamed project"));
    chooseTab(PROJECT_TAB);press(KEY_B);assert(ws==connection&&sidebar.synced&&!*feed.request);
    int sent=simSent;
    simOffline=true;step(0);assert(!ws&&sidebar.retryAt);
    simOffline=false;now+=3000;step(0);
    assert(ws&&json_array_size(pending)==1);
    json_t *request=json_array_get(pending,0);
    assert(!strcmp(str(request,"tag"),"orchestration.subscribeShell"));
    assert(IS(GET(request,"payload"),"omitIdleSubagents"));
    assert(NUM(GET(request,"payload"),"afterSequence")==80);
    tick();assert(sidebar.synced&&simSent==sent);
    now+=16000;tick();assert(!heartbeatDeadline&&sidebar.synced);
    simSlow=true;now+=16000;tick();assert(heartbeatDeadline&&sidebar.synced);
    now+=16000;tick();assert(ws&&sidebar.synced);
    now+=15000;step(0);assert(!ws&&sidebar.retryAt&&!heartbeatDeadline&&sidebarStale());
    simSlow=false;now+=3000;tick();
    assert(ws&&sidebar.synced&&sidebar.sequence==80&&!sidebarStale()&&simSent==sent);
    pushSidebar(json_pack("{s:s}","kind","snapshot-required"));tick();
    assert(sidebar.repair&&!sidebarActive());
    json_t *empty=json_pack("{s:b,s:i}","compactShell",1,"snapshotSequence",96);
    assert(mobileSnapshot(empty)&&!json_array_size(mobileThreads)&&!json_array_size(mobileProjects));
    json_decref(empty);
    json_t *small=json_pack("{s:s,s:s}","createdAt","2026-03-01","settledAt","2026-04-04");
    json_t *row=shellThread(NULL,"compact",small,time(NULL));
    assert(!strcmp(str(row,"updatedAt"),"2026-04-04"));json_decref(row);json_decref(small);
    largeLiveInbox();
    forgetMobileShell();disconnectLive();inboxFetched=0;loadProjects(false);
    assert(!sidebar.valid&&!sidebar.dirty&&!mobileById);
}
