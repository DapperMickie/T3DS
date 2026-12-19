/* A mobile pairing yields a T3 bearer session, never an MCP client key.
   Translate the app's local operations to the same v2 HTTP and WebSocket
   calls as a phone. Keep direct.cfg profiles on their established path. */
#if !defined(T3DS_SIM) || !defined(T3DS_WEB)
static json_t *mobileProjects,*mobileThreads,*mobileById;
static u64 shellTime;
static void forgetMobileShell(void){
    json_decref(mobileProjects);mobileProjects=NULL;
    json_decref(mobileThreads);mobileThreads=NULL;
    json_decref(mobileById);mobileById=NULL;shellTime=0;
}
static json_t *mobileError(const char *error){COPY(status,error);return NULL;}
#ifdef T3DS_SIM
/* Only used by the desktop contract tests. The demo has no network. */
static json_t *testResponse,*testArguments;
static const char *testMethod;
static bool testWrite;
static json_t *exchangeMobile(const char *tag,json_t *args,bool write){
    json_decref(testArguments);testArguments=args;testMethod=tag;testWrite=write;
    return json_incref(testResponse);
}
static json_t *mobileId(void){
    char id[48];snprintf(id,sizeof id,"test-%u",++serial);return json_string(id);
}
#else
static json_t *exchangeMobile(const char *tag,json_t *args,bool write){
    if(waiting()){
        json_decref(args);return mobileError("Finish the current request first");
    }
    request(tag,args,write);
    if(!foreground.done)sendRemote();
    while(!foreground.done&&keepWaiting()){
        ts3ds_poll(node);pumpLive();
        if(!foreground.done&&osGetTime()>foreground.deadline){
            remoteError(write?"Save not confirmed. Refresh first":"Request timed out. Y retries");
        }
        if(!foreground.done)svcSleepThread(3000000);
    }
    if(foreground.error[0])COPY(status,foreground.error);
    json_t *v=json_incref(foreground.value);stopRemote();
    return v;
}
static json_t *mobileId(void){
    u8 id[16];
    if(R_FAILED(sslcGenerateRandomData(id,sizeof id)))return mobileError("Could not create an ID");
    id[6]=(id[6]&15)|64;id[8]=(id[8]&63)|128;
    char s[37];int used=0;
    for(unsigned i=0;i<sizeof id;i++){
        if(i==4||i==6||i==8||i==10)s[used++]='-';
        used+=snprintf(s+used,sizeof s-used,"%02x",id[i]);
    }
    return json_string(s);
}
#endif
static int mobileNewest(const void *x,const void *y){
    json_t *a=*(json_t* const*)x,*b=*(json_t* const*)y;
    if(IS(a,"pinned")!=IS(b,"pinned"))return IS(b,"pinned")?1:-1;
    int byTime=strcmp(str(b,"updatedAt"),str(a,"updatedAt"));
    return byTime?byTime:strcmp(str(a,"threadId"),str(b,"threadId"));
}
static bool mobileSnapshot(json_t *v){
    if(!json_is_array(GET(v,"projects"))||!json_is_array(GET(v,"threads")))return false;
    size_t i,n=0;json_t *it;
    size_t size=json_array_size(GET(v,"threads"));
    json_t **rows=calloc(size?size:1,sizeof *rows);
    if(!rows)return false;
    forgetMobileShell();
    mobileProjects=json_array();mobileThreads=json_array();mobileById=json_object();
    EACH(GET(v,"projects"),i,it){
        if(!*str(it,"id")||*str(it,"deletedAt"))continue;
        if(json_array_append(mobileProjects,it))goto fail;
    }
    time_t now=time(NULL);
    EACH(GET(v,"threads"),i,it){
        const char *id=str(it,"id"),*run=str(it,"status"),*override=str(it,"settledOverride");
        if(!*id||GET(mobileById,id)||*str(it,"deletedAt")||*str(it,"archivedAt"))continue;
        bool pending=IS(it,"waitingForInput")||IS(it,"hasPendingApproval")||
            IS(it,"hasPendingUserInput")||json_is_object(GET(it,"pendingRuntimeRequest"))||
            !strcmp(run,"waiting")||!strcmp(run,"waiting_for_input");
        bool settled=!strcmp(override,"settled")||
            (!*override&&*str(it,"settledAt")&&!working(run)&&!pending);
        /* Retain only the sidebar fields after parsing a large snapshot. */
        json_t *t=json_pack("{s:s,s:s,s:s,s:s,s:s,s:s,s:i,s:b,s:b,s:b,s:b}",
            "threadId",id,"title",str(it,"title"),"projectId",str(it,"projectId"),
            "status",*run?run:"idle","model",str(GET(it,"modelSelection"),"model"),
            "updatedAt",str(it,"updatedAt"),"itemCount",NUM(it,"itemCount"),
            "pinned",*str(it,"pinnedAt")||IS(it,"pinned"),"snoozed",stamp(str(it,"snoozedUntil"))>now,
            "settled",settled,"waitingForInput",pending);
        if(!t||json_object_set_new(mobileById,id,t))goto fail;
        rows[n++]=t;
    }
    qsort(rows,n,sizeof *rows,mobileNewest);
    for(i=0;i<n;i++)if(json_array_append(mobileThreads,rows[i]))goto fail;
    free(rows);shellTime=osGetTime();return true;
fail:
    forgetMobileShell();free(rows);return false;
}
static bool ensureMobileShell(void){
    if(mobileProjects&&osGetTime()-shellTime<60000)return true;
    forgetMobileShell();
#ifdef T3DS_SIM
    return mobileSnapshot(testResponse);
#else
    int code;
    json_t *r=mobileHttp(&hosts[current],liveKeys[current],NULL,&code);
    bool ok=code==200&&mobileSnapshot(r);
    json_decref(r);
    if(!ok)mobileError(code==401||code==403?"Pair this environment again in Settings":
                        code==200?"Can't load the project list":"Check Tailscale and the T3 port");
    return ok;
#endif
}
static json_t *mobilePage(json_t *list,const char *label,json_t *args){
    int seen=0,start=NUM(args,"cursor"),limit=NUM(args,"limit");
    if(start<0||limit<1||limit>100)return mobileError("Invalid page");
    json_t *rows=json_array(),*it;size_t i;
    const char *pid=str(args,"projectId");
    json_t *out=json_pack("{s:o,s:n}",label,rows,"nextCursor");
    EACH(list,i,it){
        if(*pid&&strcmp(pid,str(it,"projectId")))continue;
        if(seen++<start)continue;
        if((int)json_array_size(rows)==limit){putInt(out,"nextCursor",start+limit);break;}
        json_array_append(rows,it);
    }
    return out;
}
static json_t *mobileSearch(json_t *args){
    json_t *r=exchangeMobile("orchestration.searchThreads",json_incref(args),false);
    if(!r)return NULL;
    json_t *list=json_array(),*seen=json_object(),*v;size_t i;
    EACH(GET(r,"matches"),i,v){
        const char *id=str(v,"threadId");
        json_t *item=GET(mobileById,id);
        if(!item||GET(seen,id))continue;
        json_t *hit=json_copy(item);putString(hit,"snippet",str(v,"snippet"));
        json_array_append_new(list,hit);json_object_set_new(seen,id,json_true());
    }
    EACH(mobileThreads,i,v){
        if(json_array_size(list)>=40)break;
        if(!GET(seen,str(v,"threadId"))&&strcasestr(str(v,"title"),str(args,"query")))json_array_append(list,v);
    }
    json_decref(r);json_decref(seen);return json_pack("{s:o}","matches",list);
}
static json_t *mobileConfig(void){
    json_t *r=exchangeMobile("subscribeServerConfig",json_pack("{s:b,s:b,s:b,s:b}",
        "omitKeybindings",1,"workspaceSnapshotsOnDemand",1,"providerCatalogsOnDemand",1,"providerCatalogDigests",1),false);
    json_t *config=json_incref(GET(r,"config"));json_decref(r);return config;
}
static json_t *mobileOptions(json_t *descriptors){
    size_t i,j;json_t *d,*o,*list=json_array();
    EACH(descriptors,i,d){
        json_t *values=json_array();
        if(!strcmp(str(d,"type"),"boolean")||!strcmp(str(d,"type"),"toggle")){
            json_array_append(values,json_true());json_array_append(values,json_false());
        }else EACH(GET(d,"options"),j,o){
            if(GET(o,"id"))json_array_append(values,GET(o,"id"));
        }
        if(!json_array_size(values)){json_decref(values);continue;}
        json_t *option=json_pack("{s:s,s:o}","id",str(d,"id"),"values",values);
        if(GET(d,"currentValue"))json_object_set(option,"default",GET(d,"currentValue"));
        json_array_append_new(list,option);
    }
    return list;
}
static json_t *mobileCapabilities(json_t *args){
    json_t *config=mobileConfig();if(!config)return NULL;
    json_t *list=json_array(),*p,*m;size_t i,j;
    const char *filter=str(args,"search");
    EACH(GET(config,"providers"),i,p){
        if(!IS(p,"enabled"))continue;
        json_t *models=json_array();
        EACH(GET(p,"models"),j,m){
            if(*filter&&!strcasestr(str(p,"displayName"),filter)&&!strcasestr(str(m,"slug"),filter)&&
               !strcasestr(str(m,"name"),filter))continue;
            json_array_append_new(models,json_pack("{s:s,s:s,s:o,s:b}","id",str(m,"slug"),
                "label",str(m,"name"),"options",mobileOptions(GET(GET(m,"capabilities"),"optionDescriptors")),
                "favorite",IS(m,"isDefault")));
        }
        json_t *row=json_pack("{s:s,s:s,s:s,s:o}","providerInstanceId",str(p,"instanceId"),
            "displayName",str(p,"displayName"),"driverKind",str(p,"driver"),"models",models);
        if(GET(p,"runtimeModes"))json_object_set(row,"runtimeModes",GET(p,"runtimeModes"));
        json_array_append_new(list,row);
    }
    json_decref(config);return json_pack("{s:o}","providers",list);
}
static json_t *mobileProjection(json_t *args,bool queue){
    json_t *fields=queue?json_pack("[s,s]","runs","messages"):json_array();
    return exchangeMobile("orchestration.getThreadProjection",json_pack("{s:s,s:o}",
        "threadId",str(args,"threadId"),"fields",fields),false);
}
static json_t *mobileQueue(json_t *args){
    json_t *p=mobileProjection(args,true);if(!p)return NULL;
    json_t *list=json_array(),*messagesById=json_object(),*v,*result=NULL;size_t i;
    bool read=!strcmp(str(args,"action"),"read");
    EACH(GET(p,"messages"),i,v)json_object_set(messagesById,str(v,"id"),v);
    EACH(GET(p,"runs"),i,v){
        if(strcmp(str(v,"status"),"queued"))continue;
        json_t *msg=GET(messagesById,str(v,"userMessageId"));
        if(!msg)continue;
        int pos=NUM(v,"queuePosition");
        json_t *item=json_pack("{s:s,s:s,s:i,s:b,s:O}","queuedRunId",str(v,"id"),
            "text",str(msg,"text"),"queuePosition",pos,"truncated",0,
            "attachments",GET(msg,"attachments")?GET(msg,"attachments"):json_null());
        if(read&&!strcmp(str(v,"id"),str(args,"queuedRunId"))){result=item;break;}
        size_t j=json_array_size(list);
        while(j&&NUM(json_array_get(list,j-1),"queuePosition")>pos)j--;
        json_array_insert_new(list,j,item);
    }
    if(!read)result=mobilePage(list,"items",args);
    else if(!result)mobileError("No longer queued. Refresh this list");
    json_decref(p);json_decref(list);json_decref(messagesById);return result;
}
static json_t *mobileDefaultModel(const char *pid){
    json_t *project;size_t i;
    EACH(mobileProjects,i,project){
        json_t *m=GET(project,"defaultModelSelection");
        if(!strcmp(pid,str(project,"id"))&&*str(m,"instanceId")&&*str(m,"model"))return json_incref(m);
    }
    json_t *config=mobileConfig();if(!config)return NULL;
    json_t *m=json_incref(GET(GET(config,"settings"),"defaultModelSelection"));json_decref(config);
    if(*str(m,"instanceId")&&*str(m,"model"))return m;
    json_decref(m);
    return mobileError("Select a model in New thread options");
}
static json_t *mobileSubmit(const char *tag,json_t *command){
    if(!command)return mobileError("Could not prepare the request");
    if(json_object_set_new(command,"commandId",mobileId())){
        json_decref(command);return NULL;
    }
    /* A lost response can still mean the host accepted the command. Do
       not reuse a possibly stale list, and never retry a mutation here. */
    forgetMobileShell();
    return exchangeMobile(tag,command,true);
}
static json_t *mobileMessage(json_t *args){
    json_t *msg=json_pack("{s:s,s:[]}","text",str(args,"message"),"attachments");
    if(GET(args,"attachments"))json_object_set(msg,"attachments",GET(args,"attachments"));
    return msg;
}
static json_t *mobileLaunch(json_t *args){
    const char *pid=str(args,"projectId");
    json_t *model=GET(args,"modelSelection")?json_incref(GET(args,"modelSelection")):mobileDefaultModel(pid);
    if(!model)return NULL;
    const char *runtime=str(args,"runtimeMode"),*interaction=str(args,"interactionMode");
    json_t *cmd=json_pack("{s:s,s:s,s:s,s:o,s:s,s:s,s:{s:s},s:o}",
        "creationSource","mobile","projectId",pid,"title",str(args,"title"),"modelSelection",model,
        "runtimeMode",*runtime?runtime:"approval-required","interactionMode",*interaction?interaction:"default",
        "workspaceStrategy","type","root","initialMessage",mobileMessage(args));
    if(GET(args,"workspaceStrategy"))json_object_set(cmd,"workspaceStrategy",GET(args,"workspaceStrategy"));
    return mobileSubmit("orchestration.launchThread",cmd);
}
static json_t *mobileProject(const char *tool,json_t *args){
    if(!strcmp(tool,"t3_project_clone"))
        return exchangeMobile("sourceControl.cloneRepository",json_incref(args),true);
    bool create=!strcmp(tool,"t3_project_create");
    if(create&&!*str(args,"workspaceRoot")){
        forgetMobileShell();
        return exchangeMobile("projects.createNew",json_pack("{s:s}","name",str(args,"title")),true);
    }
    json_t *cmd=json_copy(args);
    putString(cmd,"type",create?"project.create":"project.update");
    if(create&&json_object_set_new(cmd,"projectId",mobileId())){json_decref(cmd);return NULL;}
    return mobileSubmit("projects.mutate",cmd);
}
static json_t *mobileThreadCommand(const char *tool,json_t *args){
    const char *action=str(args,"action"),*id=str(args,"threadId");
    const char *type=NULL;
    json_t *cmd=json_pack("{s:s}","threadId",id);
    if(!strcmp(tool,"t3_thread_send")||!strcmp(tool,"t3_thread_send_attachments")){
        const char *mode=str(args,"mode");bool queue=!strcmp(mode,"queue");
        type="message.dispatch";
        json_t *msg=mobileMessage(args);
        json_object_update(cmd,msg);json_decref(msg);
        putString(cmd,"createdBy","user");putString(cmd,"creationSource","mobile");
        if(json_object_set_new(cmd,"messageId",mobileId())){json_decref(cmd);return NULL;}
        json_object_set_new(cmd,"dispatchMode",json_pack("{s:s}","type",queue?"queue_after_active":"start_immediately"));
        if(queue)json_object_set_new(cmd,"explicitQueue",json_true());
        else putString(cmd,"deliveryIntent",*mode?mode:"auto");
        if(IS(args,"freshContext"))json_object_set_new(cmd,"freshContext",json_true());
    }else if(!strcmp(tool,"t3_thread_interrupt"))type="thread.stop";
    else if(!strcmp(tool,"t3_thread_configure")){
        type="thread.model-selection.set";json_object_set(cmd,"modelSelection",GET(args,"modelSelection"));
    }else if(!strcmp(tool,"t3_thread_organize")){
        static const char *commands[]={"thread.pin","thread.unpin","thread.snooze","thread.unsnooze",
            "thread.settle","thread.unsettle","thread.archive","thread.unarchive"};
        for(unsigned i=0;i<sizeof commands/sizeof *commands;i++)
            if(!strcmp(action,commands[i]+7))type=commands[i];
        if(!strcmp(action,"mark_unread"))type="thread.mark-unread";
        if(!strcmp(action,"unsettle")||!strcmp(action,"unsnooze"))putString(cmd,"reason","user");
        if(!strcmp(action,"snooze"))putString(cmd,"snoozedUntil",str(args,"snoozedUntil"));
    }else if(!strcmp(tool,"t3_thread_update")&&!strcmp(action,"rename")){
        type="thread.metadata.update";putString(cmd,"title",str(args,"title"));
    }else if(!strcmp(tool,"t3_thread_transfer")&&!strcmp(action,"fork")){
        json_t *target=mobileId();
        json_decref(cmd);if(!target)return NULL;
        cmd=json_pack("{s:s,s:s,s:s,s:s,s:O,s:s,s:{s:s}}","type","thread.fork","createdBy","user",
            "creationSource","mobile","sourceThreadId",id,"targetThreadId",target,
            "title",str(args,"title"),"sourcePoint","type","latest_stable");
        json_t *r=mobileSubmit("orchestration.dispatchCommand",cmd);
        if(r){json_decref(r);r=json_pack("{s:O}","targetThreadId",target);}
        json_decref(target);return r;
    }else if(!strcmp(tool,"t3_queue")){
        if(!strcmp(action,"promote_to_steer")){
            type="queued-message.promote-to-steer";
            putString(cmd,"queuedRunId",str(args,"queuedRunId"));putString(cmd,"targetRunId",str(args,"targetRunId"));
        }else{
            putString(cmd,"runId",str(args,"queuedRunId"));
            if(!strcmp(action,"cancel"))type="queued-run.cancel";
            if(!strcmp(action,"edit")){type="queued-run.edit";putString(cmd,"text",str(args,"text"));}
            if(!strcmp(action,"reorder")){type="queued-run.reorder";json_object_set(cmd,"beforeRunId",GET(args,"beforeRunId"));}
        }
    }
    if(!type||!*id){json_decref(cmd);return mobileError("Unavailable for paired environments");}
    putString(cmd,"type",type);return mobileSubmit("orchestration.dispatchCommand",cmd);
}
static json_t *mobileOperation(const char *tool,json_t *args){
    if(!tool)return mobileError("Advanced commands require an MCP profile");
    if(!strcmp(tool,"t3_project_list")||!strcmp(tool,"t3_thread_list")||!strcmp(tool,"t3_thread_search")){
        if(!ensureMobileShell())return NULL;
        if(!strcmp(tool,"t3_project_list"))return mobilePage(mobileProjects,"projects",args);
        if(!strcmp(tool,"t3_thread_list"))return mobilePage(mobileThreads,"threads",args);
        return mobileSearch(args);
    }
    if(!strcmp(tool,"orchestrator_capabilities"))return mobileCapabilities(args);
    if(!strcmp(tool,"t3_thread_read"))return mobileProjection(args,false);
    if(!strcmp(tool,"t3_thread_configure")&&!GET(args,"modelSelection")){
        json_t *p=mobileProjection(args,false),*r=json_incref(GET(p,"thread"));json_decref(p);return r;
    }
    if(!strcmp(tool,"t3_queue")&&(!strcmp(str(args,"action"),"list")||!strcmp(str(args,"action"),"read")))
        return mobileQueue(args);
    if(!strcmp(tool,"t3_thread_launch"))return mobileLaunch(args);
    if(!strcmp(tool,"t3_project_create")||!strcmp(tool,"t3_project_update")||!strcmp(tool,"t3_project_clone"))
        return mobileProject(tool,args);
    if(!strcmp(tool,"t3_attachment_prepare_upload"))
        return exchangeMobile("attachments.createUploadUrl",json_incref(GET(args,"upload")),true);
    if(!strcmp(tool,"t3_attachment_discard"))
        return exchangeMobile("attachments.delete",json_incref(args),true);
    return mobileThreadCommand(tool,args);
}
static json_t *mobileRpc(const char *tool,json_t *args){
    status[0]=0;
    json_t *r=mobileOperation(tool,args);json_decref(args);return r;
}
#else
static void forgetMobileShell(void){}
#endif
