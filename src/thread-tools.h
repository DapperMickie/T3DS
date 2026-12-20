/* Keep work management separate from the compact activity line. Use the
   selected thread, even when the top screen still shows another chat. */
enum {
    WK_GOAL=1100,WK_HANDOFF,WK_SIDE,WK_PARENT,WK_AGENT,WK_CHILD,WK_BG,WK_GUEST,WK_MOVE,
    WK_PAUSE,WK_RESUME,WK_CLEAR,WK_EDIT,WK_GO,WK_RETURN,WK_OPEN,WK_STOP,WK_SEND,
    WK_REVIEW,WK_DEST,WK_CANCEL,WK_ADOPT,WK_UP,WK_DOWN,WK_MOVE_TOP,WK_GROUP,WK_TAG,
    WK_UNGROUP,WK_ASSIGN,WK_MEMBER,WK_ADJUST,WK_EXACT,WK_SHARE,WK_QR,WK_CLOSE,WK_MSG,
    WK_ACCEPT,WK_DISMISS,WK_REFRESH,WK_FORWARD,WK_NEW_GROUP,WK_AUTOCLOSE
};
static bool showCode(const char *url,const char *label,const char *code);
static bool workScreen(Page *p){return p->kind>=WORK_HUB&&p->kind<=WORK_SHARE_LINK;}
static const char *workTitle(void){
    Page *hub=parentKind(WORK_HUB);
    if(hub){
        const char *name=str(GET(hub->data,"thread"),"title");
        if(*name)return name;
        name=str(GET(mobileById,str(hub->args,"threadId")),"title");
        if(*name)return name;
    }
    Page *ctx=parentKind(CONTEXT);
    return ctx?str(ctx->args,"title"):title;
}
static json_t *workDetails(void){
    Page *hub=parentKind(WORK_HUB);
    return hub?hub->data:NULL;
}
static json_t *workThread(void){return GET(workDetails(),"thread");}
static const char *workId(void){
    Page *hub=parentKind(WORK_HUB);return hub?str(hub->args,"threadId"):"";
}
static json_t *workField(const char *key){
    json_t *v=GET(workThread(),key);
    if(v&&!json_is_null(v))return v;
    json_t *providers=GET(workDetails(),"providerThreads");
    for(int i=(int)json_array_size(providers)-1;i>=0;i--){
        v=GET(json_array_get(providers,i),key);
        if(v&&!json_is_null(v))return v;
    }
    return GET(GET(mobileById,workId()),key);
}
static void openWorkHub(json_t *a){
    const char *tid=str(a,"threadId");
    if(!*tid)return;
    fetchPage(WORK_HUB,"orchestration.getThreadProjection",json_pack("{s:s,s:[s,s]}",
              "threadId",tid,"fields","subagents","providerThreads"));
}
static void openRelated(const char *id,const char *label,const char *pid){
    if(!id||!*id||strlen(id)>=THREAD_CAP){strcpy(status,"No local thread to open");return;}
    Inbox row={0};json_t *held=GET(mobileById,id);
    if(json_is_object(held)){readThread(&row.th,held);COPY(row.pid,str(held,"projectId"));}
    else{COPY(row.th.id,id);COPY(row.th.title,orText(label,"Linked thread"));COPY(row.pid,pid);}
    leaveOverlay();
    if(tab>STATUS_TAB)chooseTab(PROJECT_TAB);
    openInbox(&row);
    /* Focus an existing row if the thread is visible. Side chats have no
       permanent sidebar row. Their reply menu keeps a route to the parent. */
    for(int j=0;j<nrows;j++)if((rowv[j].kind==R_INBOX||rowv[j].kind==R_THREAD)&&
         !strcmp(sidebarRowId(rowv[j]),row.th.id)){sel=j;ensureVisible();break;}
}
static void openSnooze(json_t *a){
    showPage(WORK_SNOOZE,json_copy(a));
    Page *p=currentPage();if(p->kind!=WORK_SNOOZE)return;
    putInt(pageState(p),"minutes",90);renderPage();
}
static time_t wakeTime(Page *p){
    json_t *v=pageState(p);
    time_t exact=(time_t)json_integer_value(GET(v,"until"));
    return exact?exact:time(NULL)+60*(time_t)NUM(v,"minutes");
}
static bool parseWake(const char *s,time_t *when){
    if(strlen(s)!=16||s[10]!=' ')return false;
    char date[32],check[32];snprintf(date,sizeof date,"%.10sT%.5s:00Z",s,s+11);
    time_t target=stamp(date);
    if(target<=time(NULL))return false;
    dateLabel(check,sizeof check,target,"%Y-%m-%d %H:%M");
    if(strcmp(check,s))return false;
    *when=target;return true;
}
static void snoozePick(Page *p,int code,int arg,int delta){
    json_t *v=pageState(p);char label[36];
    if(code==WK_ADJUST){
        int value=NUM(v,"minutes")+(delta?delta:1)*arg;
        putInt(v,"minutes",minInt(525600,maxInt(1,value)));json_object_del(v,"until");
    }else if(code==WK_EXACT){
        dateLabel(label,sizeof label,wakeTime(p),"%Y-%m-%d %H:%M");
        if(!keyboard("UTC date and time (YYYY-MM-DD HH:MM)",label))return;
        time_t until=0;
        if(!parseWake(entry,&until)){strcpy(status,"Choose a valid future time in UTC");return;}
        json_object_set_new(v,"until",json_integer(until));sel=4;
    }else if(code==WK_REVIEW||code==-1){
        time_t until=wakeTime(p);
        if(until<=time(NULL)){strcpy(status,"Choose a future time");return;}
        dateLabel(label,sizeof label,until,"%Y-%m-%dT%H:%M:%S.000Z");
        json_t *args=json_pack("{s:s,s:s,s:s}","action","snooze","threadId",str(p->args,"threadId"),"snoozedUntil",label);
        dateLabel(label,sizeof label,until,"%a %d %b %Y   %H:%M UTC");
        confirmWrite("t3_thread_organize",args,"Snooze thread",workTitle(),label,true);
    }
}
static json_t *workRow(Page *p){return GET(mobileById,str(p->args,"threadId"));}
static void openArrangement(json_t *a){
    if(!sidebar.valid||!json_is_object(GET(mobileById,str(a,"threadId")))){
        strcpy(status,"Connect a live session to arrange");return;
    }
    showPage(WORK_ARRANGE,json_copy(a));
}
static void reorderThread(Page *p,int move){
    json_t *row=workRow(p);
    if(!row||NUM(row,"group")!=0){strcpy(status,"Choose an active or pinned thread");return;}
    size_t i,n=0;json_t *e;
    json_t **rows=calloc(json_array_size(mobileThreads)+1,sizeof *rows);
    if(!rows){strcpy(status,"Not enough memory");return;}
    EACH(mobileThreads,i,e)if(!NUM(e,"group")&&IS(row,"pinned")==IS(e,"pinned"))rows[n++]=e;
    qsort(rows,n,sizeof *rows,inboxOrder);
    int index=0;
    while(index<(int)n&&rows[index]!=row)index++;
    int dest=move?index+move:0;
    if(index>=(int)n||dest<0||dest>=(int)n||dest==index){
        free(rows);strcpy(status,"Already at the end of this group");return;
    }
    memmove(rows+index,rows+index+1,(n-index-1)*sizeof *rows);
    json_t *prev=dest?rows[dest-1]:NULL,*next=dest+1<(int)n?rows[dest]:NULL;
    char key[ORDER_CAP],info[260];free(rows);
    if((prev&&!*rowOrderKey(prev))||(next&&!*rowOrderKey(next))||
       !placeBetween(key,prev?rowOrderKey(prev):"",next?rowOrderKey(next):"")){
        strcpy(status,"Order changed. Refresh and retry");return;
    }
    json_t *cmd=tpCommand(p,IS(row,"pinned")?"thread.pin.reorder":"thread.active.reorder");
    putString(cmd,"orderKey",key);
    snprintf(info,sizeof info,"%s %d of %u\n%s %s",IS(row,"pinned")?"Pinned":"Active",dest+1,(unsigned)n,
        next?"Before":"After",str(next?next:prev,"title"));
    confirmWrite("orchestration.dispatchCommand",cmd,"Move thread",workTitle(),info,false);
}
static void assignGroup(Page *p,json_t *group){
    json_t *row=workRow(p);
    if(!json_is_object(row)){strcpy(status,"Refresh this thread first");return;}
    json_t *cmd=tpCommand(p,"thread.group.set"),*old=GET(row,"folder");
    json_object_set(cmd,"expectedGroup",old?old:json_null());
    json_object_set(cmd,"group",group?group:json_null());
    confirmWrite("orchestration.dispatchCommand",cmd,group?"Join group":"Leave group",workTitle(),
                 str(group?group:old,"name"),false);
}
static void groupRows(Page *p){
    rowName(p,"Choose a group","");
    action(WK_NEW_GROUP,"New group");
    size_t i;json_t *item,*seen=json_object(),*local=pageState(p),*list=GET(local,"groups");
    if(list){EACH(list,i,item)option(WK_ASSIGN,i,str(item,"name"),NULL,NULL);json_decref(seen);return;}
    list=json_array();json_object_set_new(local,"groups",list);
    EACH(mobileThreads,i,item){
        json_t *group=GET(item,"folder");const char *id=str(group,"id");
        if(!*id||GET(seen,id))continue;
        json_object_set_new(seen,id,json_true());option(WK_ASSIGN,json_array_size(list),str(group,"name"),NULL,NULL);json_array_append(list,group);
    }
    json_decref(seen);
}
/* Snapshot identifiers with the page. A shell update may add/remove rows
   between a touch-down and a confirmation. Never retarget by array position. */
