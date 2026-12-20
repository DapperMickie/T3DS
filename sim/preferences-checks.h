static void testClientSettings(void){
    json_decref(activityTimes);activityTimes=NULL;
    locateSample();activityReset();demoSidebar();
    activityReset();prefs.alerts|=SETTING_HOME;
    json_t *row=json_pack("{s:s,s:s}","status","running","updatedAt","2026-09-11T00:10:00Z");
    sidebarReplaceThread("t3",row,true,false);tick();assert(!activityUnread());
    putString(row,"status","completed");putString(row,"latestRunCompletedAt","2026-09-11T00:15:00Z");
    sidebarReplaceThread("t3",row,true,false);tick();
    assert(activityUnread()==1&&alerts.popup&&alerts.list[0].type==ALERT_DONE);
    sidebarReplaceThread("t3",row,true,false);now+=1700;tick();assert(activityUnread()==1&&alerts.homeSent==1);
    putFlag(row,"hasPendingApproval",true);putString(row,"updatedAt","2026-09-11T00:20:00Z");
    sidebarReplaceThread("t3",row,true,false);tick();
    assert(alerts.list[0].type==ALERT_ACTION&&activityUnread()==2);
    now+=4000;tick();assert(!alerts.popup&&alerts.homeSent==1);
    json_t *v=preferenceData();char *s=json_dumps(v,0);
    assert(!strstr(s,"t3\"")&&!strstr(s,alerts.list[0].title));free(s);
    activityReset();applyPreferences(v);json_decref(v);activitySnapshot(mobileThreads);assert(!activityUnread());
    putString(GET(mobileById,"t3"),"updatedAt","2026-09-11T00:30:00Z");
    activitySnapshot(mobileThreads);assert(activityUnread()==1&&!alerts.popup&&!alerts.waiting);
    json_decref(row);press(KEY_SELECT);
    for(int j=MACHINES;j<ALERT_MENU;j++)press(KEY_DDOWN);
    press(KEY_A);expectPage(PREF_NOTICES);choose(CS_INBOX);expectPage(PREF_FEED);
    press(KEY_X);assert(!activityUnread());choose(CS_NOTICE);assert(view==CHAT&&!strcmp(thread,"t3"));
    press(KEY_SELECT);for(int j=MACHINES;j<UI_MENU;j++)press(KEY_DDOWN);
    press(KEY_A);expectPage(PREF_DEVICE);
    for(int i=1;i<=4;i++){press(KEY_DRIGHT);assert(prefs.theme==i%4);validate();}
    choose(CS_REVIEW);choose(CS_PREDICT);choose(CS_LINES);
    assert(prefs.review&&prefs.predictive&&prefs.multiline);v=preferenceData();
    prefs.review=prefs.predictive=prefs.multiline=false;applyPreferences(v);json_decref(v);
    assert(prefs.review&&prefs.predictive&&prefs.multiline);
    choose(CS_SPEECH);expectPage(READ_OPTIONS);press(KEY_B);choose(CS_DATASHEET);expectPage(PREF_STORAGE);
    choose(CS_CLEAR_LOCAL);assert(sel==0&&currentPage()->mode);press(KEY_B);press(KEY_B);
    assert(panel==HOME&&rowv[sel].t==UI_MENU);press(KEY_B);
    prefs.review=prefs.predictive=prefs.multiline=false;prefs.alerts&=~SETTING_HOME;
    activityReset();forgetMobileShell();disconnectLive();inboxFetched=0;chooseTab(PROJECT_TAB);loadProjects(false);
}
