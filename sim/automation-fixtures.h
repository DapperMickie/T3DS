/* In-memory data only. Return copies so draft edits cannot change the server. */
static json_t *simAutomationReply(const char *tag,json_t *args){
    static json_t *tasks,*flows,*steps;
    if(strncmp(tag,"scheduledTasks.",15)&&strncmp(tag,"workflows.",10))return NULL;
    if(!tasks){
        tasks=json_loads(
            "{\"timeZone\":\"Europe/Amsterdam\",\"tasks\":["
            "{\"id\":\"daily\",\"title\":\"Morning review\",\"enabled\":true,"
            "\"prompt\":\"Summarize yesterday's changes.\",\"projectId\":\"atlas\","
            "\"threadId\":\"review\",\"threadMode\":\"continue\",\"workspaceStrategy\":\"shared\","
            "\"modelSelection\":{\"model\":\"local\"},\"runtimeMode\":\"approval-required\","
            "\"interactionMode\":\"default\",\"lastRunStatus\":\"succeeded\",\"runCount\":4,"
            "\"nextRunAt\":\"2030-01-02T08:00:00Z\",\"schedule\":{\"type\":\"fixed_time\","
            "\"timeOfDay\":\"09:00\",\"weekdays\":[1,2,3,4,5]}},"
            "{\"id\":\"checks\",\"title\":\"Check test results\",\"enabled\":false,"
            "\"prompt\":\"List failed checks.\",\"projectId\":\"atlas\",\"threadId\":null,"
            "\"workspaceStrategy\":\"shared\",\"modelSelection\":{\"model\":\"local\"},"
            "\"runtimeMode\":\"approval-required\",\"interactionMode\":\"default\","
            "\"lastRunStatus\":\"never\",\"runCount\":0,\"schedule\":{\"type\":\"interval\",\"everyMs\":3600000}}]}",0,NULL);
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
    size_t i;json_t *v;
    json_array_foreach(GET(tasks,"tasks"),i,v){
        if(strcmp(str(v,"id"),str(args,"id")))continue;
        if(!strcmp(tag,"scheduledTasks.setEnabled"))json_object_set(v,"enabled",GET(args,"enabled"));
        else if(!strcmp(tag,"scheduledTasks.upsert")&&json_is_true(GET(args,"requireExisting")))
            json_object_update_existing(v,args);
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
