/* Offline only. Keep state across requests, but return detached snapshots.
   No command text is evaluated and no URL is fetched. */
static json_t *simMachineFind(json_t *list,json_t *args,const char *field,size_t *index){
    size_t i;json_t *v;
    json_array_foreach(list,i,v){
        if(strcmp(str(v,"threadId"),str(args,"threadId"))||strcmp(str(v,field),str(args,field)))continue;
        if(index)*index=i;
        return v;
    }
    return NULL;
}
static json_t *simMachineShell(const char *tid,const char *id,const char *cwd){
    return json_pack("{s:s,s:s,s:s,s:s,s:s,s:s,s:i,s:b}",
        "threadId",tid,"terminalId",id,"cwd",cwd,"status","running","label",id,
        "history","\033[1;36mAtlas\033[0m  \033[90m·  /sample/atlas  ·  main\033[0m\r\n\r\n"
            "\033[92m$\033[0m npm test\r\n\r\n"
            "  \033[42;30m PASS \033[0m  src/sidebar.test.ts \033[90m(14 tests)\033[0m\r\n"
            "  \033[42;30m PASS \033[0m  src/reader.test.ts  \033[90m(9 tests)\033[0m\r\n"
            "  \033[42;30m PASS \033[0m  src/bridge.test.ts  \033[90m(8 tests)\033[0m\r\n\r\n"
            "   Files   \033[32m3 passed\033[0m\r\n   Tests   \033[32m31 passed\033[0m\r\n"
            "   Time    1.28 s\r\n\r\n\033[92m$\033[0m ","pid",42,"supportsConditionalWrites",1);
}
static json_t *simMachineTab(const char *tid,const char *id,const char *url){
    return json_pack("{s:s,s:s,s:s,s:{s:s,s:s,s:s}}","threadId",tid,"tabId",id,"runtime","server",
        "navStatus","_tag","Success","url",url,"title","Offline preview");
}
static json_t *simMachineReply(const char *tag,json_t *args){
    static json_t *shells,*devices,*tabs;
    static int nextTab=1;
    if(strcmp(tag,"subscribeTerminalMetadata")&&strncmp(tag,"terminal.",9)&&
       strncmp(tag,"device.",7)&&strncmp(tag,"preview.",8))return NULL;
    if(!shells){
        shells=json_array();devices=json_array();tabs=json_array();
        json_array_append_new(shells,simMachineShell("t0","build","/sample/atlas"));
        json_array_append_new(shells,simMachineShell("t1","other","/sample/weather"));
        json_array_append_new(tabs,simMachineTab("t0","tab-1","https://example.invalid/atlas"));
    }
    const char *tid=str(args,"threadId");
    size_t i;json_t *v;
    if(!strcmp(tag,"subscribeTerminalMetadata"))
        return json_pack("{s:s,s:o}","type","snapshot","terminals",json_deep_copy(shells));
    if(!strcmp(tag,"terminal.open")){
        v=simMachineShell(tid,str(args,"terminalId"),str(args,"cwd"));
        json_array_append_new(shells,v);return json_deep_copy(v);
    }
    if(!strncmp(tag,"terminal.",9)){
        v=simMachineFind(shells,args,"terminalId",&i);
        if(!strcmp(tag,"terminal.observe"))
            return v?json_pack("{s:s,s:o}","type","snapshot","snapshot",json_deep_copy(v)):json_null();
        if(!strcmp(tag,"terminal.write")){
            if(v){
                char line[2300];
                snprintf(line,sizeof line,"$ %s\nOffline input received. Nothing executed.\n$ ",
                         !strcmp(str(args,"data"),"\003")?"^C":str(args,"data"));
                json_object_set_new(v,"history",json_string(line));
            }
            return json_null();
        }
        if(!strcmp(tag,"terminal.resize")){
            if(v)json_object_update(v,args);
            return json_null();
        }
        if(!strcmp(tag,"terminal.clear")){
            if(v)json_object_set_new(v,"history",json_string(""));
            return json_null();
        }
        if(!strcmp(tag,"terminal.close")){
            if(v)json_array_remove(shells,i);
            return json_null();
        }
    }
    if(!strcmp(tag,"device.action"))return json_object();
    if(!strcmp(tag,"device.list"))
        return json_pack("{s:s,s:[{s:s,s:s,s:s,s:s,s:s,s:b,s:b}],s:o}",
            "hostStatus","ready","devices","id","emu-1","hostId","local","platform","android",
            "name","Sample phone","version","15","booted",1,"physical",0,"sessions",json_deep_copy(devices));
    if(!strcmp(tag,"device.open")){
        v=simMachineFind(devices,args,"deviceId",NULL);
        if(!v){v=json_deep_copy(args);json_array_append_new(devices,v);}
        return json_deep_copy(v);
    }
    if(!strcmp(tag,"device.close")){
        if(simMachineFind(devices,args,"deviceId",&i))json_array_remove(devices,i);
        return json_null();
    }
    if(!strcmp(tag,"preview.list")){
        json_t *list=json_array();
        json_array_foreach(tabs,i,v)if(!strcmp(tid,str(v,"threadId")))json_array_append_new(list,json_deep_copy(v));
        return json_pack("{s:o,s:s,s:i}","sessions",list,"serverEpoch","offline","revision",nextTab);
    }
    if(!strcmp(tag,"preview.open")){
        char id[32];snprintf(id,sizeof id,"tab-%d",++nextTab);
        v=simMachineTab(tid,id,str(args,"url"));json_array_append_new(tabs,v);
        return json_deep_copy(v);
    }
    if(!strcmp(tag,"preview.close")){
        if(simMachineFind(tabs,args,"tabId",&i))json_array_remove(tabs,i);
        return json_null();
    }
    if(!strcmp(tag,"preview.adjust")){
        v=simMachineFind(tabs,args,"tabId",NULL);
        if(v)json_object_set_new(GET(v,"navStatus"),"title",json_string("Offline preview reloaded"));
        return v?json_deep_copy(v):json_null();
    }
    return NULL;
}
