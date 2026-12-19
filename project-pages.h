/* Keep draft fields separate from the MCP payload. In particular, a missing
   workspaceRoot means "create a managed repository" to T3. */
enum { PJ_FOLDER=700,PJ_MANAGED,PJ_CLONE,PJ_TITLE,PJ_PATH,PJ_URL,PJ_REVIEW,PJ_PULL };
static void projectAction(Page *p,int code){
    json_t *a=p->args;
    if(code==W_ADD){showPage(PROJECT_ADD,NULL);return;}
    if(code==W_PROJECT_SETTINGS){
        int i=NUM(a,"project");
        if(i<0||i>=nproj||strcmp(projs[i].id,str(a,"projectId"))){
            strcpy(status,"Load the project first");return;
        }
        Proj *pr=&projs[i];
        showPage(PROJECT_OPTIONS,json_pack("{s:s,s:s,s:s,s:b,s:b,s:b}",
            "projectId",pr->id,"title",pr->title,"root",json_is_string(pr->root)?json_string_value(pr->root):"",
            "pinned",pr->pinned,"archived",pr->archived,"autoPull",pr->autoPull));
        return;
    }
    if((code!=W_RENAME&&code!=W_FORK)||!*str(a,"threadId"))return;
    if(!keyboard(code==W_FORK?"Fork title":"Rename thread",str(a,"title")))return;
    showPage(PROJECT_ACTIONS,json_pack("{s:i,s:s,s:s,s:s,s:s}","mode",code,"projectId",str(a,"projectId"),
        "threadId",str(a,"threadId"),"source",str(a,"title"),"title",entry));
}
static void projectPageRows(Page *p){
    json_t *a=p->args;
    int mode=NUM(a,"mode");
    if(p->kind==PROJECT_ADD){
        rowName(p,"Add project","");
        action(PJ_FOLDER,"Add existing folder");
        action(PJ_MANAGED,"New managed repository");
        action(PJ_CLONE,"Clone repository");
    }else if(p->kind==PROJECT_OPTIONS){
        rowName(p,"Project settings","");
        action(W_RENAME,"Rename project");
        action(W_PIN,IS(a,"pinned")?"Unpin project":"Pin project");
        action(PJ_PULL,IS(a,"autoPull")?"Disable auto-pull":"Enable auto-pull");
        action(W_ARCHIVE,IS(a,"archived")?"Unarchive project":"Archive project");
    }else{
        bool fork=mode==W_FORK,clone=mode==PJ_CLONE;
        rowName(p,fork?"Fork thread":mode==W_RENAME?"Rename thread":clone?"Clone repository":
            mode==PJ_MANAGED?"New repository":IS(a,"cloned")?"Clone complete":"Add folder","");
        if(clone)option(PJ_URL,0,"Remote URL",str(a,"remoteUrl"),NULL);
        else option(PJ_TITLE,0,"Title",str(a,"title"),NULL);
        if((clone||mode==PJ_FOLDER)&&!IS(a,"cloned"))
            option(PJ_PATH,0,clone?"Destination":"Folder",str(a,"path"),NULL);
        action(PJ_REVIEW,clone?"Review clone":mode==PJ_FOLDER?"Review registration":
            mode==PJ_MANAGED?"Review creation":fork?"Review fork":"Review rename");
    }
    action(W_BACK,IS(a,"cloned")?"Done without registering":"Back");
}
static void projectPageText(Page *p){
    json_t *a=p->args;
    int mode=NUM(a,"mode"),code=options[sel].code;
    if(p->kind==PROJECT_ADD){
        note(options[sel].label,EMPHASIS);gap();
        if(code==PJ_FOLDER)note("Register a folder that already exists on the T3 host.",PLAIN);
        if(code==PJ_MANAGED)note("T3 chooses the folder and creates a Git repository with a README and icon.",PLAIN);
        if(code==PJ_CLONE)note("Clone into a new or empty folder on the host. Register it separately afterwards.",PLAIN);
        return;
    }
    if(p->kind==PROJECT_OPTIONS){
        note(str(a,"title"),EMPHASIS);note(str(a,"root"),PLAIN);gap();
        pair("Pinned",IS(a,"pinned")?"Yes":"No");pair("Auto-pull",IS(a,"autoPull")?"On":"Off");
        pair("Archived",IS(a,"archived")?"Yes":"No");return;
    }
    if(IS(a,"cloned"))note("Cloned successfully. Registration is optional.",EMPHASIS);
    if(p->kind==PROJECT_ACTIONS){
        note(str(a,"source"),FADED);
        if(mode==W_FORK)note("Copy the latest stable context. No run starts.",PLAIN);
    }
    note(str(a,"title"),EMPHASIS);note(str(a,"remoteUrl"),PLAIN);note(str(a,"path"),PLAIN);gap();
    if(mode==PJ_CLONE)note("Use a remote URL without credentials and a new or empty destination.",FADED);
    else if(mode==PJ_FOLDER&&!IS(a,"cloned"))note("Use the full folder path on the T3 host.",FADED);
    note("A selects. B goes back.",FADED);
}
static void projectPagePick(Page *p,int code,int arg,int delta){
    (void)arg;(void)delta;
    json_t *a=p->args;
    int mode=NUM(a,"mode");
    if(code==W_BACK){previousPage();return;}
    if(code==PJ_FOLDER||code==PJ_MANAGED||code==PJ_CLONE){
        showPage(NEW_PROJECT_PATH,json_pack("{s:i}","mode",code));return;
    }
    if(p->kind==PROJECT_OPTIONS){
        const char *key=code==W_PIN?"pinned":code==PJ_PULL?"autoPull":"archived";
        const char *preview=code==W_ARCHIVE?"Threads and files are kept.":str(a,"root");
        json_t *args=json_pack("{s:s}","projectId",str(a,"projectId"));
        if(code==W_RENAME){
            if(!keyboard("Rename project",str(a,"title"))||!entry[strspn(entry," \t\r\n")]){
                json_decref(args);return;
            }
            putString(args,"title",entry);preview=entry;
        }else json_object_set_new(args,key,json_boolean(!IS(a,key)));
        confirmWrite("t3_project_update",args,options[sel].label,str(a,"title"),preview,true);
        return;
    }
    if(code==PJ_TITLE||code==PJ_PATH||code==PJ_URL){
        const char *key=code==PJ_TITLE?"title":code==PJ_PATH?"path":"remoteUrl";
        if(keyboard(code==PJ_TITLE?"Title":code==PJ_PATH?"Full path on host":"Remote URL",str(a,key))){
            putString(a,key,entry);p->scroll=0;
        }
        return;
    }
    if(code!=PJ_REVIEW)return;
    const char *name=str(a,"title"),*path=str(a,"path"),*url=str(a,"remoteUrl");
    const char *required=mode==PJ_CLONE?url:name;
    if(!required[strspn(required," \t\r\n")]||((mode==PJ_FOLDER||mode==PJ_CLONE)&&!path[strspn(path," \t\r\n")])){
        strcpy(status,"Fill in all fields first");return;
    }
    if(p->kind==PROJECT_ACTIONS){
        bool fork=mode==W_FORK;
        confirmWrite(fork?"t3_thread_transfer":"t3_thread_update",
            json_pack("{s:s,s:s,s:s}","threadId",str(a,"threadId"),"action",fork?"fork":"rename","title",name),
            fork?"Fork thread":"Rename thread",str(a,"source"),name,true);
    }else if(mode==PJ_CLONE){
        confirmWrite("t3_project_clone",json_pack("{s:s,s:s}","remoteUrl",url,"destinationPath",path),
            "Clone into folder",url,path,true);
    }else if(mode==PJ_FOLDER){
        confirmWrite("t3_project_create",json_pack("{s:s,s:s}","title",name,"workspaceRoot",path),
            "Register folder",path,name,true);
    }else if(mode==PJ_MANAGED){
        confirmWrite("t3_project_create",json_pack("{s:s}","title",name),"Create repository",name,
            "T3 creates a managed Git repository with a README and icon and attempts the first commit.",true);
    }
}
static void projectPageSaved(const Remote *r){
    const char *name=str(r->args,"title");
    if(!strcmp(r->tag,"t3_project_clone")){
        const char *path=str(r->value,"cwd");
        if(!*path)path=str(r->args,"destinationPath");
        const char *base=path;
        for(const char *s=path;*s;s++)if((*s=='/'||*s=='\\')&&s[1])base=s+1;
        json_t *a=json_pack("{s:i,s:s,s:s,s:b}","mode",PJ_FOLDER,"path",path,"title",base,"cloned",1);
        popPage();popPage();showPage(NEW_PROJECT_PATH,a);return;
    }
    if(!strcmp(r->tag,"t3_thread_transfer")){
        const char *id=str(r->value,"targetThreadId");
        if(*id){
            /* openCreated clears the page stack before looking up the project. */
            json_t *source=json_incref(stack[depth-2].args);
            openCreated(str(source,"projectId"),id,name);
            json_decref(source);return;
        }
        leaveOverlay();strcpy(status,"Check threads for the fork");return;
    }
    bool rename=!strcmp(r->tag,"t3_thread_update");
    if(rename&&!strcmp(thread,str(r->args,"threadId")))COPY(title,name);
    if(*name&&*project&&!strcmp(project,str(r->args,"projectId")))COPY(projectTitle,name);
    leaveOverlay();inboxFetched=0;
    if(rename)refresh();
    else{chooseTab(PROJECT_TAB);loadProjects(false);}
    if(*str(r->value,"commitError"))showPage(RESULT,json_pack("{s:s,s:s}","title","Created without first commit","body",str(r->value,"commitError")));
    else if(!*status)strcpy(status,"Saved");
}
