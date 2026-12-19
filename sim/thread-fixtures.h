/* Local simulations only. Keep the queue, configuration and outstanding
   prompts independent for each thread, and return detached read results. */
static json_t *simThreadReply(const char *tag,json_t *args){
    if(!tag)return NULL;
    if(!strcmp(tag,"orchestrator_capabilities")){
        return json_loads(
            "{\"providers\":[{\"providerInstanceId\":\"codex-local\",\"displayName\":\"Codex\","
            "\"driverKind\":\"codex\",\"runtimeModes\":[\"approval-required\",\"auto-accept-edits\",\"auto\",\"full-access\"],"
            "\"models\":[{\"id\":\"atlas\",\"label\":\"Atlas\",\"favorite\":true,\"options\":["
            "{\"id\":\"effort\",\"values\":[\"low\",\"medium\",\"high\"],\"default\":\"medium\"},"
            "{\"id\":\"fast\",\"values\":[true,false],\"default\":false}]},{\"id\":\"atlas-mini\"}]},"
            "{\"providerInstanceId\":\"local\",\"displayName\":\"Local\",\"models\":[{\"id\":\"swift\"}]}]}",0,NULL);
    }
    const char *tid=str(args,"threadId"),*type=str(args,"type");
    bool config=!strcmp(tag,"t3_thread_configure"),queue=!strcmp(tag,"t3_queue");
    bool projection=!strcmp(tag,"orchestration.getThreadProjection");
    bool dispatch=!strcmp(tag,"orchestration.dispatchCommand")&&
        (!strcmp(type,"thread.runtime-mode.set")||!strcmp(type,"thread.interaction-mode.set")||
         !strcmp(type,"runtime-request.respond")||!strcmp(type,"thread.user-input.dismiss"));
    if(!*tid||(!config&&!queue&&!projection&&!dispatch))return NULL;
    static json_t *threads;
    if(!threads)threads=json_object();
    json_t *data=GET(threads,tid);
    if(!data){
        data=json_loads(
            "{\"thread\":{\"runtimeMode\":\"approval-required\",\"interactionMode\":\"default\","
            "\"modelSelection\":{\"instanceId\":\"codex-local\",\"model\":\"atlas\",\"options\":[{\"id\":\"effort\",\"value\":\"high\"}]}},"
            "\"runs\":[{\"id\":\"run-live\",\"status\":\"running\"}],"
            "\"queue\":[{\"queuedRunId\":\"q1\",\"text\":\"Check the narrow layout.\",\"truncated\":false},"
            "{\"queuedRunId\":\"q2\",\"text\":\"Add a regression test.\",\"truncated\":false},"
            "{\"queuedRunId\":\"q3\",\"text\":\"Summarize the changes.\",\"truncated\":false}],"
            "\"runtimeRequests\":[{\"id\":\"perm\",\"status\":\"pending\",\"kind\":\"command\",\"responseCapability\":{\"type\":\"live\"}},"
            "{\"id\":\"ask\",\"status\":\"pending\",\"kind\":\"user_input\",\"responseCapability\":{\"type\":\"message\"}}],"
            "\"turnItems\":[{\"type\":\"approval_request\",\"requestId\":\"perm\",\"prompt\":\"Run the layout tests?\","
            "\"reason\":\"Verify both screen sizes.\",\"options\":[{\"label\":\"Allow once\",\"decision\":\"accept\"},"
            "{\"label\":\"Allow session\",\"decision\":\"acceptForSession\",\"warning\":\"Applies to this session.\"},"
            "{\"label\":\"Decline\",\"decision\":\"decline\"}]},"
            "{\"type\":\"user_input_request\",\"requestId\":\"ask\",\"responseMode\":\"message\",\"questions\":["
            "{\"id\":\"layout\",\"header\":\"Layout\",\"question\":\"Which layout should be the default?\",\"options\":["
            "{\"label\":\"Compact\",\"value\":\"small\",\"description\":\"Show more rows.\"},{\"label\":\"Comfortable\",\"description\":\"Add space.\"}]},"
            "{\"id\":\"checks\",\"header\":\"Tests\",\"question\":\"Which tests should run?\",\"multiSelect\":true,\"required\":true,"
            "\"allowCustomAnswer\":false,\"minSelections\":1,\"options\":[{\"label\":\"Touch\",\"description\":\"Tap targets.\"},"
            "{\"label\":\"Keys\",\"description\":\"Directional controls.\"}]}]}]}",0,NULL);
        json_object_set_new(threads,tid,data);
        json_object_set_new(GET(data,"thread"),"id",json_string(tid));
        json_object_set_new(GET(data,"thread"),"threadId",json_string(tid));
    }
    json_t *t=GET(data,"thread"),*v;size_t i;
    if(projection)return json_deep_copy(data);
    if(config){
        if(!GET(args,"modelSelection"))return json_deep_copy(t);
        json_object_set(t,"modelSelection",GET(args,"modelSelection"));
    }else if(queue){
        json_t *items=GET(data,"queue");const char *op=str(args,"action");
        if(!strcmp(op,"list"))return json_pack("{s:o,s:n}","items",json_deep_copy(items),"nextCursor");
        json_array_foreach(items,i,v){
            if(strcmp(str(v,"queuedRunId"),str(args,"queuedRunId")))continue;
            if(!strcmp(op,"read"))return json_deep_copy(v);
            if(!strcmp(op,"edit"))json_object_set(v,"text",GET(args,"text"));
            else if(!strcmp(op,"reorder")){
                json_incref(v);json_array_remove(items,i);
                size_t j=0;
                while(j<json_array_size(items)&&strcmp(str(json_array_get(items,j),"queuedRunId"),str(args,"beforeRunId")))j++;
                json_array_insert_new(items,j,v);
            }else if(!strcmp(op,"cancel")||!strcmp(op,"promote_to_steer"))json_array_remove(items,i);
            break;
        }
    }else if(GET(args,"runtimeMode"))json_object_set(t,"runtimeMode",GET(args,"runtimeMode"));
    else if(GET(args,"interactionMode"))json_object_set(t,"interactionMode",GET(args,"interactionMode"));
    else json_array_foreach(GET(data,"runtimeRequests"),i,v){
        if(!strcmp(str(v,"id"),str(args,"requestId")))json_object_set_new(v,"status",json_string("resolved"));
    }
    return json_object();
}