static json_t *workList(Page *p,const char *key){
    json_t *local=pageState(p),*list=GET(local,key);
    if(!list){list=json_array();json_object_set_new(local,key,list);}
    return list;
}
static json_t *workAt(Page *p,const char *key,int arg){
    return arg<0?NULL:json_array_get(workList(p,key),arg);
}
static const char *agentName(json_t *v){
    return orText(str(v,"title"),orText(str(v,"description"),orText(str(v,"model"),orText(str(v,"kind"),"Agent"))));
}
static bool activeAgent(json_t *a){
    const char *s=str(a,"status");
    return !strcmp(s,"running")||!strcmp(s,"pending")||!strcmp(s,"waiting");
}
static void hubRows(Page *p){
    rowName(p,"Thread activity","");
    if(!p->data)return;
    if(GET(pageState(p),"projection")!=p->data){
        json_decref(p->local);p->local=json_pack("{s:O}","projection",p->data);
    }
    json_t *goal=workField("goal"),*handoff=workField("handoff"),*lin=workField("lineage");
    option(WK_GOAL,0,"Goal",orText(str(goal,"status"),"Set"),str(goal,"objective"));
    option(WK_HANDOFF,0,"Hand off to machine",str(handoff,"state"),str(handoff,"label"));
    if(*str(lin,"parentThreadId")){
        action(WK_PARENT,"Open parent thread");
        if(IS(lin,"sideChat"))action(WK_RETURN,"Merge chat into parent");
    }
    action(WK_SIDE,"Start side chat");
    option(WK_GUEST,0,"Guest sharing",json_is_object(workField("guestShare"))?"Open":"Off",NULL);
    json_t *chats=workList(p,"chats");
    if(!GET(p->local,"indexed")){
        const char *id;json_t *it;
        if(mobileChildren)json_object_foreach(mobileChildren,id,it){
            if(!strcmp(workId(),str(GET(it,"lineage"),"parentThreadId")))json_array_append(chats,it);
        }
        putFlag(p->local,"indexed",true);
    }
    size_t i;json_t *item;
    EACH(chats,i,item)option(WK_CHILD,i,str(item,"title"),"Side chat",NULL);
    json_t *agents=GET(p->data,"subagents");
    for(int active=1;active>=0;active--){
        for(int j=(int)json_array_size(agents)-1;j>=0&&canAdd();j--){
            item=json_array_get(agents,j);
            if(activeAgent(item)==active)option(WK_AGENT,j,agentName(item),str(item,"status"),str(item,"progress"));
        }
    }
    EACH(workField("pendingBackgroundTasks"),i,item)option(WK_BG,i,agentName(item),"Running",NULL);
}
static void workRows(Page *p){
    json_t *a=p->args,*obj,*e;size_t i;char value[56];
    switch(p->kind){
    case WORK_HUB:hubRows(p);break;
    case WORK_GOAL:{
        rowName(p,"Thread goal","");
        const char *s=str(a,"status");
        action(WK_EDIT,*str(a,"objective")?"Replace objective":"Set objective");
        if(!strcmp(s,"active"))action(WK_PAUSE,"Pause goal");
        else if(*s&&strcmp(s,"complete"))action(WK_RESUME,"Resume goal");
        if(*s)action(WK_CLEAR,"Clear goal");
        break;
    }
    case WORK_HANDOFF:{
        rowName(p,"Hand off thread","");
        obj=workField("handoff");
        const char *s=str(obj,"state");
        if(!strcmp(s,"failed")||!strcmp(s,"pending"))action(WK_CANCEL,"Cancel handoff");
        json_t *source=workField("delegatedFrom");
        if(json_is_object(source)&&!GET(source,"adoptedAt")&&!IS(source,"adopted"))action(WK_ADOPT,"Adopt on this machine");
        if(!*s||!strcmp(s,"failed"))
            EACH(GET(p->data,"options"),i,e)option(WK_DEST,i,str(e,"label"),*str(e,"reason")?"Unavailable":
                 (IS(e,"projectSelectionRequired")?"Pick project":""),str(e,"reason"));
        break;
    }
    case WORK_DESTINATION:
        rowName(p,"Destination project","");
        EACH(GET(a,"projectChoices"),i,e)option(WK_GO,i,str(e,"title"),NULL,str(e,"workspaceRoot"));
        break;
    case WORK_AGENT:case WORK_CHILD:
        rowName(p,p->kind==WORK_CHILD?"Side chat":"Agent details","");
        if(p->kind==WORK_CHILD||*str(a,"childThreadId")){
            action(WK_OPEN,"Open conversation");action(WK_SEND,"Send a follow-up");
        }
        if(!strcmp(str(a,"origin"),"app_owned")&&activeAgent(a))
            option(WK_FORWARD,0,"Wake parent",!strcmp(str(a,"completionWake"),"always")?"Always":"When settled",NULL);
        if(*str(a,"runId")&&*str(a,"id")&&activeAgent(a))action(WK_STOP,"Stop agent");
        break;
    case WORK_GUEST:
        rowName(p,"Guest sharing","");
        if(!*str(a,"id"))action(WK_SHARE,"Create private link");
        else{
            EACH(GET(a,"messages"),i,e)if(!strcmp(str(e,"status"),"pending"))
                option(WK_MSG,i,orText(str(e,"text"),"Attachment"),"Pending",NULL);
            if(*str(a,"url"))action(WK_SHARE,"Show private link");
            action(WK_CLOSE,"Close guest access");
        }
        break;
    case WORK_GUEST_MESSAGE:
        rowName(p,"Guest suggestion","");
        action(WK_DISMISS,"Dismiss");action(WK_ACCEPT,"Send to agent");break;
    case WORK_SHARE_LINK:rowName(p,"Private invitation","");action(W_BACK,"Hide link");action(WK_QR,"Show as QR code");break;
    case WORK_SNOOZE:{
        rowName(p,"Snooze until","Review");int n=NUM(pageState(p),"minutes");
        const char *units[]={"Days","Hours","Minutes"};int factors[]={1440,60,1};
        for(int j=0;j<3;j++){
            snprintf(value,sizeof value,"<  %d  >",n/factors[j]);n%=factors[j];
            option(WK_ADJUST,factors[j],units[j],value,NULL);
        }
        action(WK_EXACT,"Enter date & time");action(WK_REVIEW,"Review snooze");break;
    }
    case WORK_ARRANGE:{
        rowName(p,"Arrange thread","");obj=workRow(p);
        if(!json_is_object(obj))break;
        if(!NUM(obj,"group")){
            action(WK_UP,"Move up");action(WK_DOWN,"Move down");action(WK_MOVE_TOP,"Move to top");
        }
        json_t *folder=GET(obj,"folder");
        option(WK_GROUP,0,"Group",orText(str(folder,"name"),"Choose"),NULL);
        if(*str(folder,"id"))action(WK_UNGROUP,"Leave group");
        action(WK_TAG,"Add a tag");
        json_t *tags=workList(p,"tags"),*members=workList(p,"members");
        if(!GET(p->local,"indexed")){
            EACH(GET(obj,"tags"),i,e)json_array_append(tags,e);
            if(*str(folder,"id"))EACH(mobileThreads,i,e)
                if(strcmp(str(e,"threadId"),str(obj,"threadId"))&&!strcmp(str(GET(e,"folder"),"id"),str(folder,"id")))json_array_append(members,e);
            putFlag(p->local,"indexed",true);
        }
        EACH(tags,i,e)option(WK_TAG,(int)i+1,json_string_value(e),"Remove",NULL);
        EACH(members,i,e)option(WK_MEMBER,i,str(e,"title"),"Open",NULL);
        break;
    }
    case WORK_GROUP:groupRows(p);break;
    }
}
static void workText(Page *p){
    json_t *a=p->args,*v;char line[96];Option *o=selectedOption();
    switch(p->kind){
    case WORK_HUB:
        note(workTitle(),EMPHASIS);gap();
        countPair("Agents",(int)json_array_size(GET(p->data,"subagents")));
        countPair("Side chats",(int)json_array_size(workList(p,"chats")));
        if(!o)break;
        gap();
        if(o->code==WK_GOAL)note(orText(str(workField("goal"),"objective"),"Set an objective for this thread. T3 checks progress as the agent works."),PLAIN);
        if(o->code==WK_HANDOFF)note("Continue this thread on a linked machine. You can choose a project before sending it.",PLAIN);
        if(o->code==WK_GUEST)note("Invite a guest to read this conversation and suggest messages. You decide what to send.",PLAIN);
        if(o->code==WK_SIDE)note("Fork at the latest stable point. Side chats stay here, out of the main thread list.",PLAIN);
        if(o->code==WK_RETURN)note("Bring this side chat back into its parent thread.",PLAIN);
        if(o->code==WK_AGENT){
            v=json_array_get(GET(p->data,"subagents"),o->arg);
            note(agentName(v),EMPHASIS);note(orText(str(v,"progress"),str(v,"prompt")),PLAIN);
        }
        break;
    case WORK_GOAL:
        note(orText(str(a,"objective"),"Give the agent a goal"),EMPHASIS);
        if(!*str(a,"objective")){gap();note("Use a provider that supports /goal. Setting a goal can start or continue a run.",FADED);break;}
        gap();pair("Status",str(a,"status"));
        countPair("Tokens",NUM(a,"tokensUsed"));
        if(NUM(a,"tokenBudget"))countPair("Budget",NUM(a,"tokenBudget"));
        if(NUM(a,"timeUsedSeconds"))countPair("Seconds active",NUM(a,"timeUsedSeconds"));
        note(str(GET(a,"lastCheck"),"reason"),FADED);break;
    case WORK_HANDOFF:
        note(workTitle(),EMPHASIS);v=workField("handoff");gap();
        pair("Transfer",str(v,"state"));pair("Destination",str(v,"label"));note(str(v,"lastError"),REMOVED);
        if(o&&o->code==WK_DEST){
            v=json_array_get(GET(p->data,"options"),o->arg);note(str(v,"label"),EMPHASIS);
            note(orText(str(v,"reason"),"Choose this machine to review the handoff."),PLAIN);
        }else if(!optionCount&&!waiting()&&!*str(v,"state"))note("No linked machines available.",FADED);
        break;
    case WORK_DESTINATION:
        note(str(a,"label"),EMPHASIS);gap();
        if(o){v=json_array_get(GET(a,"projectChoices"),o->arg);note(str(v,"title"),PLAIN);note(str(v,"workspaceRoot"),FADED);}break;
    case WORK_AGENT:case WORK_CHILD:
        note(agentName(a),EMPHASIS);pair("Status",str(a,"status"));pair("Model",str(a,"model"));
        pair("On",str(GET(a,"remoteChild"),"environmentId"));
        note(str(a,"progress"),FADED);gap();note(str(a,"prompt"),PLAIN);
        if(*str(a,"result")){gap();note("Result",EMPHASIS);note(str(a,"result"),PLAIN);}
        break;
    case WORK_GUEST:
        if(!*str(a,"id"))note("Anyone with the invitation can join as a guest. Share it privately. Messages need your approval.",PLAIN);
        else{note(orText(str(a,"guestName"),"Waiting for guest"),EMPHASIS);pair("Expires",str(a,"expiresAt"));
            if(o&&o->code==WK_MSG){gap();note(str(json_array_get(GET(a,"messages"),o->arg),"text"),PLAIN);}}
        break;
    case WORK_GUEST_MESSAGE:
        note(str(a,"text"),PLAIN);countPair("Attachments",(int)json_array_size(GET(a,"attachments")));break;
    case WORK_SHARE_LINK:
        note("Keep this invitation private",EMPHASIS);gap();note(str(a,"url"),PLAIN);break;
    case WORK_SNOOZE:
        note(str(a,"title"),EMPHASIS);gap();dateLabel(line,sizeof line,wakeTime(p),"%a %d %b %Y   %H:%M UTC");
        note("Back in Active",FADED);note(line,EMPHASIS);gap();note("Left and right adjust the duration. Enter a date for an exact time in UTC.",PLAIN);break;
    case WORK_ARRANGE:
        v=workRow(p);note(str(a,"title"),EMPHASIS);gap();
        if(!json_is_object(v)){note("Refresh this thread first.",FADED);break;}
        pair("List",IS(v,"pinned")?"Pinned":NUM(v,"group")?"Outside Active":"Active");
        pair("Group",str(GET(v,"folder"),"name"));namesLine("Tags",GET(v,"tags"),NULL);
        gap();note("Move within the same list. Groups and tags follow the thread on other devices.",FADED);break;
    case WORK_GROUP:note("Choose a group for this thread or create a new one.",PLAIN);break;
    }
}
static bool singleEntry(const char *hint,const char *initial,size_t max){
    if(!keyboard(hint,initial))return false;
    size_t i=strspn(entry," \t\r\n"),n=strlen(entry);
    while(n>i&&strchr(" \t\r\n",entry[n-1]))n--;
    if(n<=i){strcpy(status,"Enter some text");return false;}
    if(n-i>max){snprintf(status,sizeof status,"Keep it under %u bytes",(unsigned)max+1);return false;}
    memmove(entry,entry+i,n-i);entry[n-i]=0;
    for(char *s=entry;*s;s++)if((unsigned char)*s<32){strcpy(status,"Use a single line");return false;}
    return true;
}
static void workDispatch(json_t *cmd,const char *name,const char *body){
    confirmWrite("orchestration.dispatchCommand",cmd,name,workTitle(),body,false);
}
static json_t *workCommand(const char *type){return tpCommand(parentKind(WORK_HUB),type);}
static void workGoal(Page *p,int code){
    char body[sizeof entry+12];const char *name;
    if(code==WK_EDIT){
        if(!singleEntry("What should the agent accomplish?",str(p->args,"objective"),sizeof entry-1))return;
        if(!strcasecmp(entry,"pause")||!strcasecmp(entry,"resume")||!strcasecmp(entry,"clear")||!strcasecmp(entry,"status")){
            strcpy(status,"Use a more specific objective");return;
        }
        snprintf(body,sizeof body,"/goal %s",entry);name="Set goal";
    }else{
        const char *verb=code==WK_PAUSE?"pause":code==WK_RESUME?"resume":"clear";
        snprintf(body,sizeof body,"/goal %s",verb);
        name=code==WK_PAUSE?"Pause goal":code==WK_RESUME?"Resume goal":"Clear goal";
    }
    confirmWrite("t3_thread_send",json_pack("{s:s,s:s}","threadId",workId(),"message",body),name,workTitle(),body,true);
}
static void handoffTo(json_t *dest,json_t *choice){
    if(!*str(dest,"environmentId")){strcpy(status,"Refresh destinations first");return;}
    if(*str(dest,"reason")){COPY(status,str(dest,"reason"));return;}
    if(!choice&&IS(dest,"projectSelectionRequired")){
        if(!json_array_size(GET(dest,"projectChoices"))){strcpy(status,"No destination projects");return;}
        showPage(WORK_DESTINATION,json_incref(dest));return;
    }
    const char *pid=choice?str(choice,"id"):str(dest,"projectId");
    if(choice&&!*pid){strcpy(status,"Refresh projects first");return;}
    char summary[512];snprintf(summary,sizeof summary,"Continue on %s\n%s\n%s",
       str(dest,"label"),str(choice,"title"),str(choice,"workspaceRoot"));
    json_t *args=json_pack("{s:s,s:s}","threadId",workId(),"environmentId",str(dest,"environmentId"));
    if(*pid)putString(args,"projectId",pid);
    confirmWrite("threadHandoff.start",args,"Hand off thread",workTitle(),summary,false);
}
static void workPick(Page *p,int code,int arg,int delta){
    json_t *a=p->args,*cmd,*v;const char *id,*pid=str(workThread(),"projectId");
    if(p->kind==WORK_SNOOZE){snoozePick(p,code,arg,delta);return;}
    switch(code){
    case W_BACK:previousPage();break;
    case WK_GOAL:showPage(WORK_GOAL,json_is_object(workField("goal"))?json_incref(workField("goal")):NULL);break;
    case WK_EDIT:case WK_PAUSE:case WK_RESUME:case WK_CLEAR:workGoal(p,code);break;
    case WK_HANDOFF:fetchPage(WORK_HANDOFF,"threadHandoff.options",json_pack("{s:s}","threadId",workId()));break;
    case WK_DEST:handoffTo(json_array_get(GET(p->data,"options"),arg),NULL);break;
    case WK_GO:handoffTo(a,json_array_get(GET(a,"projectChoices"),arg));break;
    case WK_CANCEL:
        v=workField("handoff");
        if(*str(v,"handoffId"))confirmWrite("threadHandoff.cancel",json_pack("{s:s,s:s}","threadId",workId(),"handoffId",str(v,"handoffId")),
                   "Cancel handoff",workTitle(),str(v,"label"),false);
        break;
    case WK_ADOPT:confirmWrite("threadHandoff.adopt",json_pack("{s:s}","threadId",workId()),
                   "Adopt thread",workTitle(),"Make this an ordinary thread of this machine.",false);break;
    case WK_SIDE:case WK_RETURN:
        if(code==WK_SIDE&&!singleEntry("Name this side chat","",240))return;
        cmd=json_pack("{s:s,s:s,s:s,s:s,s:{s:s}}","type",code==WK_SIDE?"thread.fork":"thread.merge_back",
            "createdBy","user","creationSource","mobile","sourceThreadId",workId(),"sourcePoint","type","latest_stable");
        sourceId(cmd,"commandId");
        if(code==WK_SIDE){
            putFlag(cmd,"sideChat",true);putString(cmd,"title",entry);sourceId(cmd,"targetThreadId");
            workDispatch(cmd,"Start side chat",entry);
        }else{
            putString(cmd,"targetThreadId",str(workField("lineage"),"parentThreadId"));
            workDispatch(cmd,"Merge into parent","Share this side chat with the parent at the latest stable point.");
        }
        break;
    case WK_PARENT:openRelated(str(workField("lineage"),"parentThreadId"),"Parent thread",pid);break;
    case WK_CHILD:showPage(WORK_CHILD,json_incref(workAt(p,"chats",arg)));break;
    case WK_AGENT:case WK_BG:
        v=code==WK_AGENT?GET(p->data,"subagents"):workField("pendingBackgroundTasks");
        showPage(WORK_AGENT,json_incref(json_array_get(v,arg)));break;
    case WK_SEND:case WK_OPEN:
        id=str(a,p->kind==WORK_CHILD?"id":"childThreadId");
        if(!*id)break;
        if(code==WK_OPEN)openRelated(id,agentName(a),pid);
        else{
            v=json_pack("{s:s,s:s,s:s}","threadId",id,"title",agentName(a),"projectId",pid);
            startComposer(v,false);json_decref(v);
        }
        break;
    case WK_STOP:
        cmd=workCommand("subagent.stop");putString(cmd,"subagentId",str(a,"id"));putString(cmd,"runId",str(a,"runId"));
        workDispatch(cmd,"Stop agent",agentName(a));break;
    case WK_FORWARD:
        id=!strcmp(str(a,"completionWake"),"always")?"settled_only":"always";
        cmd=json_pack("{s:s,s:s,s:s,s:s}","type","delegated_task.wake-policy","parentThreadId",workId(),"taskId",str(a,"id"),"completionWake",id);
        sourceId(cmd,"commandId");
        workDispatch(cmd,"Change wake policy",!strcmp(id,"always")?"Always wake this parent on completion.":"Wake the parent only when settled.");break;
    case WK_GUEST:
        v=workField("guestShare");showPage(WORK_GUEST,json_is_object(v)?json_incref(v):NULL);break;
    case WK_QR:showCode(str(a,"url"),"Private invitation","");break;
    case WK_SHARE:
        if(*str(a,"url"))showPage(WORK_SHARE_LINK,json_incref(a));
        else confirmWrite("guestShare.create",json_pack("{s:s}","threadId",workId()),"Create guest link",workTitle(),
                 "Let a guest read this conversation and submit suggestions. Keep the link private.",false);
        break;
    case WK_CLOSE:workDispatch(workCommand("thread.guest-share.close"),"Close guest link","Revoke this guest's access.");break;
    case WK_MSG:showPage(WORK_GUEST_MESSAGE,json_incref(json_array_get(GET(a,"messages"),arg)));break;
    case WK_ACCEPT:case WK_DISMISS:
        cmd=workCommand(code==WK_ACCEPT?"message.dispatch":"thread.guest-message.dismiss");
        putString(cmd,"guestMessageId",str(a,"id"));
        if(code==WK_ACCEPT){
            putString(cmd,"createdBy","user");putString(cmd,"creationSource","mobile");
            putString(cmd,"messageId",str(cmd,"commandId"));putString(cmd,"text","");
            json_object_set_new(cmd,"attachments",json_array());
            json_object_set_new(cmd,"dispatchMode",json_pack("{s:s}","type","queue_after_active"));
        }
        workDispatch(cmd,code==WK_ACCEPT?"Send guest message":"Dismiss suggestion",str(a,"text"));break;
    case WK_UP:case WK_DOWN:case WK_MOVE_TOP:reorderThread(p,code==WK_UP?-1:code==WK_DOWN?1:0);break;
    case WK_GROUP:showPage(WORK_GROUP,json_copy(a));break;
    case WK_UNGROUP:assignGroup(p,NULL);break;
    case WK_NEW_GROUP:
        if(singleEntry("Name the group","",80)){
            v=json_pack("{s:s}","name",entry);sourceId(v,"id");assignGroup(p,v);json_decref(v);
        }
        break;
    case WK_ASSIGN:if((v=workAt(p,"groups",arg)))assignGroup(p,v);break;
    case WK_MEMBER:
        v=workAt(p,"members",arg);openRelated(str(v,"threadId"),str(v,"title"),str(v,"projectId"));break;
    case WK_TAG:
        if(!arg&&!singleEntry("New tag","",64))break;
        id=arg?json_string_value(workAt(p,"tags",arg-1)):entry;
        if(!id||!*id)break;
        cmd=tpCommand(p,"thread.tag.set");putString(cmd,"tag",id);putFlag(cmd,"tagged",!arg);
        workDispatch(cmd,arg?"Remove tag":"Add tag",id);break;
    }
}
static void workSaved(const Remote *r){
    const char *type=str(r->args,"type");
    if(!strcmp(type,"thread.fork")||!strcmp(type,"thread.merge_back")){
        openRelated(str(r->args,"targetThreadId"),str(r->args,"title"),str(workThread(),"projectId"));return;
    }
    if(!strcmp(r->tag,"guestShare.create")){
        popPage();popPage();
        if(*str(r->value,"url"))showPage(WORK_SHARE_LINK,json_incref(r->value));
        else{reloadPage();strcpy(status,"Link created but not returned");}
        return;
    }
    if(parentKind(WORK_HUB)){
        while(depth&&currentPage()->kind!=WORK_HUB)popPage();
        json_decref(currentPage()->local);currentPage()->local=NULL;
        sel=0;listY=0;reloadPage();
        if(!strcmp(r->tag,"threadHandoff.start"))snprintf(status,sizeof status,"Handoff %s",orText(str(r->value,"state"),"requested"));
        else strcpy(status,"Request sent");
        return;
    }
    leaveOverlay();inboxFetched=0;refresh();strcpy(status,"Saved");
}
