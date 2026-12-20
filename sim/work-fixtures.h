/* Synthetic workspace. Mutations never leave the demo and are scoped by ID. */
static json_t *simWorkReply(const char *tag,json_t *args){
    const char *tid=str(args,"threadId"),*type=str(args,"type");
    json_t *it=simThread(tid),*v=GET(it,"work");
    if(!strcmp(tag,"orchestration.getThreadProjection")){
        if(!json_array_size(GET(args,"fields"))||!json_is_string(json_array_get(GET(args,"fields"),0))||
           strcmp(json_string_value(json_array_get(GET(args,"fields"),0)),"subagents"))return NULL;
        if(!v&&it){
            v=json_pack("{s:{s:s,s:s,s:s},s:[{s:{s:s,s:s,s:i,s:i}}],s:[]}",
                "thread","id",tid,"title",str(it,"title"),"projectId",str(it,"projectId"),
                "providerThreads","goal","objective","Ship a faster search experience on the handheld.",
                "status","active","tokensUsed",12650,"tokenBudget",42000,"subagents");
            if(!strcmp(tid,"t0")){
                json_array_append_new(GET(v,"subagents"),json_pack("{s:s,s:s,s:s,s:s,s:s,s:s,s:s,s:s,s:s,s:s}",
                    "id","task-search","threadId",tid,"runId","run-search","title","Measure search latency",
                    "status","running","childThreadId","t1","model","gpt-5.5","origin","app_owned",
                    "progress","Comparing cached and cold queries on 52 projects.","prompt","Find the slowest search path."));
                json_array_append_new(GET(v,"subagents"),json_pack("{s:s,s:s,s:s,s:s,s:s,s:s}",
                    "id","task-check","threadId",tid,"title","Review accessibility","status","completed",
                    "origin","provider_native","result","All controls can be reached with the D-pad."));
            }else if(!strcmp(tid,"t1"))json_object_set_new(GET(v,"thread"),"guestShare",
                json_pack("{s:s,s:s,s:[{s:s,s:s,s:s}]}","id","guest-1","guestName","Avery","messages",
                  "id","message-1","status","pending","text","Could you check this at a smaller screen size?"));
            json_object_set_new(it,"work",v);
        }
        return v?json_deep_copy(v):json_pack("{s:{s:s}}","thread","id",tid);
    }
    if(!strcmp(tag,"threadHandoff.options"))return json_pack("{s:[{s:s,s:s,s:b,s:[{s:s,s:s,s:s},{s:s,s:s,s:s}]},{s:s,s:s,s:s}]}",
          "options","environmentId","demo","label","Workshop","projectSelectionRequired",1,"projectChoices",
          "id","dest-1","title","T3DS","workspaceRoot","~/projects/T3DS","id","dest-2","title","Web client","workspaceRoot","~/projects/web",
          "environmentId","spare","label","Laptop","reason","Offline");
    if(!strcmp(tag,"threadHandoff.start")){
        json_t *h=json_pack("{s:s,s:s,s:s}","state","pending","handoffId","move-1","label","Workshop");
        json_object_set(GET(v,"thread"),"handoff",h);return h;
    }
    if(!strcmp(tag,"threadHandoff.cancel")){json_object_del(GET(v,"thread"),"handoff");return json_object();}
    if(!strcmp(tag,"guestShare.create")){
        json_object_set_new(GET(v,"thread"),"guestShare",json_pack("{s:s}","id","guest-demo"));
        return json_pack("{s:s}","url","https://example.invalid/invite/demo");
    }
    if(!strcmp(tag,"t3_thread_send")&&!strncmp(str(args,"message"),"/goal ",6)){
        const char *text=str(args,"message")+6;json_t *provider=json_array_get(GET(v,"providerThreads"),0);
        if(!strcmp(text,"clear"))json_object_del(provider,"goal");
        else if(!strcmp(text,"resume")||!strcmp(text,"pause"))
            json_object_set_new(GET(provider,"goal"),"status",json_string(!strcmp(text,"resume")?"active":"paused"));
        else json_object_set_new(provider,"goal",json_pack("{s:s,s:s}","status","active","objective",text));
        return json_object();
    }
    if(strcmp(tag,"orchestration.dispatchCommand"))return NULL;
    if(!strcmp(type,"subagent.stop"))json_object_set_new(json_array_get(GET(v,"subagents"),0),"status",json_string("cancelled"));
    else if(!strcmp(type,"delegated_task.wake-policy")){
        json_t *items=GET(GET(simThread(str(args,"parentThreadId")),"work"),"subagents");
        json_object_set(json_array_get(items,0),"completionWake",GET(args,"completionWake"));
    }else if(!strcmp(type,"thread.guest-share.close"))json_object_del(GET(v,"thread"),"guestShare");
    else if(GET(args,"guestMessageId"))json_array_clear(GET(GET(GET(v,"thread"),"guestShare"),"messages"));
    else if(!strcmp(type,"thread.fork")&&json_is_true(GET(args,"sideChat"))){
        const char *id=str(args,"targetThreadId"),*src=str(args,"sourceThreadId"),*pid=str(simThread(src),"projectId");
        json_array_append_new(sampleThreads,json_pack("{s:s,s:s,s:s,s:{s:{s:s,s:s,s:{s:s,s:b}}}}",
           "threadId",id,"title",str(args,"title"),"projectId",pid,"work","thread","id",id,
           "projectId",pid,"lineage","parentThreadId",src,"sideChat",1));
    }else if(strcmp(type,"thread.merge_back")&&strcmp(type,"thread.group.set")&&strcmp(type,"thread.tag.set")&&
             strcmp(type,"thread.pin.reorder")&&strcmp(type,"thread.active.reorder"))return NULL;
    return json_pack("{s:i}","sequence",44);
}
