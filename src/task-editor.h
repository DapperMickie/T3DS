/* Task drafts are local until review. In particular, a new webhook is
   paused, and changing a trigger must never retain another trigger's keys. */
enum {
    AU_NEW=1900,AU_TARGET,AU_TRIGGER,AU_SET_TRIGGER,AU_ACTIVE,AU_MODEL,AU_PERMISSIONS,AU_INTERACT,
    AU_DEST,AU_PROJECT,AU_THREAD,AU_BIND,AU_UNBIND,AU_MODE,AU_SPACE,AU_BASE,AU_REMOTE,AU_CLONE,
    AU_RUN_NOW,AU_DELETE,AU_HOOK,AU_ADDRESS,AU_ROTATE,AU_DELIVERIES,AU_DELIVERY,AU_CONTENT,
    AU_MAX_AGE,AU_REPLAY,AU_COALESCE,AU_WINDOW,AU_VERIFY,AU_HEADER,AU_ENCODING,AU_PREFIX,
    AU_SECRET,AU_FILTERS,AU_FILTER,AU_PATH,AU_OP,AU_COMPARE,AU_KEEP,AU_DROP,AU_FILES,
    AU_DOCUMENT,AU_DEFINITION_NEW,AU_DEFINITION_EDIT,AU_DEFINITION_DELETE,AU_DOCUMENT_REVIEW,
    AU_PROMPT_LINES,AU_GO_THREAD
};
static const char *const taskTypes[]={"interval","fixed_time","once","webhook"};
static const char *const taskLabels[]={"Interval","Clock time","Once","Webhook"};
static const char *const taskModes[]={"new_thread","continue","fresh_session"};
static const char *const taskDestinations[]={"New thread each time","Keep conversation","Fresh session"};
static const char *const hookOps[]={"equals","notEquals","startsWith","in","exists"};
static const char *const hookNames[]={"Equals","Does not equal","Starts with","One of","Exists"};
static int taskIndex(const char *s,const char *const *items,int n){
    for(int i=0;i<n;i++)if(!strcmp(s,items[i]))return i;
    return 0;
}
static bool taskCanCycle(int kind,int c){
    if(kind==SCHEDULE_EDIT)return c==AU_DAY||c==AU_ACTIVE||c==AU_PERMISSIONS||c==AU_INTERACT;
    if(kind==TASK_TARGET)return c==AU_MODE||c==AU_SPACE||c==AU_REMOTE;
    if(kind==TASK_HOOK)return c==AU_VERIFY||c==AU_ENCODING;
    return kind==TASK_FILTER&&c==AU_OP;
}
static int taskMode(json_t *v){
    return *str(v,"threadMode")?taskIndex(str(v,"threadMode"),taskModes,3):(*str(v,"threadId")?1:0);
}
static const char *taskProject(json_t *v){
    const char *id=str(v,"projectId");
    for(int i=0;i<nproj;i++)if(!strcmp(projs[i].id,id))return projs[i].title;
    return orText(id,"Choose project");
}
static json_t *taskSchedule(int which){
    if(which==0)return json_pack("{s:s,s:i}","type","interval","everyMs",3600000);
    if(which==1)return json_pack("{s:s,s:s}","type","fixed_time","timeOfDay","09:00");
    if(which==2){
        char date[32];dateLabel(date,sizeof date,time(NULL)+86400,"%Y-%m-%dT%H:%M:00Z");
        return json_pack("{s:s,s:s}","type","once","runAt",date);
    }
    return json_pack("{s:s,s:n,s:[]}","type","webhook","signature","filters");
}
static void newTask(json_t *source){
    Page *ctx=parentKind(CONTEXT);json_t *v=NULL;
    if(source){
        v=json_deep_copy(source);
        const char *clear[]={"id","webhook","blockedByPolicy","lastRunAt","lastRunStatus","lastRunError",
                             "runCount","nextRunAt","threadId","updatedAt","createdAt",NULL};
        for(int i=0;clear[i];i++)json_object_del(v,clear[i]);
        char label[144];snprintf(label,sizeof label,"Copy of %.128s",str(source,"title"));putString(v,"title",label);
        putFlag(v,"enabled",false);putString(v,"threadMode","new_thread");
    }else{
        json_t *a=ctx?ctx->args:NULL;
        const char *pid=str(a,"projectId");
        v=json_pack("{s:s,s:s,s:b,s:o,s:s,s:s,s:{s:s},s:s,s:s}","title","","prompt","","enabled",0,
                    "schedule",taskSchedule(1),"projectId",pid,"threadMode","new_thread","workspaceStrategy","type","root",
                    "runtimeMode","approval-required","interactionMode","default");
        json_t *model=GET(GET(mobileById,str(a,"threadId")),"modelSelection");
        if(!model&&*thread&&!strcmp(str(a,"threadId"),thread))model=GET(conversationInfo,"modelSelection");
        if(!model)model=GET(tpFind(mobileProjects,pid),"defaultModelSelection");
        if(*str(model,"instanceId")&&*str(model,"model"))json_object_set(v,"modelSelection",model);
    }
    if(v)showPage(SCHEDULE_EDIT,v);
}
static void taskRows(Page *p){
    json_t *v=p->args,*s=GET(v,"schedule"),*w=GET(v,"workspaceStrategy"),*it;size_t i;
    int type=taskIndex(str(s,"type"),taskTypes,4),space=taskIndex(str(w,"type"),checkout,3);
    const char *pid=str(v,"projectId"),*tid=str(v,"threadId");
    if(p->kind==SCHEDULE_EDIT){
        rowName(p,*str(v,"id")?"Edit task":"New task","Review");
        option(AU_TITLE,0,"Title",*str(v,"title")?"Edit":"Add",str(v,"title"));
        option(AU_PROMPT,0,"Prompt",*str(v,"prompt")?"Edit":"Add",str(v,"prompt"));
        char timing[128];auTiming(s,timing,sizeof timing);
        option(AU_TRIGGER,0,"Trigger",taskLabels[type],type==3?"When an event arrives":timing);
        if(!type)option(AU_TIME,0,"Repeat every","Edit",timing);
        if(type==2)option(AU_TIME,0,"Run at","UTC",str(s,"runAt"));
        if(type==1)option(AU_TIME,0,"Time of day",str(s,"timeOfDay"),str(parentKind(SCHEDULES)->data,"timeZone"));
        if(type==3)action(AU_HOOK,"Webhook settings");
        option(AU_TARGET,0,"Run in",taskProject(v),taskDestinations[taskMode(v)]);
        option(AU_MODEL,0,"Model",orText(str(GET(v,"modelSelection"),"model"),"Choose"),str(GET(v,"modelSelection"),"instanceId"));
        option(AU_PERMISSIONS,0,"Permissions",tpLabels[runtimeIndex(v)],NULL);
        option(AU_INTERACT,0,"Interaction",!strcmp(str(v,"interactionMode"),"plan")?"Plan":"Default",NULL);
        option(AU_ACTIVE,0,"After saving",IS(v,"enabled")?"Enabled":"Paused",NULL);
        action(AU_SAVE,"Review task");
        if(type==1)for(int j=1;j<=7;j++)option(AU_DAY,j%7,auDays[j%7],auDay(s,j%7)?"On":"Off",NULL);
        action(AU_PROMPT_LINES,"Edit prompt by line");
    }else if(p->kind==TASK_TRIGGER){
        rowName(p,"Choose trigger","");
        const char *info[]={"Every few minutes or hours","Server time, choose weekdays","One future date in UTC","When an HTTP request arrives"};
        for(int j=0;j<4;j++)option(AU_SET_TRIGGER,j,taskLabels[j],j==type?"Current":"",info[j]);
    }else if(p->kind==TASK_TARGET){
        rowName(p,"Task destination","");
        option(AU_DEST,0,"Project",taskProject(v),NULL);
        option(AU_MODE,0,"Conversation",taskDestinations[taskMode(v)],NULL);
        if(*pid)option(AU_THREAD,0,"Bind to a thread","Choose",*tid?orText(str(GET(mobileById,tid),"title"),tid):"No thread selected");
        if(*tid)action(AU_UNBIND,"Clear thread binding");
        if(!*tid){
            option(AU_SPACE,0,"Workspace",checkoutLabel[space],NULL);
            if(space)option(AU_BASE,0,space==1?"Base branch":"Existing path","Edit",str(w,space==1?"baseRef":"worktreePath"));
            if(space==1)option(AU_REMOTE,0,"Use remote base",onOff(IS(w,"startFromOrigin")),NULL);
        }
        action(AU_KEEP,"Done");
    }else if(p->kind==TASK_PROJECT){
        rowName(p,"Choose project","");
        for(int j=0;j<nproj;j++)if(!projs[j].archived)
            option(AU_PROJECT,j,projs[j].title,!strcmp(pid,projs[j].id)?"Current":"",NULL);
    }else if(p->kind==TASK_THREADS){
        rowName(p,"Choose thread","");
        json_t *ids=json_array();json_object_set_new(pageState(p),"ids",ids);
        const char *id;
        json_object_foreach(mobileById,id,it){
            if(strcmp(str(it,"projectId"),pid)||*str(it,"archivedAt")||optionCount>=MAX_OPTIONS)continue;
            int k=(int)json_array_size(ids);json_array_append_new(ids,json_string(id));
            option(AU_BIND,k,orText(str(it,"title"),id),!strcmp(id,tid)?"Current":"",NULL);
        }
        if(!optionCount)for(int j=0;j<nproj;j++)if(!strcmp(pid,projs[j].id)){
            for(int k=0;k<projs[j].n;k++){
                Thr *t=&projs[j].t[k];json_array_append_new(ids,json_string(t->id));
                option(AU_BIND,k,t->title,!strcmp(t->id,tid)?"Current":"",NULL);
            }
        }
    }else if(p->kind==TASK_DELIVERIES){
        rowName(p,"Webhook deliveries","");
        EACH(GET(p->data,"deliveries"),i,it)
            option(AU_DELIVERY,i,str(it,"outcome"),str(it,"method"),str(it,"receivedAt"));
    }else if(p->kind==TASK_DELIVERY){
        rowName(p,"Delivery details","");
        action(AU_CONTENT,"Summary");option(AU_CONTENT,1,"Headers & query","View",NULL);
        option(AU_CONTENT,2,"Request body","View",NULL);option(AU_CONTENT,3,"Rendered prompt","View",NULL);
    }
}
static void taskText(Page *p){
    json_t *v=p->args,*s=GET(v,"schedule"),*w=GET(v,"workspaceStrategy");
    Option *o=selectedOption();int code=o?o->code:0;char timing[144];
    if(p->kind==TASK_DELIVERIES||p->kind==TASK_DELIVERY){
        json_t *d=p->kind==TASK_DELIVERY?GET(p->data,"delivery"):o?json_array_get(GET(p->data,"deliveries"),o->arg):NULL;
        if(!d){if(p->data)note("No recent deliveries",FADED);return;}
        note(str(d,"outcome"),EMPHASIS);pair(str(d,"method"),str(d,"receivedAt"));
        int part=code==AU_CONTENT?o->arg:0;
        if(part==1){
            pair("Query",str(d,"query"));const char *name;json_t *h;
            json_object_foreach(GET(d,"headers"),name,h)pair(name,json_string_value(h));
        }else if(part==2){
            if(IS(d,"bodyTruncated"))note("This is a partial body",FADED);
            note(orText(str(d,"body"),"Empty request"),CODE_LINE);
        }else if(part==3)note(orText(str(d,"renderedPrompt"),"No prompt generated"),PLAIN);
        else{
            pair("Type",str(d,"contentType"));countPair("Bytes",NUM(d,"bodyBytes"));
            pair("Signature",IS(d,"signatureVerified")?"Verified":"Not verified");
            if(IS(d,"pendingWindow"))note("Waiting for more events",FADED);
            note(str(d,"error"),REMOVED);
            size_t i;json_t *field;EACH(GET(d,"missingFields"),i,field)pair("Missing",json_string_value(field));
        }
        return;
    }
    if(p->kind==TASK_TRIGGER){
        if(!o)return;
        note(o->label,EMPHASIS);gap();note(o->sub,PLAIN);
        note("Changing the trigger resets its timing and webhook settings in this draft.",FADED);return;
    }
    note(orText(str(v,"title"),"New scheduled task"),EMPHASIS);
    if(code==AU_PROMPT||code==AU_PROMPT_LINES){gap();note(orText(str(v,"prompt"),"Add the instructions for each run."),PLAIN);return;}
    auTiming(s,timing,sizeof timing);pair(IS(v,"enabled")?"Enabled":"Paused",timing);
    pair("Project",taskProject(v));pair("Thread",orText(str(v,"threadId"),taskDestinations[taskMode(v)]));
    if(!*str(v,"threadId"))pair("Workspace",checkoutLabel[taskIndex(str(w,"type"),checkout,3)]);
    pair("Model",orText(str(GET(v,"modelSelection"),"model"),"Choose a model"));gap();
    if(p->kind==TASK_THREADS||p->kind==TASK_PROJECT)note(o?o->label:"Open a project to load its threads first.",EMPHASIS);
    else if(code==AU_MODE||code==AU_UNBIND||code==AU_THREAD)
        note("A thread can keep its conversation or start a fresh provider session each run. Clearing the binding leaves its history intact.",FADED);
    else if(code==AU_PERMISSIONS&&runtimeIndex(v)==3)note("Full access allows unattended actions on this machine.",REMOVED);
    else if(code==AU_ACTIVE||code==AU_SAVE)note(IS(v,"enabled")?"Saving enables automatic runs on the host.":"The task will stay paused until enabled.",FADED);
    else if(code==AU_TIME||code==AU_DAY)note(!strcmp(str(s,"type"),"once")?"Use a future date in UTC.":"The host clock sets the run time. Scroll down to choose weekdays.",FADED);
    else if(o)note(o->sub,PLAIN);
}
static void taskUnbind(json_t *v){
    json_object_del(v,"threadId");putFlag(v,"unbindThread",true);
}
static void taskPick(Page *p,int code,int arg,int delta){
    json_t *v=p->args,*s=GET(v,"schedule"),*w=GET(v,"workspaceStrategy"),*d;
    const char *id=str(v,"id"),*pid=str(v,"projectId");
    int step=delta?delta:1;
    switch(code){
    case AU_NEW:newTask(NULL);break;
    case AU_CLONE:newTask(v);break;
    case AU_TARGET:showPage(TASK_TARGET,json_incref(v));break;
    case AU_TRIGGER:showPage(TASK_TRIGGER,json_incref(v));break;
    case AU_SET_TRIGGER:
        if(strcmp(taskTypes[arg],str(s,"type"))){
            json_object_set_new(v,"schedule",taskSchedule(arg));
            json_object_del(v,"webhook");
            putFlag(v,"enabled",false);
        }
        previousPage();break;
    case AU_ACTIVE:
        if(!IS(v,"enabled")&&*str(v,"blockedByPolicy")){strcpy(status,"This task is blocked by host policy");return;}
        putFlag(v,"enabled",!IS(v,"enabled"));break;
    case AU_MODEL:tpCatalog(p,NULL,TP_MODEL);break;
    case AU_PERMISSIONS:{
        int j=runtimeIndex(v);
        for(int k=0;k<4;k++){
            j=(j+step+4)%4;
            if(!GET(v,"runtimeModes")||inList(GET(v,"runtimeModes"),tpModes[j])){putString(v,"runtimeMode",tpModes[j]);break;}
        }
        break;
    }
    case AU_INTERACT:putString(v,"interactionMode",!strcmp(str(v,"interactionMode"),"plan")?"default":"plan");break;
    case AU_DEST:showPage(TASK_PROJECT,json_incref(v));break;
    case AU_PROJECT:
        if(arg<0||arg>=nproj)return;
        if(strcmp(projs[arg].id,pid)){
            taskUnbind(v);putString(v,"projectId",projs[arg].id);
            json_object_set_new(v,"workspaceStrategy",json_pack("{s:s}","type","root"));
        }
        previousPage();break;
    case AU_THREAD:showPage(TASK_THREADS,json_incref(v));break;
    case AU_BIND:{
        const char *tid=json_string_value(json_array_get(GET(p->local,"ids"),arg));
        if(!tid||!*tid)return;
        putString(v,"threadId",tid);json_object_del(v,"unbindThread");
        if(!taskMode(v))putString(v,"threadMode","continue");
        previousPage();break;
    }
    case AU_UNBIND:taskUnbind(v);break;
    case AU_MODE:{
        int j=(taskMode(v)+step+3)%3;
        if(!j)taskUnbind(v);
        putString(v,"threadMode",taskModes[j]);break;
    }
    case AU_SPACE:{
        int j=(taskIndex(str(w,"type"),checkout,3)+step+3)%3;
        json_object_set_new(v,"workspaceStrategy",json_pack("{s:s}","type",checkout[j]));break;
    }
    case AU_BASE:{
        bool base=!strcmp(str(w,"type"),"worktree");
        const char *key=base?"baseRef":"worktreePath";
        if(singleEntry(base?"Source branch or ref":"Existing worktree path",str(w,key),1024))putString(w,key,entry);
        break;
    }
    case AU_REMOTE:putFlag(w,"startFromOrigin",!IS(w,"startFromOrigin"));break;
    case AU_KEEP:previousPage();break;
    case AU_HOOK:showPage(TASK_HOOK,json_incref(v));break;
    case AU_ADDRESS:showCode(str(GET(v,"webhook"),"url"),"Private webhook","");break;
    case AU_RUN_NOW:case AU_DELETE:case AU_ROTATE:{
        const char *tag=code==AU_RUN_NOW?"scheduledTasks.runNow":code==AU_DELETE?"scheduledTasks.delete":"scheduledTasks.rotateWebhookToken";
        const char *verb=code==AU_RUN_NOW?"Run task now":code==AU_DELETE?"Delete task":"Replace webhook URL";
        const char *warn=code==AU_RUN_NOW?"Start a real run now on the host.":code==AU_DELETE?"Permanently remove this task and its schedule.":"Existing webhook callers will stop working.";
        size_t cap=strlen(str(v,"prompt"))+strlen(str(v,"title"))+1024;
        char *review=malloc(cap);if(!review)return;
        snprintf(review,cap,"%s\n%s\n%.160s / %.120s\n%.64s\n\n%s",str(v,"title"),warn,taskProject(v),
                 orText(str(v,"threadId"),taskDestinations[taskMode(v)]),str(v,"runtimeMode"),code==AU_RUN_NOW?str(v,"prompt"):"");
        if(*id)confirmWrite(tag,json_pack("{s:s}","id",id),verb,hosts[current].name,review,false);
        free(review);break;
    }
    case AU_DELIVERIES:
        fetchPage(TASK_DELIVERIES,"scheduledTasks.listWebhookDeliveries",json_pack("{s:s,s:b}","id",id,"acceptAnyOutcome",1));break;
    case AU_DELIVERY:
        d=json_array_get(GET(p->data,"deliveries"),arg);
        if(*str(d,"id"))fetchPage(TASK_DELIVERY,"scheduledTasks.getWebhookDelivery",
            json_pack("{s:s,s:s,s:b}","id",id,"deliveryId",str(d,"id"),"acceptAnyOutcome",1));break;
    case AU_CONTENT:p->scroll=0;break;
    case AU_GO_THREAD:{
        char threadId[THREAD_CAP],projectId[96],name[128];
        COPY(threadId,str(v,"threadId"));COPY(projectId,pid);COPY(name,orText(str(GET(mobileById,threadId),"title"),str(v,"title")));
        if(*threadId&&*projectId)openCreated(projectId,threadId,name);
        break;
    }
    case AU_PROMPT_LINES:{
        json_t *body=GET(v,"prompt");
        if(json_string_length(body)>EDIT_BYTES){strcpy(status,"This prompt exceeds 256 KiB");break;}
        tpShow(FILE_EDITOR,0,json_pack("{s:s,s:b}","relativePath","Task prompt","taskPrompt",1),
            json_pack("{s:O,s:O,s:[]}","original",body,"contents",body,"changes"));break;
    }
    }
}
static void auSaveTask(json_t *v){
    Page *original=parentKind(TASK_INFO);
    bool create=!*str(v,"id");
    if(!create&&(!original||strcmp(str(v,"id"),str(original->args,"id"))))return;
    if(!create&&json_equal(v,original->args)){strcpy(status,"No changes to save");return;}
    if(!auNonblank(str(v,"title"))||!auNonblank(str(v,"prompt"))){strcpy(status,"Add a title and prompt");return;}
    json_t *model=GET(v,"modelSelection"),*s=GET(v,"schedule"),*w=GET(v,"workspaceStrategy");
    if(!*str(v,"projectId")){strcpy(status,"Choose a project under Run in");return;}
    if(!*str(model,"model")||!*str(model,"instanceId")){strcpy(status,"Choose a model");return;}
    if(GET(v,"runtimeModes")&&!inList(GET(v,"runtimeModes"),str(v,"runtimeMode"))){strcpy(status,"Choose supported permissions");return;}
    if(!strcmp(str(s,"type"),"interval")&&json_integer_value(GET(s,"everyMs"))<60000){strcpy(status,"Set an interval of at least one minute");return;}
    if(!strcmp(str(s,"type"),"once")&&stamp(str(s,"runAt"))<=time(NULL)){strcpy(status,"Choose a future run time");return;}
    json_t *sig=GET(s,"signature"),*webhook=GET(v,"webhook");
    if(json_is_object(sig)&&(!*str(sig,"header")||(!*str(sig,"secret")&&!IS(webhook,"hasSecret")))){
        strcpy(status,"A signature needs a header and secret");return;
    }
    int space=taskIndex(str(w,"type"),checkout,3);
    const char *path=str(w,space==1?"baseRef":"worktreePath");
    if(space&&!*path){strcpy(status,"Choose a workspace branch or path");return;}
    const char *keys[]={"title","prompt","enabled","schedule","projectId","workspaceStrategy",
                        "modelSelection","runtimeMode","interactionMode",NULL};
    json_t *input=json_object();
    for(int i=0;keys[i];i++)if(json_object_set(input,keys[i],GET(v,keys[i]))){
        json_decref(input);strcpy(status,"Incomplete task. Refresh the list");return;
    }
    sourceId(input,"commandId");
    if(!create){putFlag(input,"requireExisting",true);putString(input,"id",str(v,"id"));}
    if(*str(v,"threadMode"))putString(input,"threadMode",str(v,"threadMode"));
    if(*str(v,"threadId"))putString(input,"threadId",str(v,"threadId"));
    else if(!create&&IS(v,"unbindThread"))putFlag(input,"unbindThread",true);
    char timing[128];auTiming(s,timing,sizeof timing);
    const char *hook=!strcmp(str(s,"type"),"webhook")?
        (json_is_object(sig)?"Signed webhook. Keep the URL private.\n":"Anyone with the webhook URL can send events.\n"):"";
    size_t size=strlen(str(v,"title"))+strlen(str(v,"prompt"))+strlen(path)+strlen(str(model,"model"))+
                strlen(taskProject(v))+strlen(str(v,"threadId"))+1024;
    char *preview=malloc(size);
    if(!preview){json_decref(input);return;}
    snprintf(preview,size,"%s\n%s   %s\n%s%s  /  %s\n%s\n%s  %s\n%s   /   %.60s  /  %.60s\n%s\n%s",
             str(v,"title"),IS(v,"enabled")?"Enabled":"Paused",timing,hook,taskProject(v),taskDestinations[taskMode(v)],
             str(v,"threadId"),checkoutLabel[space],space?path:"",str(model,"model"),str(v,"runtimeMode"),str(v,"interactionMode"),
             runtimeIndex(v)==3?"Full access allows unattended actions.\n":"",str(v,"prompt"));
    confirmWrite("scheduledTasks.upsert",input,create?"Create task":"Save changes",hosts[current].name,preview,false);free(preview);
}
