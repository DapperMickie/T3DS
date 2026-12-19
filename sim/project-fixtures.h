/* Included after simData and simThread, before the simulator's MCP router. */
static json_t *simProjectReply(const char *tag,json_t *args){
    if(!tag)return NULL;
    if(!strcmp(tag,"t3_project_clone"))
        return json_pack("{s:s,s:s,s:n}","cwd",str(args,"destinationPath"),"remoteUrl",str(args,"remoteUrl"),"repository");
    if(!strcmp(tag,"t3_project_create")){
        char id[32],root[128];
        snprintf(id,sizeof id,"p%zu",json_array_size(sampleProjects));
        snprintf(root,sizeof root,"/sample/managed/%s",id);
        json_t *v=json_pack("{s:s,s:s,s:s}","id",id,"title",str(args,"title"),"workspaceRoot",
            GET(args,"workspaceRoot")?str(args,"workspaceRoot"):root);
        json_array_insert_new(sampleProjects,0,v);
        return json_deep_copy(v);
    }
    if(!strcmp(tag,"t3_project_update")){
        json_t *v;size_t i;
        json_array_foreach(sampleProjects,i,v)if(!strcmp(str(v,"id"),str(args,"projectId"))){
            const char *fields[]={"title","pinned","archived","autoPull"};
            for(size_t j=0;j<sizeof fields/sizeof *fields;j++)
                if(GET(args,fields[j]))json_object_set(v,fields[j],GET(args,fields[j]));
            return json_deep_copy(v);
        }
        return NULL;
    }
    json_t *source=simThread(str(args,"threadId"));
    if(!source)return NULL;
    if(!strcmp(tag,"t3_thread_update")&&!strcmp(str(args,"action"),"rename")){
        json_object_set(source,"title",GET(args,"title"));
        return json_deep_copy(source);
    }
    if(!strcmp(tag,"t3_thread_transfer")&&!strcmp(str(args,"action"),"fork")){
        char id[32];snprintf(id,sizeof id,"fork-%d",++simCreated);
        json_t *v=json_deep_copy(source);
        json_object_set_new(v,"threadId",json_string(id));
        json_object_set(v,"title",GET(args,"title"));
        json_object_set_new(v,"status",json_string("idle"));
        json_object_set_new(v,"waitingForInput",json_false());
        json_array_insert_new(sampleThreads,0,v);
        return json_pack("{s:s,s:i}","targetThreadId",id,"sequence",simCreated);
    }
    return NULL;
}
