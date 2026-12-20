/* A shell snapshot and subsequent events share this small, normalized cache.
   Discard command output, histories, request contents and other large fields
   immediately. Sparse updates must retain any field the server omitted. */
static json_t *mobileProjects,*mobileThreads,*mobileById,*mobileChildren;
static u64 shellTime;
static struct {
    char request[16];
    json_int_t sequence;
    bool valid,dirty,projects,repair,synced;
    u64 retryAt,deadline,nextLayout,nextWake,nextExit;
    unsigned failures;
} sidebar;
static bool sidebarActive(void){return sidebar.request[0]!=0;}
static bool sidebarStale(void){return sidebar.valid&&(sidebar.failures||sidebar.repair);}
static bool sidebarRetained(void){return sidebar.valid||sidebarActive();}
static void sidebarClosed(void){
    sidebar.request[0]=0;sidebar.synced=false;
}
static void sidebarCancel(void){
    if(ws&&sidebarActive()){
        char buf[84];snprintf(buf,sizeof buf,"{\"_tag\":\"Interrupt\",\"requestId\":\"%s\"}",sidebar.request);
        enqueue(buf);
    }
    sidebarClosed();
}
static void freeShellCache(void){
    json_decref(mobileProjects);mobileProjects=NULL;
    json_decref(mobileThreads);mobileThreads=NULL;
    json_decref(mobileById);mobileById=NULL;
    json_decref(mobileChildren);mobileChildren=NULL;shellTime=0;
}
static void forgetMobileShell(void){
    sidebarCancel();memset(&sidebar,0,sizeof sidebar);freeShellCache();
}
#include "inbox-order.h"
static int mobileNewest(const void *x,const void *y){
    json_t *a=*(json_t* const*)x,*b=*(json_t* const*)y;
    if(IS(a,"pinned")!=IS(b,"pinned"))return IS(b,"pinned")?1:-1;
    if(IS(a,"pinned")){
        int order=strcmp(orText(str(a,"pinOrderKey"),"~"),orText(str(b,"pinOrderKey"),"~"));
        if(order)return order;
    }
    int byTime=strcmp(str(b,"updatedAt"),str(a,"updatedAt"));
    return byTime?byTime:strcmp(str(a,"threadId"),str(b,"threadId"));
}
static void shellFlag(json_t *item,const char *name,bool enabled){
    json_object_set_new(item,name,json_boolean(enabled));
}
static bool shellDue(json_t *t,time_t now){
    if(!*str(t,"snoozedUntil")||stamp(str(t,"snoozedUntil"))<=now)return false;
    const char *since=str(t,"snoozedAt");
    if(*since&&(strcmp(str(t,"requestAt"),since)>0||
       (!strcmp(str(t,"status"),"failed")&&strcmp(str(t,"latestRunCompletedAt"),since)>0)))return false;
    return true;
}
static bool shellHidden(json_t *it){
    json_t *lineage=GET(it,"lineage");
    return !strcmp(str(lineage,"relationshipToParent"),"subagent")||
        IS(lineage,"sideChat")||IS(lineage,"workflowStep");
}
static int shellGroup(json_t *t){
    if(IS(t,"snoozed"))return 2;
    if(IS(t,"settled"))return 3;
    return !IS(t,"wantsInput")&&!IS(t,"pinned")&&(working(str(t,"status"))||GET(t,"graceUntil"))?1:0;
}
static void shellTransition(json_t *old,json_t *t){
    /* A run often finishes and immediately starts a follow-up. Match the
       phone's two-second grace for placement only. Attention is immediate. */
    u64 until=(u64)json_integer_value(GET(old,"graceUntil"));
    json_object_del(t,"graceUntil");
    if(old&&NUM(old,"group")==1&&!shellGroup(t)&&!IS(t,"pinned")&&!IS(t,"wantsInput")&&
       !IS(t,"hasActionableProposedPlan")&&!NUM(t,"pendingGuestMessageCount")&&
       (!strcmp(str(t,"status"),"completed")||!strcmp(str(t,"status"),"idle"))){
        u64 now=osGetTime();
        if(!until)until=now+2000;
        if(until>now){
            json_object_set_new(t,"graceUntil",json_integer(until));
            if(!sidebar.nextExit||until<sidebar.nextExit)sidebar.nextExit=until;
        }
    }
    putInt(t,"group",shellGroup(t));
}
static json_t *shellThread(json_t *old,const char *id,json_t *it,time_t now){
    json_t *t=old?json_copy(old):json_object();
    if(!t)return NULL;
    if(!old)putString(t,"threadId",id);
    static const char *fields[]={"projectId","title","updatedAt","createdAt","itemCount","activityRunStatus",
        "modelSelection","pinOrderKey","activeOrderKey","activeOrderAt","unsettledAt","lineage","tags","goal","handoff","pendingBackgroundTasks",
        "settledOverride","settledAt","snoozedUntil","snoozedAt","waitingForInput","hasPendingApproval","hasPendingUserInput",
        "latestUserAuthoredMessageAt","latestRunRequestedAt","latestRunCompletedAt","pendingGuestMessageCount","hasActionableProposedPlan"};
    for(size_t j=0;j<sizeof fields/sizeof *fields;j++)
        if(GET(it,fields[j]))json_object_set(t,fields[j],GET(it,fields[j]));
    /* Compact full rows omit an updatedAt equal to the settled/creation
       time. Missing fields on a patch instead mean "leave it alone". */
    if(!old&&!GET(it,"updatedAt"))
        putString(t,"updatedAt",*str(it,"settledAt")?str(it,"settledAt"):str(it,"createdAt"));
    if(GET(it,"group"))json_object_set(t,"folder",GET(it,"group"));
    if(GET(it,"modelSelection"))putString(t,"model",str(GET(it,"modelSelection"),"model"));
    if(GET(it,"status"))json_object_set(t,"runStatus",GET(it,"status"));
    if(GET(it,"pendingRuntimeRequest")){
        json_t *request=GET(it,"pendingRuntimeRequest");
        shellFlag(t,"pending",json_is_object(request)&&strcmp(str(request,"kind"),"auth_refresh"));
        putString(t,"requestAt",str(request,"createdAt"));
    }
    if(GET(it,"pinnedAt")||GET(it,"pinned"))shellFlag(t,"pinned",*str(it,"pinnedAt")||IS(it,"pinned"));
    const char *run=str(t,"activityRunStatus"),*override=str(t,"settledOverride");
    if(!*run)run=str(t,"runStatus");
    bool pending=IS(t,"pending")||IS(t,"hasPendingApproval")||IS(t,"hasPendingUserInput")||
        IS(t,"waitingForInput")||!strcmp(run,"waiting")||!strcmp(run,"waiting_for_input");
    bool settled=!strcmp(override,"settled")||(!*override&&*str(t,"settledAt")&&!working(run)&&!pending);
    putString(t,"status",*run?run:"idle");
    shellFlag(t,"snoozed",shellDue(t,now));shellFlag(t,"settled",settled);
    shellFlag(t,"wantsInput",pending);setReturnOrder(t);
    putInt(t,"group",shellGroup(t));
    return t;
}
#include "alerts.h"
static bool loadShellSnapshot(json_t *v,bool compact){
    if(!json_is_object(v))return false;
    bool omit=compact&&json_is_integer(GET(v,"snapshotSequence"));
    if((!json_is_array(GET(v,"projects"))&&(!omit||GET(v,"projects")))||
       (!json_is_array(GET(v,"threads"))&&(!omit||GET(v,"threads"))))return false;
    size_t i,n=0;json_t *it;
    size_t size=json_array_size(GET(v,"threads"));
    json_t **rows=calloc(size?size:1,sizeof *rows);
    if(!rows)return false;
    json_t *projects=json_array(),*threads=json_array(),*byId=json_object();
    json_t *children=json_object();
    if(!projects||!threads||!byId||!children)goto fail;
    EACH(GET(v,"projects"),i,it){
        if(!*str(it,"id")||*str(it,"deletedAt"))continue;
        if(json_array_append(projects,it))goto fail;
    }
    time_t now=time(NULL);
    EACH(GET(v,"threads"),i,it){
        const char *id=str(it,"id");
        if(!*id||GET(byId,id)||*str(it,"deletedAt")||*str(it,"archivedAt"))continue;
        if(shellHidden(it)){
            if(json_object_set_new(byId,id,json_false()))goto fail;
            if(IS(GET(it,"lineage"),"sideChat"))json_object_set(children,id,it);
            continue;
        }
        json_t *t=shellThread(NULL,id,it,now);
        if(!t||json_object_set_new(byId,id,t))goto fail;
        rows[n++]=t;
    }
    qsort(rows,n,sizeof *rows,mobileNewest);
    for(i=0;i<n;i++)if(json_array_append(threads,rows[i]))goto fail;
    free(rows);freeShellCache();
    mobileProjects=projects;mobileThreads=threads;mobileById=byId;mobileChildren=children;
    shellTime=osGetTime();
    sidebar.valid=json_is_integer(GET(v,"snapshotSequence"));
    sidebar.sequence=json_integer_value(GET(v,"snapshotSequence"));
    if(sidebar.valid)activitySnapshot(mobileThreads);
    sidebar.repair=false;sidebar.failures=0;sidebar.nextExit=0;
    return true;
fail:
    json_decref(projects);json_decref(threads);json_decref(byId);json_decref(children);free(rows);return false;
}
static bool mobileSnapshot(json_t *v){return loadShellSnapshot(v,IS(v,"compactShell"));}
static void sidebarReplaceThread(const char *id,json_t *item,bool patch,bool removed){
    if(!*id||!mobileById)return;
    json_t *old=GET(mobileById,id);
    if(json_is_false(old)){
        if(patch&&!removed){
            json_t *child=GET(mobileChildren,id);
            if(child){json_t *copy=json_copy(child);json_object_update(copy,item);json_object_set_new(mobileChildren,id,copy);}
            if(GET(item,"lineage")&&!shellHidden(item))sidebar.repair=true;
            return;
        }
        json_object_del(mobileById,id);json_object_del(mobileChildren,id);old=NULL;
    }
    if(!removed&&shellHidden(item)){
        if(old)sidebarReplaceThread(id,NULL,false,true);
        if(IS(GET(item,"lineage"),"sideChat"))json_object_set(mobileChildren,id,item);
        json_object_set_new(mobileById,id,json_false());return;
    }
    if(patch&&!old&&!removed){sidebar.repair=true;return;}
    if(!old&&removed)return;
    json_t *next=removed?NULL:shellThread(patch?old:NULL,id,item,time(NULL));
    if(!removed&&!next){sidebar.repair=true;return;}
    if(next)shellTransition(old,next);
    if(next&&old&&json_equal(old,next)){json_decref(next);return;}
    if(next&&sidebar.valid)activityChange(old,next);
    if(old){
        size_t i;json_t *e;
        EACH(mobileThreads,i,e)if(e==old){json_array_remove(mobileThreads,i);break;}
        json_object_del(mobileById,id);
    }
    if(next){
        size_t lo=0,hi=json_array_size(mobileThreads);
        while(lo<hi){
            size_t mid=lo+(hi-lo)/2;json_t *cur=json_array_get(mobileThreads,mid);
            if(mobileNewest(&next,&cur)<0)hi=mid;else lo=mid+1;
        }
        if(json_object_set(mobileById,id,next)||json_array_insert(mobileThreads,lo,next))sidebar.repair=true;
        json_decref(next);
    }
    sidebar.dirty=true;
}
static void sidebarReplaceProject(const char *id,json_t *item,bool removed){
    if(!*id||!mobileProjects)return;
    size_t i;json_t *it;
    EACH(mobileProjects,i,it)if(!strcmp(str(it,"id"),id)){
        if(removed)json_array_remove(mobileProjects,i);
        else if(json_array_set(mobileProjects,i,item))sidebar.repair=true;
        sidebar.dirty=sidebar.projects=true;
        return;
    }
    if(!removed){
        if(json_array_append(mobileProjects,item))sidebar.repair=true;
        sidebar.dirty=sidebar.projects=true;
    }
}
static void sidebarEvent(json_t *part){
    const char *kind=str(part,"kind");
    if(!strcmp(kind,"synchronized")){
        sidebar.synced=true;sidebar.failures=0;
        json_int_t high=json_integer_value(GET(part,"throughSequence"));
        if(high>sidebar.sequence)sidebar.sequence=high;
        return;
    }
    if(!strcmp(kind,"snapshot-required")){sidebar.repair=true;return;}
    if(!strcmp(kind,"snapshot")){
        /* On resume the server sends repository identities using the same
           envelope as a snapshot. It has no thread list and its cursor may
           be ahead of replay. T3DS doesn't display repository identities. */
        if(json_is_array(GET(part,"resolvedRepositoryIdentityRoots")))return;
        if(loadShellSnapshot(GET(part,"snapshot"),IS(part,"compactShell")))sidebar.projects=sidebar.dirty=true;
        else sidebar.repair=true;
        return;
    }
    if(sidebar.repair||!json_is_integer(GET(part,"sequence")))return;
    json_int_t seq=json_integer_value(GET(part,"sequence"));
    if(seq<sidebar.sequence)return;
    sidebar.sequence=seq;
    bool archived=!strcmp(str(part,"location"),"archive");
    if(!strcmp(kind,"thread.updated")){
        json_t *row=GET(part,"thread");
        sidebarReplaceThread(str(row,"id"),row,false,archived||*str(row,"archivedAt")||*str(row,"deletedAt"));
    }else if(!strcmp(kind,"thread.patched")){
        json_t *row=GET(part,"patch");
        sidebarReplaceThread(str(part,"threadId"),row,true,archived||*str(row,"archivedAt")||*str(row,"deletedAt"));
    }else if(!strcmp(kind,"thread.removed")){
        if(!archived)sidebarReplaceThread(str(part,"threadId"),NULL,false,true);
    }else if(!strcmp(kind,"project.updated")){
        json_t *p=GET(part,"project");sidebarReplaceProject(str(p,"id"),p,*str(p,"deletedAt"));
    }else if(!strcmp(kind,"project.removed"))sidebarReplaceProject(str(part,"projectId"),NULL,true);
}
static void sidebarRetry(void){
    sidebarCancel();
    if(sidebar.failures<5)sidebar.failures++;
    sidebar.retryAt=osGetTime()+(1000u<<sidebar.failures);
}
static bool receiveSidebar(json_t *root){
    if(!sidebarActive()||strcmp(str(root,"requestId"),sidebar.request))return false;
    const char *tag=str(root,"_tag");
    if(!strcmp(tag,"Exit")){
        sidebarClosed();
        if(!sidebar.repair)sidebarRetry();
    }else if(!strcmp(tag,"Chunk")){
        size_t i;json_t *part;EACH(GET(root,"values"),i,part)sidebarEvent(part);
        char ack[76];snprintf(ack,sizeof ack,"{\"_tag\":\"Ack\",\"requestId\":\"%s\"}",sidebar.request);
        enqueue(ack);
    }
    return true;
}
