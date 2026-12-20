/* Synthetic sessions only. The browser build has no credential input,
   real account, or network transport. */
static json_t *sampleSettings,*sampleAuth,*sampleAccess;
static bool sampleAdmin=true;
static json_t *simAccountReply(const char *tag,json_t *args){
    if(!strncmp(tag,"/api/voice/synthesis/",21)){
        static bool downloaded=false;
        if(strstr(tag,"/download"))downloaded=true;
        if(strstr(tag,"/remove"))downloaded=false;
        json_t *list=json_loads("{\"defaultModel\":\"studio\",\"speedAppliedByProvider\":true,\"models\":["
            "{\"id\":\"studio\",\"name\":\"Studio\",\"voices\":[\"Dawn\",\"Reed\"],\"languages\":[\"en\",\"nl\"],"
            "\"description\":\"A clear voice for short messages.\"},"
            "{\"id\":\"compact\",\"name\":\"Compact\",\"voices\":[\"River\"],\"install\":{\"state\":\"downloadable\",\"size\":73400320}}]}",0,NULL);
        if(downloaded)json_object_set_new(GET(json_array_get(GET(list,"models"),1),"install"),"state",json_string("installed"));
        return list;
    }
    if(!sampleSettings)sampleSettings=json_loads(
        "{\"providerInstances\":{\"codex\":{\"driver\":\"codex\",\"usageAccess\":\"allowed\",\"enabled\":true}},"
        "\"responseStreamingMode\":\"paragraph\",\"autoResumeLimitedThreads\":true,\"defaultRuntimeMode\":\"approval-required\","
        "\"promptSuggestionsEnabled\":true,\"keepAwakeWhileAgentsWork\":false,\"threadGroupsEnabled\":true,"
        "\"sidebarAutoSettleAfterDays\":7,\"guestSharingEnabled\":true,\"pullRequestMergeMethod\":\"squash\","
        "\"branchNamePrefix\":\"t3\",\"defaultThreadEnvMode\":\"worktree\",\"workflowsEnabled\":true,"
        "\"enableAgentBrowserAccess\":false,\"environmentName\":\"Desktop\",\"backgroundActivityProfile\":\"balanced\"}",0,NULL);
    if(!strcmp(tag,"/api/auth/session")){
        json_t *d=json_loads("{\"sessionMethod\":\"bearer\",\"sessionId\":\"sample\",\"expiresAt\":\"2026-10-10T09:30:00Z\","
            "\"permissions\":[\"orchestration:read\",\"orchestration:operate\",\"providers:manage\",\"settings:write\","
            "\"access:read\",\"access:write\",\"terminal:operate\",\"preview:operate\"],\"authenticated\":true}",0,NULL);
        if(!sampleAdmin)json_object_set_new(d,"permissions",json_pack("[s,s]","orchestration:read","orchestration:operate"));
        return d;
    }
    if(!strcmp(tag,"server.getSettings"))return json_deep_copy(sampleSettings);
    if(!strcmp(tag,"server.updateSettings")){
        json_object_update(sampleSettings,GET(args,"patch"));
        json_t *m=GET(args,"providerInstanceMutation"),*cfg=GET(sampleSettings,"providerInstances");
        if(m){
            if(!strcmp(str(m,"operation"),"remove"))json_object_del(cfg,str(m,"instanceId"));
            else json_object_set(cfg,str(m,"instanceId"),GET(m,"instance"));
        }
        return json_deep_copy(sampleSettings);
    }
    if(!strcmp(tag,"server.getHostResources"))
        return json_loads("{\"cpuUtilization\":0.32,\"cpuCount\":12,\"availableMemoryBytes\":18012815360,\"totalMemoryBytes\":34359738368,"
            "\"diskFreeBytes\":326492292096,\"diskTotalBytes\":1041529569280}",0,NULL);
    if(!strcmp(tag,"mcpGateway.servers"))
        return json_loads("{\"enabled\":true,\"servers\":[{\"name\":\"Issues\",\"signIn\":\"signed-in\"},{\"name\":\"Design\",\"signIn\":\"signed-out\"}]}",0,NULL);
    if(!strcmp(tag,"mcpGateway.signIn.start"))return json_pack("{s:s}","authorizationUrl","https://example.invalid/login");
    if(!strncmp(tag,"mcpGateway.",11))return json_object();
    if(!strncmp(tag,"provider.auth.",14)){
        if(!sampleAuth)sampleAuth=json_loads("{\"phase\":\"idle\",\"methods\":[{\"id\":\"device\",\"name\":\"Sign in with a device code\","
            "\"type\":\"agent\",\"description\":\"Use a code to sign in on your phone.\"}]}",0,NULL);
        json_object_set(sampleAuth,"instanceId",GET(args,"instanceId"));
        if(!strcmp(tag,"provider.auth.start")){
            json_object_set_new(sampleAuth,"phase",json_string("waiting"));json_object_set_new(sampleAuth,"flowId",json_string("demo"));
            json_object_set_new(sampleAuth,"interaction",json_pack("{s:s,s:s,s:s,s:s}","type","deviceCode","id","x",
                "url","https://example.invalid/device","userCode","SAMPLE-ONLY"));
        }
        if(!strcmp(tag,"provider.auth.cancel")||!strcmp(tag,"provider.auth.logout")){
            json_object_set_new(sampleAuth,"phase",json_string("idle"));
            json_object_del(sampleAuth,"flowId");json_object_del(sampleAuth,"interaction");
        }
        return json_deep_copy(sampleAuth);
    }
    if(!strcmp(tag,"subscribeAuthAccess")){
        if(!sampleAccess)sampleAccess=json_loads("{\"type\":\"snapshot\",\"payload\":{\"clientSessions\":["
            "{\"sessionId\":\"sample\",\"method\":\"bearer\",\"current\":true,\"client\":{\"label\":\"T3DS\"}},"
            "{\"sessionId\":\"two\",\"method\":\"browser\",\"connected\":true,\"client\":{\"label\":\"Tablet\"}}],"
            "\"pairingLinks\":[{\"id\":\"demo-pair\",\"label\":\"Sample device\",\"connectDeviceRequest\":{\"verificationCode\":\"123 456\"}}]}}",0,NULL);
        return json_deep_copy(sampleAccess);
    }
    if(!strncmp(tag,"/api/auth/",10)){
        if(!strcmp(str(args,"sessionId"),"two"))json_array_remove(GET(GET(sampleAccess,"payload"),"clientSessions"),1);
        return json_pack("{s:b,s:b}","revoked",1,"approved",1);
    }
    return NULL;
}
static json_t *simAccounts(json_t *config){
    json_t *providers=GET(config,"providers"),*v=json_array_get(providers,0);
    json_object_set_new(v,"auth",json_pack("{s:s,s:b}","status","authenticated","canLogout",1));
    json_object_set_new(v,"setup",json_pack("{s:b}","canAuthenticate",1));
    json_object_set_new(v,"status",json_string("ready"));
    const char *id;json_t *cfg;
    json_object_foreach(GET(sampleSettings,"providerInstances"),id,cfg){
        json_t *prov=v;
        if(strcmp(id,"codex")){
            prov=json_deep_copy(v);json_object_set_new(prov,"instanceId",json_string(id));
            json_array_append_new(providers,prov);
        }
        if(GET(cfg,"enabled"))json_object_set(prov,"enabled",GET(cfg,"enabled"));
        if(GET(cfg,"displayName"))json_object_set(prov,"displayName",GET(cfg,"displayName"));
    }
    return config;
}
