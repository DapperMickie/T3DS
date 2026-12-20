/* Keep the selection tied to its thread, even when a run moves it to a
   different section. Apply a burst of events between gestures, outside the
   WebSocket callback. A sheet retains its original action targets until Back. */
typedef struct {
    int kind,index,offset;
    bool visible;
    char id[THREAD_CAP];
} SidebarPosition;
static const char *sidebarRowId(Row r){
    if(r.kind==R_INBOX)return inbox[r.t].th.id;
    if(r.kind==R_THREAD)return projs[r.p].t[r.t].id;
    if(r.kind==R_PROJECT||r.kind==R_EMPTY||r.kind==R_MORE)return projs[r.p].id;
    return "";
}
static void sidebarSelectTab(int which){
    tab=which;sel=tabSel[which];listY=tabY[which];build();
}
static void sidebarRemember(SidebarPosition *a,int which){
    sidebarSelectTab(which);a->kind=-1;
    if(!nrows)return;
    Row row=rowv[sel];a->kind=row.kind;a->index=row.t;
    COPY(a->id,sidebarRowId(row));
    a->offset=rowTop(sel)-listY;
    a->visible=a->offset+rowH(sel)>0&&a->offset<listBottom()-LIST_TOP;
}
static void sidebarRestore(const SidebarPosition *a,int which){
    sidebarSelectTab(which);
    int fallback=-1;
    if(a->kind==R_INBOX)for(int j=0;j<total;j++)
        if(!strcmp(inbox[j].th.id,a->id)){fallback=inbox[j].group;break;}
    for(int i=0;i<nrows;i++){
        Row r=rowv[i];
        if((r.kind==R_GROUP&&r.t==fallback&&folded[fallback])||
           (r.kind==a->kind&&(*a->id?!strcmp(sidebarRowId(r),a->id):r.t==a->index))){
            sel=i;
            if(a->visible)listY=rowTop(i)-a->offset;
            break;
        }
    }
    clampList();
    tabSel[which]=sel;tabY[which]=listY;
}
static void sidebarProjects(void){
    int n=(int)json_array_size(mobileProjects);
    int limit=maxInt(nproj,100);
    int take=minInt(n,minInt(limit,MAXP));
    Proj *next=calloc(take?take:1,sizeof *next);
    if(!next)return;
    for(int p=0;p<take;p++){
        Proj *out=next+p;json_t *it=json_array_get(mobileProjects,p);
        for(int j=0;j<nproj;j++)if(!strcmp(projs[j].id,str(it,"id"))){
            *out=projs[j];projs[j].t=NULL;projs[j].id[0]=0;break;
        }
        COPY(out->id,str(it,"id"));COPY(out->title,str(it,"title"));
        out->root=json_incref(GET(it,"workspaceRoot"));
        out->pinned=*str(it,"pinnedAt")||IS(it,"pinned");
        out->archived=*str(it,"archivedAt")||IS(it,"archived");
        out->autoPull=IS(it,"autoPull");
        if(*project&&!strcmp(project,out->id))COPY(projectTitle,out->title);
    }
    freeProjects();memcpy(projs,next,(size_t)take*sizeof *next);free(next);
    nproj=take;projMore=n>take&&take<MAXP;projCursor=take;
}
static const char *shellSendTime(json_t *item){
    const char *sent=str(item,"latestUserAuthoredMessageAt");
    if(!*sent)sent=str(item,"latestRunRequestedAt");
    return *sent?sent:str(item,"updatedAt");
}
static int workingOrder(const void *x,const void *y){
    json_t *a=*(json_t* const*)x,*b=*(json_t* const*)y;
    int order=strcmp(shellSendTime(b),shellSendTime(a));
    return order?order:strcmp(str(a,"threadId"),str(b,"threadId"));
}
static bool liveInbox(const char *focus){
    if(!sidebar.valid||!mobileThreads)return false;
    /* A hundred recently touched rows can be entirely Settled. Group
       before paging to keep work visible even on a large environment. */
    int wanted=0,base[4],offset[4]={0};
    memset(groupCount,0,sizeof groupCount);
    size_t i;json_t *item;
    size_t n=json_array_size(mobileThreads);
    json_t **rows=malloc((n?n:1)*sizeof *rows);
    if(!rows){strcpy(status,"Not enough memory to refresh");return false;}
    EACH(mobileThreads,i,item)groupCount[NUM(item,"group")]++;
    for(int g=0;g<4;g++)base[g]=g?base[g-1]+groupCount[g-1]:0;
    EACH(mobileThreads,i,item){
        int g=NUM(item,"group");rows[base[g]+offset[g]++]=item;
    }
    qsort(rows,groupCount[0],sizeof *rows,inboxOrder);
    qsort(rows+base[1],groupCount[1],sizeof *rows,workingOrder);
    for(int g=0;g<4;g++){
        if(focus)for(int j=groupLimit[g];j<groupCount[g];j++)
            if(!strcmp(str(rows[base[g]+j],"threadId"),focus)){groupLimit[g]=j+1;break;}
        wanted+=minInt(groupCount[g],groupLimit[g]);
    }
    wanted=minInt(MAXP*MAXT,wanted);
    if(wanted>inboxSize){
        Inbox *more=realloc(inbox==firstInbox?NULL:inbox,(size_t)wanted*sizeof *inbox);
        if(more){inbox=more;inboxSize=wanted;}
        else strcpy(status,"Not enough memory. ZL searches all threads");
    }
    total=cursor=0;nextPage=-1;sectionPages=true;
    for(int g=0;g<4;g++){
        for(int j=0;j<minInt(groupCount[g],groupLimit[g])&&total<minInt(inboxSize,wanted);j++){
            inboxItem(rows[base[g]+j]);inbox[total-1].group=g;
        }
    }
    free(rows);inboxFetched=osGetTime();return true;
}
static void sidebarLayout(void){
    int visible=tab;
    tabSel[visible]=sel;tabY[visible]=listY;
    SidebarPosition where[2]={{0}};
    for(int j=0;j<2;j++)sidebarRemember(&where[j],j);
    if(sidebar.projects)sidebarProjects();
    liveInbox(where[STATUS_TAB].kind==R_INBOX?where[STATUS_TAB].id:NULL);
    for(int p=0;p<nproj;p++){
        Proj *pr=projs+p;
        if(!pr->loaded)continue;
        int limit=minInt(MAXT,maxInt(6,pr->more?pr->cursor:pr->n));
        if(!reserveThreads(pr,limit))continue;
        pr->n=0;pr->more=false;
        size_t i;json_t *it;
        EACH(mobileThreads,i,it)if(!strcmp(str(it,"projectId"),pr->id)){
            if(pr->n==limit){pr->more=pr->n<MAXT;break;}
            readThread(&pr->t[pr->n++],it);
        }
        pr->cursor=pr->n;
        /* Don't evict an open search hit or a focused last row when a PC
           inserts a thread. Extra rows don't advance the paging cursor. */
        const char *keep[]={thread,where[PROJECT_TAB].kind==R_THREAD?where[PROJECT_TAB].id:""};
        for(int k=0;k<2&&pr->more&&pr->n<MAXT;k++){
            json_t *held=GET(mobileById,keep[k]);
            if(!*keep[k]||strcmp(str(held,"projectId"),pr->id))continue;
            int j=0;while(j<pr->n&&strcmp(pr->t[j].id,keep[k]))j++;
            if(j==pr->n&&reserveThreads(pr,pr->n+1))readThread(&pr->t[pr->n++],held);
        }
    }
    for(int j=0;j<2;j++)sidebarRestore(&where[j],j);
    sidebarSelectTab(visible);
    sidebar.dirty=sidebar.projects=false;
    sidebar.nextLayout=osGetTime()+140;
}
static void subscribeSidebar(void){
    snprintf(sidebar.request,sizeof sidebar.request,"%u",++serial);
    json_t *req=json_pack("{s:s,s:s,s:s,s:{s:I,s:b,s:b,s:b,s:b,s:b},s:[]}",
        "_tag","Request","id",sidebar.request,"tag","orchestration.subscribeShell",
        "payload","afterSequence",sidebar.sequence,"httpSnapshotFallback",1,
        "requestCompletionMarker",1,"acceptShellDeltas",1,"compactShell",1,"omitIdleSubagents",1,"headers");
    char *data=json_dumps(req,JSON_COMPACT);json_decref(req);
    if(data){enqueue(data);free(data);}else{sidebarRetry();return;}
    sidebar.deadline=osGetTime()+30000;
}
static bool serviceSidebar(bool holding){
    if(!count||!liveKeys[current][0]||!sidebar.valid||(!ws&&preview.active))return false;
    u64 now=osGetTime();
    if(sidebarActive()&&!sidebar.synced&&now>=sidebar.deadline){sidebarRetry();return false;}
    if(sidebar.repair){
        if(holding||saving()||busy()||waiting()||view==OVERLAY||now<sidebar.retryAt)return false;
        sidebarCancel();
#ifndef T3DS_SIM
        if(ensureMobileShell()){sidebar.projects=sidebar.dirty=true;}
        else{sidebarRetry();return false;}
#else
        return false;
#endif
    }
    if(!sidebarActive()&&now>=sidebar.retryAt&&!feed.retryAt&&!holding){
        if(!ws&&!openSocket(*thread!=0)){
            closeSocket();sidebarRetry();return false;
        }
        subscribeSidebar();
    }
    if(now>=sidebar.nextWake||(sidebar.nextExit&&now>=sidebar.nextExit)){
        sidebar.nextWake=now+10000;sidebar.nextExit=0;
        time_t when=time(NULL);
        size_t i;json_t *it;
        EACH(mobileThreads,i,it){
            u64 due=(u64)json_integer_value(GET(it,"graceUntil"));
            if(due>now){
                if(!sidebar.nextExit||due<sidebar.nextExit)sidebar.nextExit=due;
            }else if(due){
                json_object_del(it,"graceUntil");putInt(it,"group",shellGroup(it));sidebar.dirty=true;
            }
            if(IS(it,"snoozed")&&!shellDue(it,when)){
                shellFlag(it,"snoozed",false);putInt(it,"group",shellGroup(it));sidebar.dirty=true;
            }
        }
    }
    if(!sidebar.dirty||holding||view==OVERLAY||tab>STATUS_TAB||now<sidebar.nextLayout)return false;
    sidebarLayout();return true;
}
