static void loadTools(void){
    json_t *r=rpc(NULL,json_object());
    if(r){json_decref(catalog);catalog=r;}
    toolCount=json_array_size(GET(catalog,"tools"));
    if(toolCount>200)toolCount=200;
}
static void enterOverlay(void){
    if(view==OVERLAY)return;
    if(trackerOpen())stopRemote();
    sideSel=sel;sideY=listY;view=OVERLAY;detail=false;panel=HOME;
    sel=listY=0;stopArmed=0;status[0]=0;
    build();
}
static void leaveOverlay(void){
    if(onPage()){stopRemote();detachTerminal();}
    clearPages();view=*thread?CHAT:PROJECTS;detail=false;
    sel=sideSel;listY=sideY;status[0]=0;
    build();ensureVisible();
}
static void inspectText(const char *s){addText(&inspector,s,PLAIN);}
static void toolAction(int t){
    json_t *tool=json_array_get(GET(catalog,"tools"),t);
    if(!tool)return;
    if(!detail||toolSel!=t){
        toolSel=t;detail=true;inspector.length=0;
        inspectText(str(tool,"description"));inspectText("\n");
        char *s=json_dumps(GET(tool,"inputSchema"),JSON_INDENT(2));
        if(s){inspectText(s);free(s);}
        setFirst(&inspector,0);return;
    }
    char name[128],initial[THREAD_CAP+32]="{}";
    COPY(name,str(tool,"name"));
    if(*thread && GET(GET(GET(tool,"inputSchema"),"properties"),"threadId"))
        snprintf(initial,sizeof initial,"{\"threadId\":\"%s\"}",thread);
    if(!keyboard("Run with JSON arguments",initial))return;
    json_t *args=json_loads(entry,JSON_REJECT_DUPLICATES,NULL);
    if(!json_is_object(args)){json_decref(args);strcpy(status,"Expected a JSON object");return;}
    json_t *r=rpc(name,args);
    if(r){
        char *s=json_dumps(r,JSON_INDENT(2)|JSON_ENCODE_ANY);
        inspector.length=0;if(s){inspectText(s);free(s);}json_decref(r);
        setFirst(&inspector,0);
    }
}
static void chooseTab(int next){
    if(!count){showEnvironments();return;}
    if(view==OVERLAY)leaveOverlay();
    if(tab==next){if(trackerOpen())enterTickets();return;}
    if(tab<=STATUS_TAB)homeTab=tab;
    if(next==USAGE_TAB)usageReturn=homeTab;
    if(trackerOpen())stopRemote();
    if(tab==USAGE_TAB){stopQuery();bar=-1;}
    tabSel[tab]=sel;tabY[tab]=listY;
    tab=next;sel=tabSel[tab];listY=tabY[tab];status[0]=0;stopArmed=0;
    if(tab==STATUS_TAB&&(!inboxFetched||osGetTime()>inboxFetched+60000))fetchInbox(cursor);
    if(tab==USAGE_TAB)requestUsage(false);
    if(trackerOpen())enterTickets();
    build();if(focusVisible||usageOpen())ensureVisible();
}
static void findThreads(bool edit){
    if(edit){
        if(!keyboard("Find a project or thread",searchTerm))return;
        if(strlen(entry)<2){strcpy(status,"Enter at least two characters");return;}
        COPY(searchTerm,entry);
    }
    enterOverlay();panel=FIND;detail=false;matchCount=sel=listY=0;
    json_t *r=rpc("t3_thread_search",json_pack("{s:s,s:i}","query",searchTerm,"limit",40));
    if(r){
        size_t i;json_t *match;
        json_array_foreach(GET(r,"matches"),i,match){
            if(matchCount>=40)break;
            Inbox *a=&matches[matchCount].item;
            COPY(a->pid,str(match,"projectId"));readThread(&a->th,match);
            COPY(matches[matchCount].snippet,str(match,"snippet"));matchCount++;
        }
        json_decref(r);
    }
    build();
}
static void openInbox(Inbox *a){
    if(!strcmp(thread,a->th.id)&&((ws&&*feed.request)||!liveKeys[current][0])){jumpToLatest();ensureVisible();return;}
    COPY(thread,a->th.id);COPY(title,*a->th.title?a->th.title:"Untitled thread");COPY(state,a->th.status);
    COPY(project,a->pid);COPY(projectTitle,projectName(a->pid));
    view=CHAT;detail=false;chat.length=chat.first=0;received=false;stopArmed=0;
    latest();build();ensureVisible();
}
static void openMatch(int i){
    leaveOverlay();chooseTab(PROJECT_TAB);
    Inbox *a=&matches[i].item;
    for(int p=0;p<nproj;p++)if(!strcmp(projs[p].id,a->pid)){
        Proj *pr=&projs[p];
        pr->open=true;
        if(!pr->loaded)fetchThreads(pr,false);
        for(int j=0;j<pr->n;j++)if(!strcmp(pr->t[j].id,a->th.id)){
            build();openThread(p,j);return;
        }
        /* Keep a search hit visible even if it is beyond the initial six. */
        if(pr->n<MAXT&&reserveThreads(pr,pr->n+1)){
            pr->t[pr->n++]=a->th;pr->open=true;pr->loaded=true;
            build();openThread(p,pr->n-1);return;
        }
        build();selectRow(R_PROJECT,p,0);break;
    }
    openInbox(a);
}
static void refresh(void){
    status[0]=0;
    if(view==OVERLAY&&panel==MACHINES)return;
    if(view==OVERLAY){
        if(onPage())reloadPage();
        else if(panel==FIND)findThreads(false);
        else if(panel==CATALOG){detail=false;loadTools();build();}
        else{leaveOverlay();refresh();}
        return;
    }
    if(trackerOpen()){fetchTickets(false);return;}
    if(usageOpen()){requestUsage(true);return;}
    forgetMobileShell();
    if(tab==STATUS_TAB){fetchInbox(cursor);build();}
    else loadProjects(false);
    if(*thread&&(!ws||!*feed.request))latest();
    ensureVisible();
}
static void loadHost(int next){
    activityReset();forgetMobileShell();
    resetNavigation();disconnectLive();resetUsage();homeTab=0;
    tab=cursor=total=0;nextPage=-1;inboxFetched=0;
    memset(tabSel,0,sizeof tabSel);memset(tabY,0,sizeof tabY);
    current=next;
    session[0]=thread[0]=project[0]=title[0]=state[0]=projectTitle[0]=status[0]=0;
    detail=received=projMore=false;chat.length=chat.first=0;view=PROJECTS;
    json_decref(catalog);catalog=NULL;toolCount=0;
    freeProjects();nrows=sel=listY=projCursor=0;expandedFirst=false;
    matchCount=0;searchTerm[0]=0;
    savePreferences();
    if(count){loadProjects(false);chooseTab(firstTab);}
    else showEnvironments();
}
static void switchHost(int next){
    if(next<0||next>=count)return;
    if(next==current){leaveOverlay();return;}
    loadHost(next);
}
static void pickMetric(int next){
    if(next==metric&&bar<0)return;
    metric=next;bar=-1;listY=0;status[0]=0;
    if(metric!=LIMITS)rankModels();
    requestUsage(false);build();ensureVisible();
}
static void pickRange(int next){
    if(next==period)return;
    period=next;bar=-1;listY=0;
    requestUsage(false);build();ensureVisible();
}
static void pickFilter(int i){
    if(i<0||i>=nrows)return;
    sel=i;
    if(metric==LIMITS){provider=rowv[i].t;limitPage=0;resetTime=false;}
    else selectedModel=rowv[i].t;
    ensureVisible();
}
static void inspectBar(int i){
    if(!hasReport()||metric==LIMITS||!usage.n)return;
    bar=i<0?0:i>=usage.n?usage.n-1:i;
}
static void activateRow(int i){
    if(i<0||i>=nrows)return;
    Row r=rowv[i];
    bool same=i==sel;
    sel=i;
    switch(r.kind){
        case R_GROUP:folded[r.t]=!folded[r.t];build();ensureVisible();break;
        case R_INBOX:openInbox(&inbox[r.t]);break;
        case R_MATCH:openMatch(r.t);break;
        case R_FOUND:
            leaveOverlay();chooseTab(PROJECT_TAB);
            if(!projs[r.p].open)toggleProject(r.p);
            selectRow(R_PROJECT,r.p,0);focusVisible=true;break;
        case R_PAGE:
            if(r.t>=2){
                int group=r.t-2;
                groupLimit[group]=minInt(groupCount[group],groupLimit[group]+10);
                if(!liveInbox(NULL))fetchInbox(0);
                build();ensureVisible();
            }else{fetchInbox(r.t?nextPage:cursor>=100?cursor-100:0);sel=listY=0;build();}
            break;
        case R_FILTER:
            if(!same)pickFilter(i);
            else if(metric!=LIMITS)inspectBar(usage.n-1);
            else if(quotas.accounts[provider].count>3)
                limitPage=(limitPage+1)%((quotas.accounts[provider].count+2)/3);
            else if(quotas.accounts[provider].count)resetTime=!resetTime;
            break;
        case R_PROJECT:toggleProject(r.p);break;
        case R_THREAD:openThread(r.p,r.t);break;
        case R_MORE:fetchThreads(&projs[r.p],true);build();ensureVisible();break;
        case R_EMPTY:newThread(r.p);break;
        case R_PROJMORE:loadProjects(true);break;
        case R_OPTION:
            if(!same&&onPage())currentPage()->scroll=0;
            pickOption(r.t);break;
        case R_TICKET:openTicket(i);break;
        case R_NEXT:fetchTickets(true);break;
        case R_TOOL:toolAction(r.t);break;
        case R_HOST:switchHost(r.t);break;
        case R_ADD_HOST:addEnvironment();break;
        case R_MENU:
            if(r.t>=START_TAB&&r.t<=PROGRESS){adjustPreference(r.t,1);break;}
            if(r.t>=ALERT_MENU&&r.t<=HOST_MENU){settingsOpen(r.t);break;}
            panel=r.t;sel=panel==MACHINES?current:0;listY=0;
            if(panel==CATALOG&&!catalog)loadTools();
            build();ensureVisible();break;
    }
}
static void collapseOrParent(void){
    if(!nrows)return;
    Row r=rowv[sel];
    if(tab==STATUS_TAB){
        if(r.kind==R_GROUP){folded[r.t]=true;build();ensureVisible();}
        if(r.kind==R_INBOX||(r.kind==R_PAGE&&r.t>=2)){while(sel&&rowv[sel].kind!=R_GROUP)sel--;ensureVisible();}
    }else if(r.kind==R_PROJECT){if(projs[r.p].open)toggleProject(r.p);}
    else if(r.kind!=R_PROJMORE)selectRow(R_PROJECT,r.p,0);
}
static void back(void){
    status[0]=0;
    if(view==OVERLAY){
        if(!count&&!onPage()){showEnvironments();return;}
        if(onPage())previousPage();
        else if(detail)detail=false;
        else if(panel==FIND)leaveOverlay();
        else if(panel!=HOME){sel=panel-MACHINES;panel=HOME;listY=0;build();ensureVisible();}
        else leaveOverlay();
    }else if(usageOpen()){
        if(bar>=0)bar=-1;
        else chooseTab(usageReturn);
    }else if(trackerOpen())chooseTab(homeTab);
    else if(tab==STATUS_TAB)chooseTab(PROJECT_TAB);
    else if(*thread){
        /* Closing a view never interrupts the run on the host. */
        if(sidebarRetained())detachConversation();else disconnectLive();
        thread[0]=state[0]=title[0]=project[0]=projectTitle[0]=0;
        chat.first=chat.length=0;received=false;stopArmed=0;view=PROJECTS;
        build();ensureVisible();
    }else collapseOrParent();
}
static bool newProjectAction(void){
    if(*thread||tab!=PROJECT_TAB||!nrows||view==OVERLAY)return false;
    Row r=rowv[sel];
    return r.kind==R_PROJECT||r.kind==R_EMPTY||(!*thread&&r.kind!=R_PROJMORE);
}
static void compose(void){
    if(view==OVERLAY){
        if(onPage())pageShortcut();else if(detail)toolAction(toolSel);
        else if(panel==FIND)findThreads(true);
        else if(panel==MACHINES)addEnvironment();
        return;
    }
    if(trackerOpen()){trackerShortcut(KEY_X);return;}
    if(usageOpen()){
        if(metric==LIMITS)usedMode=!usedMode;
        else pickRange((period+1)%4);
        return;
    }
    if(newProjectAction()){newThread(rowv[sel].p);return;}
    if(*thread)sendMessage();
    else if(tab==STATUS_TAB&&nrows&&rowv[sel].kind==R_INBOX){
        const char *id=inbox[rowv[sel].t].pid;
        chooseTab(PROJECT_TAB);
        for(int p=0;p<nproj;p++)if(!strcmp(projs[p].id,id)){
            selectRow(R_PROJECT,p,0);newThread(p);break;
        }
    }else chooseTab(PROJECT_TAB);
}
