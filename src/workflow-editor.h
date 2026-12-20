/* Workflow code lives on the selected host. Documents pass through the
   line editor, but never through the project's readFile/writeFile APIs. */
static json_t *flowNamed(json_t *data,const char *name){
    size_t i;json_t *f;
    EACH(GET(data,"files"),i,f)if(!strcmp(name,str(f,"name")))return f;
    return NULL;
}
static void flowRows(Page *p){
    if(p->kind==FLOW_FILES){
        rowName(p,"Workflow files",p->data&&!IS(p->data,"single")?"New":"");
        size_t i;json_t *f;
        EACH(GET(p->data,"files"),i,f)
            option(AU_DOCUMENT,i,str(f,"name"),json_array_size(GET(f,"problems"))?"Check":"Open",NULL);
        if(p->data&&!IS(p->data,"single"))action(AU_DEFINITION_NEW,"New workflow file");
        return;
    }
    bool create=IS(p->args,"new");
    rowName(p,"Workflow file","");
    if(editableFile(p->data))action(AU_DEFINITION_EDIT,"Edit by line");
    if(create)action(AU_DOCUMENT_REVIEW,"Review new file");
    else if(!IS(p->args,"single"))action(AU_DEFINITION_DELETE,"Delete file");
}
static void flowIssues(json_t *problems){
    size_t j;json_t *issue;
    EACH(problems,j,issue){
        if(*str(issue,"file"))pair("File",str(issue,"file"));
        if(NUM(issue,"line"))countPair("Line",NUM(issue,"line"));
        note(str(issue,"message"),REMOVED);
    }
}
static void flowText(Page *p){
    Option *o=selectedOption();
    if(p->kind==FLOW_FILES){
        if(!p->data)return;
        json_t *f=o&&o->code==AU_DOCUMENT?json_array_get(GET(p->data,"files"),o->arg):NULL;
        note(f?str(f,"name"):"Create a workflow",EMPHASIS);pair("Host folder",str(p->data,"directory"));
        if(f){
            namesLine("Workflows",GET(f,"workflows"),NULL);
            flowIssues(GET(f,"problems"));
        }else note("Start with a manual workflow. Edit the source and review it before saving.",FADED);
        if(*str(p->data,"problem"))note(str(p->data,"problem"),REMOVED);
        flowIssues(GET(p->data,"problems"));return;
    }
    note(str(p->args,"relativePath"),EMPHASIS);
    if(!editableFile(p->data))note("This file exceeds the editor limit or contains unsupported text.",FADED);
    if(o&&o->code==AU_DEFINITION_DELETE)note("Removing this file can disable its workflows.",REMOVED);
    gap();codeLines(str(p->data,"contents"),false);
}
static void flowReview(Page *p,const char *summary){
    const char *name=str(p->args,"relativePath");
    const char *contents=str(p->data,"contents");
    if(!*name||!auNonblank(contents)){strcpy(status,"A workflow needs source text");return;}
    bool add=IS(p->args,"new");const char *view=add?contents:summary;
    const char *notice="Saving loads code on this host. Review it carefully.\n\n";
    size_t cap=strlen(view)+strlen(notice)+1;char *preview=malloc(cap);if(!preview)return;
    snprintf(preview,cap,"%s%s",notice,view);
    confirmWrite("workflows.saveDefinition",json_pack("{s:s,s:s}","name",name,"source",contents),
                 add?"Create workflow file":"Save workflow file",name,preview,false);
    free(preview);
}
static void flowPick(Page *p,int code,int arg){
    switch(code){
    case AU_FILES:fetchPage(FLOW_FILES,"workflows.getDefinition",json_object());break;
    case AU_DOCUMENT:{
        json_t *f=json_array_get(GET(p->data,"files"),arg);
        if(!json_is_string(GET(f,"source"))||!*str(f,"name"))return;
        tpShow(FLOW_DOCUMENT,0,json_pack("{s:s,s:b}","relativePath",str(f,"name"),"single",IS(p->data,"single")),
            json_pack("{s:O}","contents",GET(f,"source")));break;
    }
    case AU_DEFINITION_NEW:{
        if(!p->data||IS(p->data,"single")||!singleEntry("Workflow file name, e.g. review.ts","",80))return;
        char name[88],id[88];COPY(name,entry);
        if(name[0]=='.'||strspn(name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")!=strlen(name)){
            strcpy(status,"Use letters, numbers, . _ or -");return;
        }
        const char *end=strrchr(name,'.');
        if(!end||(strcmp(end,".ts")&&strcmp(end,".mts")&&strcmp(end,".js")&&strcmp(end,".mjs")))strcat(name,".ts");
        if(flowNamed(p->data,name)){strcpy(status,"File exists. Open it to edit");return;}
        COPY(id,name);*strrchr(id,'.')=0;
        char start[512];
        snprintf(start,sizeof start,"T3.workflow(\n  \"%s\",\n  { version: 1, payload: Schema.Struct({}), returns: Schema.String },\n  () => Effect.succeed(\"Ready\"),\n);\n",id);
        tpShow(FLOW_DOCUMENT,0,json_pack("{s:s,s:b}","relativePath",name,"new",1),json_pack("{s:s}","contents",start));break;
    }
    case AU_DEFINITION_EDIT:editorOpen(p);break;
    case AU_DOCUMENT_REVIEW:flowReview(p,"");break;
    case AU_DEFINITION_DELETE:
        if(!IS(p->args,"single")&&!IS(p->args,"new"))
            confirmWrite("workflows.deleteDefinition",json_pack("{s:s}","name",str(p->args,"relativePath")),
                "Delete workflow file",str(p->args,"relativePath"),"Permanently remove this file and stop loading its definitions on the host.",false);
        break;
    }
}
/* Re-read the selected resource after confirmation. Never resubmit or
   silently create a deleted task if another client made a change. */
static const char *auPreflight(Page *p){
    if(!p->command)return NULL;
    if(!strcmp(p->command,"workflows.saveDefinition")||!strcmp(p->command,"workflows.deleteDefinition"))
        return "workflows.getDefinition";
    if(!strncmp(p->command,"scheduledTasks.",15)&&*str(p->args,"id"))return "scheduledTasks.subscribe";
    return NULL;
}
static void checkAutomation(Page *p,const Remote *r){
    bool match=false;
    if(!r->error[0]&&json_is_object(r->value)){
        if(!strcmp(r->tag,"workflows.getDefinition")){
            Page *file=parentKind(FLOW_DOCUMENT),*list=parentKind(FLOW_FILES);
            const char *name=str(p->args,"name");
            json_t *now=flowNamed(r->value,name);
            if(file&&list&&json_is_array(GET(r->value,"files"))&&!strcmp(name,str(file->args,"relativePath"))&&
               !strcmp(str(r->value,"directory"),str(list->data,"directory"))&&
               IS(list->data,"single")==IS(r->value,"single"))
                match=IS(file->args,"new")?!now&&!IS(r->value,"single"):json_equal(GET(now,"source"),GET(file->data,"contents"));
        }else{
            Page *task=parentKind(TASK_INFO);
            json_t *now=tpFind(GET(r->value,"tasks"),str(p->args,"id"));
            match=task&&now&&json_equal(now,task->args);
        }
    }
    if(!match){
        p->mode=1;sel=0;
        COPY(p->error,r->error[0]?"Could not verify the latest version. Nothing sent.":"Changed on the host. Refresh before trying again.");
    }else{
        p->mode=3;request(p->command,json_incref(p->args),true);
    }
    renderPage();
}
static void flowSaved(const Remote *r){
    Page *list=parentKind(FLOW_FILES);if(!list)return;
    bool changed=IS(r->value,"changed");json_t *issues=GET(r->value,"problems");
    if(changed){
        while(currentPage()!=list)popPage();
        sel=list->selection;listY=list->y;list->scroll=0;
    }else previousPage();
    if(json_array_size(issues)){
        char problems[4096]={0};size_t i;json_t *issue;
        EACH(issues,i,issue){
            char header[200];
            snprintf(header,sizeof header,"%s   line %d\n",str(issue,"file"),NUM(issue,"line"));
            tpAppend(problems,sizeof problems,header);tpAppend(problems,sizeof problems,str(issue,"message"));tpAppend(problems,sizeof problems,"\n\n");
        }
        showPage(RESULT,json_pack("{s:s,s:s}","title",changed?"Saved with errors":"File unchanged","body",problems));
        if(changed)putFlag(pageState(currentPage()),"refreshFiles",true);
    }else if(changed){reloadPage();strcpy(status,"Workflow files updated");}
    else strcpy(status,"Workflow file unchanged");
}
