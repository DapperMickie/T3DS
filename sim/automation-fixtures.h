/* In-memory data only. Return copies so draft edits cannot change the server. */
static json_t *sampleDefinitions;
static json_t *simFlowFile(const char *tag,json_t *args){
    if(!sampleDefinitions)sampleDefinitions=json_pack("{s:s,s:b,s:i,s:[],s:[{s:s,s:s,s:[s],s:[]}]}",
        "directory","/sample/workflows","single",0,"revision",1,"problems","files",
        "name","review.ts","source","T3.workflow(\n  \"review\",\n  { version: 1, payload: Schema.Struct({}) },\n  () => Effect.succeed(\"Ready\"),\n);\n",
        "workflows","review@1","problems");
    if(!strcmp(tag,"workflows.getDefinition"))return json_deep_copy(sampleDefinitions);
    json_t *files=GET(sampleDefinitions,"files"),*f=NULL;size_t i;
    json_array_foreach(files,i,f)if(!strcmp(str(f,"name"),str(args,"name")))break;
    if(i==json_array_size(files))f=NULL;
    if(!strcmp(tag,"workflows.saveDefinition")){
        if(!f){
            f=json_pack("{s:s,s:[],s:[]}","name",str(args,"name"),"workflows","problems");
            json_array_append_new(files,f);
        }
        json_object_set(f,"source",GET(args,"source"));
    }else if(!strcmp(tag,"workflows.deleteDefinition")&&f)json_array_remove(files,i);
    else return NULL;
    return json_pack("{s:b,s:[]}","changed",1,"problems");
}
static json_t *simAutomationReply(const char *tag,json_t *args){
    static json_t *tasks,*flows,*steps;
    if(strncmp(tag,"scheduledTasks.",15)&&strncmp(tag,"workflows.",10))return NULL;
    if(!tasks){
        tasks=json_loads(
            "{\"timeZone\":\"Europe/Amsterdam\",\"tasks\":["
            "{\"id\":\"daily\",\"title\":\"Morning review\",\"enabled\":true,"
            "\"prompt\":\"Summarize yesterday's changes.\",\"projectId\":\"p0\","
            "\"threadId\":\"t3\",\"threadMode\":\"continue\",\"workspaceStrategy\":{\"type\":\"root\"},"
            "\"modelSelection\":{\"instanceId\":\"local\",\"model\":\"swift\"},\"runtimeMode\":\"approval-required\","
            "\"interactionMode\":\"default\",\"lastRunStatus\":\"succeeded\",\"runCount\":4,"
            "\"nextRunAt\":\"2030-01-02T08:00:00Z\",\"schedule\":{\"type\":\"fixed_time\","
            "\"timeOfDay\":\"09:00\",\"weekdays\":[1,2,3,4,5]}},"
            "{\"id\":\"checks\",\"title\":\"Check test results\",\"enabled\":false,"
            "\"prompt\":\"List failed checks.\",\"projectId\":\"p0\",\"threadId\":null,"
            "\"workspaceStrategy\":{\"type\":\"root\"},\"modelSelection\":{\"instanceId\":\"local\",\"model\":\"swift\"},"
            "\"runtimeMode\":\"approval-required\",\"interactionMode\":\"default\","
            "\"lastRunStatus\":\"never\",\"runCount\":0,\"schedule\":{\"type\":\"interval\",\"everyMs\":3600000}},"
            "{\"id\":\"hook\",\"title\":\"New issue intake\",\"prompt\":\"Triage {{body.action}}\",\"projectId\":\"p0\","
            "\"threadId\":null,\"enabled\":false,\"workspaceStrategy\":{\"type\":\"root\"},"
            "\"modelSelection\":{\"instanceId\":\"local\",\"model\":\"swift\"},\"runtimeMode\":\"approval-required\","
            "\"interactionMode\":\"default\",\"lastRunStatus\":\"never\",\"runCount\":0,"
            "\"webhook\":{\"url\":\"https://example.invalid/hooks/sample\",\"hasSecret\":true},"
            "\"schedule\":{\"type\":\"webhook\",\"signature\":{\"header\":\"x-hub-signature-256\","
            "\"prefix\":\"sha256=\",\"encoding\":\"hex\"},\"filters\":[]}}]}",0,NULL);
        flows=json_loads(
            "{\"workflows\":[],\"runs\":[{\"runId\":\"review\",\"workflow\":\"triage\","
            "\"title\":\"Review changes\",\"status\":\"waiting\",\"detail\":\"Waiting for your answer\","
            "\"progress\":{\"done\":1,\"failed\":0}},"
            "{\"runId\":\"report\",\"workflow\":\"summary\",\"title\":\"Weekly report\","
            "\"status\":\"paused\",\"detail\":\"Retry the summary step\",\"progress\":{\"done\":0,\"failed\":1}}],"
            "\"questions\":[{\"runId\":\"review\",\"name\":\"Decision\",\"askedAt\":\"2030-01-01T10:00:00Z\","
            "\"request\":{\"title\":\"Accept the summary?\",\"choices\":[\"Accept\",\"Revise\"],"
            "\"choiceDetails\":[{\"value\":\"Revise\",\"requireReason\":true,\"description\":\"Explain what to change\"}],"
            "\"data\":{\"body\":\"All four checks passed.\"}}}]}",0,NULL);
        steps=json_loads(
            "[[{\"name\":\"Collect checks\",\"kind\":\"agent\",\"status\":\"completed\",\"attempts\":1,"
            "\"result\":{\"passed\":4}},{\"name\":\"Decision\",\"kind\":\"ask\",\"status\":\"running\",\"attempts\":1}],"
            "[{\"name\":\"Summarize\",\"kind\":\"step\",\"status\":\"failed\",\"attempts\":2,\"detail\":\"Timed out\"}]]",0,NULL);
    }
    if(!strcmp(tag,"scheduledTasks.subscribe"))return json_deep_copy(tasks);
    if(!strcmp(tag,"workflows.subscribe"))return json_deep_copy(flows);
    if(strstr(tag,"Definition"))return simFlowFile(tag,args);
    if(!strcmp(tag,"scheduledTasks.upsert")&&!GET(args,"id")){
        static int next;char id[32];snprintf(id,sizeof id,"sample-%d",++next);
        json_t *created=json_deep_copy(args);json_object_set_new(created,"id",json_string(id));
        json_object_del(created,"commandId");json_array_append_new(GET(tasks,"tasks"),created);
        return json_pack("{s:o}","task",json_deep_copy(created));
    }
    size_t i;json_t *v;
    json_array_foreach(GET(tasks,"tasks"),i,v){
        if(strcmp(str(v,"id"),str(args,"id")))continue;
        if(!strcmp(tag,"scheduledTasks.setEnabled"))json_object_set(v,"enabled",GET(args,"enabled"));
        else if(!strcmp(tag,"scheduledTasks.upsert")&&json_is_true(GET(args,"requireExisting"))){
            json_object_update(v,args);json_object_del(v,"requireExisting");json_object_del(v,"commandId");
            if(json_is_true(GET(args,"unbindThread")))json_object_set_new(v,"threadId",json_null());
        }else if(!strcmp(tag,"scheduledTasks.delete")){
            json_array_remove(GET(tasks,"tasks"),i);return json_deep_copy(args);
        }else if(!strcmp(tag,"scheduledTasks.runNow"))json_object_set_new(v,"lastRunStatus",json_string("running"));
        else if(!strcmp(tag,"scheduledTasks.rotateWebhookToken"))
            json_object_set_new(GET(v,"webhook"),"url",json_string("https://example.invalid/hooks/rotated"));
        else if(!strcmp(tag,"scheduledTasks.listWebhookDeliveries"))
            return json_pack("{s:[{s:s,s:s,s:s,s:s,s:b,s:i}]}","deliveries","id","example","method","POST","outcome","accepted",
                "receivedAt","2030-01-02T10:00:00Z","signatureVerified",1,"bodyBytes",19);
        else if(!strcmp(tag,"scheduledTasks.getWebhookDelivery"))
            return json_pack("{s:{s:s,s:s,s:{s:s},s:s,s:s,s:b}}","delivery","method","POST","outcome","accepted",
                "headers","x-event","issue","body","{\"action\":\"opened\"}","renderedPrompt","Triage opened","signatureVerified",1);
        else return NULL;
        return json_pack("{s:o}","task",json_deep_copy(v));
    }
    json_array_foreach(GET(flows,"runs"),i,v){
        if(strcmp(str(v,"runId"),str(args,"runId")))continue;
        json_t *qs=GET(flows,"questions"),*timeline=json_array_get(steps,i);
        if(!strcmp(tag,"workflows.get"))
            return json_pack("{s:o,s:o,s:o,s:[]}","run",json_deep_copy(v),"steps",json_deep_copy(timeline),
                             "questions",i?json_array():json_deep_copy(qs),"references");
        if(!strcmp(tag,"workflows.answer")&&!i&&json_array_size(qs)){
            json_t *ask=json_array_get(timeline,1);
            json_object_set_new(ask,"status",json_string("completed"));
            json_object_set_new(ask,"result",json_deep_copy(args));
            json_array_clear(qs);
            json_object_set_new(v,"status",json_string("completed"));
            json_object_set_new(GET(v,"progress"),"done",json_integer(2));
        }else if(!strcmp(tag,"workflows.resume")){
            json_object_set_new(v,"status",json_string("running"));
            json_object_set_new(json_array_get(timeline,0),"status",json_string("running"));
            json_object_set_new(GET(v,"progress"),"failed",json_integer(0));
        }else if(!strcmp(tag,"workflows.cancel")){
            json_object_set_new(v,"status",json_string("cancelled"));
            if(!i)json_array_clear(qs);
        }else return NULL;
        json_object_del(v,"detail");
        return json_null();
    }
    return NULL;
}
