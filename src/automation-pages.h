/* Snapshot reads use the foreground WS receiver. Keep local drafts separate
   from the last server snapshot and never serialize a whole task as input. */
enum {
    AU_RUN=1,AU_TASK,AU_ASK,AU_STEP,AU_REASON,AU_CLEAR,AU_CHOICE,AU_RESUME,AU_CANCEL,
    AU_ENABLE,AU_EDIT,AU_TITLE,AU_PROMPT,AU_TIME,AU_DAY,AU_SAVE,AU_NEXT,AU_PREV,AU_SUMMARY
};
static void automationPageOpen(int kind,json_t *context){
    (void)context; /* Both subscriptions are environment-wide. */
    fetchPage(kind,kind==WORKFLOWS?"workflows.subscribe":"scheduledTasks.subscribe",json_object());
}
static const char *auTitle(json_t *v){
    return *str(v,"title")?str(v,"title"):str(v,"workflow");
}
static const char *auQuestionTitle(json_t *q){
    const char *s=str(GET(q,"request"),"title");
    return *s?s:str(q,"name");
}
static json_t *auQuestions(Page *p){
    json_t *qs=GET(p->data,"questions");
    Page *list=parentKind(WORKFLOWS);
    return qs||!list?qs:GET(list->data,"questions");
}
static json_t *auChoiceDetail(json_t *req,const char *choice){
    size_t i;json_t *v;
    EACH(GET(req,"choiceDetails"),i,v)if(!strcmp(str(v,"value"),choice))return v;
    return NULL;
}
static const char *const auDays[]={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
static bool auDay(json_t *s,int day){
    json_t *days=GET(s,"weekdays"),*v;size_t i;
    if(!days)return true;
    EACH(days,i,v)if(json_integer_value(v)==day)return true;
    return false;
}
static void auTiming(json_t *s,char *buf,size_t cap){
    const char *type=str(s,"type");
    if(!strcmp(type,"interval")){
        long long ms=json_integer_value(GET(s,"everyMs"));
        if(ms%60000)snprintf(buf,cap,"Every %lld ms",ms);
        else snprintf(buf,cap,"Every %lld min",ms/60000);
    }else if(!strcmp(type,"fixed_time")){
        char days[32]="";
        for(int i=0;i<7;i++)if(auDay(s,i)){strcat(days," ");strcat(days,auDays[i]);}
        snprintf(buf,cap,"%s%s",str(s,"timeOfDay"),days);
    }else if(!strcmp(type,"once"))snprintf(buf,cap,"Once %s",str(s,"runAt"));
    else snprintf(buf,cap,"%s",type);
}
static void auListRows(Page *p){
    bool runs=p->kind==WORKFLOWS;
    json_t *items=GET(p->data,runs?"runs":"tasks");
    int n=(int)json_array_size(items),limit=MAX_OPTIONS-2;
    if(p->index>=n)p->index=0;
    rowName(p,runs?"Workflow runs":"Scheduled tasks","");
    if(p->index)action(AU_PREV,"Previous page");
    for(int i=p->index;i<n&&i<p->index+limit;i++){
        json_t *v=json_array_get(items,i);
        char sub[140];
        if(runs){
            json_t *pr=GET(v,"progress");
            snprintf(sub,sizeof sub,"%d done / %d failed   %s",NUM(pr,"done"),NUM(pr,"failed"),
                     *str(v,"detail")?str(v,"detail"):str(GET(pr,"step"),"name"));
        }else auTiming(GET(v,"schedule"),sub,sizeof sub);
        option(runs?AU_RUN:AU_TASK,i,auTitle(v),runs?str(v,"status"):
               *str(v,"blockedByPolicy")?"Blocked":IS(v,"enabled")?"Enabled":"Paused",sub);
    }
    if(n>p->index+limit)action(AU_NEXT,"Next page");
}
static void automationPageRows(Page *p){
    json_t *v=p->args,*s=GET(v,"schedule"),*run=GET(p->data,"run"),*item;
    const char *type=str(s,"type"),*state=str(run,"status");
    size_t i;
    switch(p->kind){
    case SCHEDULES:case WORKFLOWS:auListRows(p);break;
    case WORKFLOW_INFO:{
        rowName(p,"Workflow run","");
        if(!run||strcmp(str(run,"runId"),str(v,"runId")))break;
        action(AU_SUMMARY,"Run overview");
        if(!*str(run,"endedAt")&&(!strcmp(state,"waiting")||!strcmp(state,"paused")||!strcmp(state,"running"))){
            EACH(auQuestions(p),i,item)if(!strcmp(str(item,"runId"),str(run,"runId")))
                option(AU_ASK,i,auQuestionTitle(item),"Answer",str(item,"name"));
            if(!strcmp(state,"paused")&&!IS(run,"retired"))action(AU_RESUME,"Resume run");
            action(AU_CANCEL,"Cancel run");
        }
        EACH(GET(p->data,"children"),i,item)option(AU_RUN,i,auTitle(item),str(item,"status"),"Child run");
        json_t *steps=GET(p->data,"steps");
        int n=(int)json_array_size(steps),room=MAX_OPTIONS-optionCount-2;
        if(room<=0)break;
        if(p->index>=n)p->index=0;
        if(p->index)action(AU_PREV,"Previous steps");
        p->mode=room;
        for(int j=p->index;j<n&&j<p->index+room;j++){
            item=json_array_get(steps,j);
            option(AU_STEP,j,str(item,"name"),str(item,"status"),str(item,"kind"));
        }
        if(n>p->index+room)action(AU_NEXT,"More steps");
        break;
    }
    case FLOW_QUESTION:{
        rowName(p,"Answer question","");
        json_t *req=GET(v,"request");
        option(AU_REASON,0,"Reason",*str(v,"reason")?"Edit":"Add",str(v,"reason"));
        if(*str(v,"reason"))action(AU_CLEAR,"Clear reason");
        EACH(GET(req,"choices"),i,item)if(json_is_string(item)){
            const char *choice=json_string_value(item);
            json_t *d=auChoiceDetail(req,choice);
            option(AU_CHOICE,i,choice,IS(d,"requireReason")?"Reason needed":"",str(d,"description"));
        }
        break;
    }
    case TASK_INFO:
        rowName(p,"Scheduled task","");
        if(!*str(v,"id"))break;
        if(IS(v,"enabled")||!*str(v,"blockedByPolicy"))action(AU_ENABLE,IS(v,"enabled")?"Pause task":"Enable task");
        action(AU_EDIT,"Edit task");
        break;
    case SCHEDULE_EDIT:{
        rowName(p,"Edit task","");
        option(AU_TITLE,0,"Title","Edit",str(v,"title"));
        option(AU_PROMPT,0,"Prompt","Edit",str(v,"prompt"));
        char timing[128];auTiming(s,timing,sizeof timing);
        if(!strcmp(type,"interval"))option(AU_TIME,0,"Interval","Edit",timing);
        if(!strcmp(type,"once"))option(AU_TIME,0,"Run at","Edit",timing);
        if(!strcmp(type,"fixed_time")){
            option(AU_TIME,0,"Time of day",str(s,"timeOfDay"),timing);
            for(int j=0;j<7;j++)option(AU_DAY,j,auDays[j],auDay(s,j)?"On":"Off",NULL);
        }
        action(AU_SAVE,"Review changes");
        break;
    }
    }
}
static void auResult(json_t *v){
    json_t *result=GET(v,"result");
    if(!result||json_is_null(result))return;
    gap();note("Result",EMPHASIS);
    if(json_is_string(result))note(json_string_value(result),PLAIN);
    else{
        char *text=json_dumps(result,JSON_INDENT(2)|JSON_ENCODE_ANY);
        if(text){note(text,PLAIN);free(text);}
    }
}
static void auTaskText(json_t *v){
    char timing[128];auTiming(GET(v,"schedule"),timing,sizeof timing);
    Page *list=parentKind(SCHEDULES);
    note(str(v,"title"),EMPHASIS);note(str(v,"blockedByPolicy"),REMOVED);
    pair(IS(v,"enabled")?"Enabled":"Paused",timing);
    if(list)pair("Server zone",str(list->data,"timeZone"));
    gap();note(str(v,"prompt"),PLAIN);gap();
    pair("Next",str(v,"nextRunAt"));pair("Last",str(v,"lastRunAt"));pair("Status",str(v,"lastRunStatus"));
    countPair("Runs",NUM(v,"runCount"));note(str(v,"lastRunError"),REMOVED);
    pair("Project",str(v,"projectId"));pair("Thread",str(v,"threadId"));pair("Mode",str(v,"threadMode"));
    pair("Model",str(GET(v,"modelSelection"),"model"));pair("Runtime",str(v,"runtimeMode"));
    pair("Interaction",str(v,"interactionMode"));pair("Task",str(v,"id"));
}
static void automationPageText(Page *p){
    Option *o=sel>=0&&sel<optionCount?&options[sel]:NULL;
    json_t *v=p->args;
    if(p->kind==SCHEDULES||p->kind==WORKFLOWS){
        if(!p->data)return;
        if(!o){note(p->kind==SCHEDULES?"No scheduled tasks":"No workflow runs",FADED);return;}
        if(o->code==AU_TASK){auTaskText(json_array_get(GET(p->data,"tasks"),o->arg));return;}
        if(o->code!=AU_RUN){note(o->label,FADED);return;}
        v=json_array_get(GET(p->data,"runs"),o->arg);
    }else if(p->kind==TASK_INFO||p->kind==SCHEDULE_EDIT){auTaskText(v);return;}
    else if(p->kind==FLOW_QUESTION||(o&&o->code==AU_ASK)){
        if(p->kind!=FLOW_QUESTION)v=json_array_get(auQuestions(p),o->arg);
        json_t *req=GET(v,"request"),*link;size_t i;
        note(auQuestionTitle(v),EMPHASIS);note(str(GET(req,"data"),"body"),PLAIN);
        pair("Asked",str(v,"askedAt"));
        EACH(GET(req,"links"),i,link)pair(str(link,"label"),str(link,"url"));
        if(o&&o->code==AU_CHOICE){
            const char *c=json_string_value(json_array_get(GET(req,"choices"),o->arg));
            if(c){gap();note(c,EMPHASIS);note(str(auChoiceDetail(req,c),"description"),PLAIN);}
        }
        pair("Reason",str(v,"reason"));return;
    }else if(o&&o->code==AU_STEP){
        v=json_array_get(GET(p->data,"steps"),o->arg);
        note(str(v,"name"),EMPHASIS);pair(str(v,"kind"),str(v,"status"));countPair("Attempts",NUM(v,"attempts"));
        if(GET(v,"ahead"))countPair("Ahead",NUM(v,"ahead"));
        note(str(v,"detail"),PLAIN);pair("Thread",str(v,"threadId"));note(str(v,"said"),PLAIN);
        pair("Started",str(v,"startedAt"));pair("Ended",str(v,"endedAt"));auResult(v);return;
    }else v=o&&o->code==AU_RUN?json_array_get(GET(p->data,"children"),o->arg):GET(p->data,"run");
    if(!v){if(p->data)note("Run unavailable",FADED);return;}
    note(auTitle(v),EMPHASIS);pair("Workflow",str(v,"workflow"));pair("State",str(v,"status"));
    note(str(v,"detail"),PLAIN);pair("Subject",str(GET(v,"subject"),"title"));
    if(IS(v,"retired"))note("This workflow version is unavailable.",REMOVED);
    pair("Resumes",str(v,"resumesAt"));pair("Started",str(v,"startedAt"));pair("Updated",str(v,"updatedAt"));
    pair("Ended",str(v,"endedAt"));pair("Run",str(v,"runId"));auResult(v);
}
static bool auNonblank(const char *text){return text[strspn(text," \t\r\n")]!=0;}
static void auEditTime(json_t *s){
    const char *type=str(s,"type");
    if(!strcmp(type,"interval")){
        char initial[32];long long ms=json_integer_value(GET(s,"everyMs"));
        snprintf(initial,sizeof initial,"%lld",ms/60000);
        if(!keyboard("Interval in whole minutes",ms%60000?"":initial))return;
        if(strlen(entry)>11||strspn(entry,"0123456789")!=strlen(entry)||atoll(entry)<1){
            strcpy(status,"Enter at least one minute");return;
        }
        json_object_set_new(s,"everyMs",json_integer(atoll(entry)*60000));
    }else if(!strcmp(type,"fixed_time")){
        if(!keyboard("Server time HH:MM",str(s,"timeOfDay")))return;
        if(strlen(entry)!=5||entry[2]!=':'||strspn(entry,"0123456789")!=2||
           strspn(entry+3,"0123456789")!=2||atoi(entry)>23||atoi(entry+3)>59){
            strcpy(status,"Use 24-hour time HH:MM");return;
        }
        putString(s,"timeOfDay",entry);
    }else if(!strcmp(type,"once")&&keyboard("ISO time with zone, e.g. 2030-01-15T12:00Z",str(s,"runAt")))
        putString(s,"runAt",entry);
}
static void auSaveTask(json_t *v){
    Page *original=parentKind(TASK_INFO);
    if(!original||!*str(v,"id")||strcmp(str(v,"id"),str(original->args,"id")))return;
    if(json_equal(v,original->args)){strcpy(status,"No changes to save");return;}
    const char *keys[]={"id","title","prompt","enabled","schedule","projectId","workspaceStrategy",
                        "modelSelection","runtimeMode","interactionMode",NULL};
    json_t *input=json_pack("{s:b}","requireExisting",1);
    for(int i=0;keys[i];i++)if(json_object_set(input,keys[i],GET(v,keys[i]))){
        json_decref(input);strcpy(status,"Incomplete task. Refresh the list");return;
    }
    char timing[128];auTiming(GET(v,"schedule"),timing,sizeof timing);
    size_t size=strlen(str(v,"title"))+strlen(str(v,"prompt"))+sizeof timing+64;
    char *preview=malloc(size);
    if(!preview){json_decref(input);return;}
    snprintf(preview,size,"%s\n%s   %s\n\n%s",str(v,"title"),IS(v,"enabled")?"Enabled":"Paused",timing,str(v,"prompt"));
    confirmWrite("scheduledTasks.upsert",input,"Save changes",str(v,"id"),preview,false);free(preview);
}
static void automationPagePick(Page *p,int code,int arg,int delta){
    json_t *v=p->args,*s=GET(v,"schedule"),*run=GET(p->data,"run");
    const char *id=str(v,"id"),*rid=str(v,"runId");
    if(delta&&code!=AU_DAY)return;
    switch(code){
    case AU_PREV:case AU_NEXT:{
        int span=p->kind==WORKFLOW_INFO?p->mode:MAX_OPTIONS-2;
        p->index+=code==AU_NEXT?span:-span;
        if(p->index<0)p->index=0;
        sel=listY=p->scroll=0;break;
    }
    case AU_RUN:{
        json_t *r=json_array_get(GET(p->data,p->kind==WORKFLOWS?"runs":"children"),arg);
        if(*str(r,"runId"))fetchPage(WORKFLOW_INFO,"workflows.get",json_pack("{s:s}","runId",str(r,"runId")));
        break;
    }
    case AU_TASK:showPage(TASK_INFO,json_incref(json_array_get(GET(p->data,"tasks"),arg)));break;
    case AU_ASK:showPage(FLOW_QUESTION,json_deep_copy(json_array_get(auQuestions(p),arg)));break;
    case AU_REASON:
        if(keyboard("Reason for this answer",str(v,"reason"))&&auNonblank(entry))putString(v,"reason",entry);
        break;
    case AU_CLEAR:json_object_del(v,"reason");sel=0;break;
    case AU_CHOICE:{
        json_t *req=GET(v,"request");
        const char *choice=json_string_value(json_array_get(GET(req,"choices"),arg));
        if(!choice||!*rid||!*str(v,"name"))return;
        if(IS(auChoiceDetail(req,choice),"requireReason")&&!auNonblank(str(v,"reason"))){
            if(!keyboard("Reason required","")||!auNonblank(entry))return;
            putString(v,"reason",entry);
        }
        json_t *input=json_pack("{s:s,s:s,s:s}","runId",rid,"name",str(v,"name"),"choice",choice);
        if(*str(v,"reason"))putString(input,"reason",str(v,"reason"));
        char *preview=json_dumps(input,JSON_INDENT(2));
        if(preview)confirmWrite("workflows.answer",input,"Send answer",auQuestionTitle(v),preview,false);
        else json_decref(input);
        free(preview);break;
    }
    case AU_RESUME:case AU_CANCEL:
        if(*rid&&run)confirmWrite(code==AU_CANCEL?"workflows.cancel":"workflows.resume",json_incref(v),
            code==AU_CANCEL?"Cancel run":"Resume run",rid,auTitle(run),false);
        break;
    case AU_ENABLE:
        if(*id)confirmWrite("scheduledTasks.setEnabled",json_pack("{s:s,s:b}","id",id,"enabled",!IS(v,"enabled")),
            IS(v,"enabled")?"Pause task":"Enable task",id,str(v,"title"),false);
        break;
    case AU_EDIT:showPage(SCHEDULE_EDIT,json_deep_copy(v));break;
    case AU_TITLE:case AU_PROMPT:{
        const char *key=code==AU_TITLE?"title":"prompt",*old=str(v,key);
        size_t chars=0;for(const unsigned char *c=(const unsigned char *)old;*c;c++)if((*c&192)!=128)chars++;
        if(chars>512){strcpy(status,"Too long for keyboard. Original preserved");return;}
        if(keyboard(code==AU_TITLE?"Task title":"Task prompt",old)&&auNonblank(entry))putString(v,key,entry);
        break;
    }
    case AU_TIME:auEditTime(s);break;
    case AU_DAY:{
        json_t *days=json_array();
        for(int i=0;i<7;i++)if(auDay(s,i)!=(i==arg))json_array_append_new(days,json_integer(i));
        if(!json_array_size(days)){json_decref(days);strcpy(status,"Select at least one weekday");return;}
        json_object_set_new(s,"weekdays",days);break;
    }
    case AU_SAVE:auSaveTask(v);break;
    case AU_STEP:case AU_SUMMARY:{
        json_t *item=code==AU_STEP?json_array_get(GET(p->data,"steps"),arg):run;
        json_t *result=GET(item,"result");
        if(!result||json_is_null(result)){p->scroll=0;break;}
        char *body=json_is_string(result)?NULL:json_dumps(result,JSON_INDENT(2)|JSON_ENCODE_ANY);
        const char *text=body?body:json_string_value(result);
        if(text)showPage(RESULT,json_pack("{s:s,s:s}","title",code==AU_STEP?str(item,"name"):auTitle(item),"body",text));
        free(body);break;
    }
    }
}
static void automationPageSaved(const Remote *r){
    int kind=!strncmp(r->tag,"workflows.",10)?WORKFLOWS:SCHEDULES;
    Page *list=parentKind(kind);
    if(!list){previousPage();return;}
    while(currentPage()!=list)popPage();
    sel=list->selection;listY=list->y;list->scroll=0;
    reloadPage();
}
