/* Keep UI state out of wire payloads. The context owns the thread identity,
   the overview owns the status snapshot, and editors own their selections. */
enum {
    SC_FILE=300,SC_COMMIT,SC_REFS,SC_NEW,SC_REF,SC_WORKTREE,SC_SWITCH,SC_PULL,SC_PUSH,
    SC_RANGE,SC_LOG,SC_REV,SC_REFRESH,SC_SPACE,SC_MESSAGE,SC_FEATURE,SC_SEND,SC_BOTH,
    SC_TOGGLE,SC_ALL,SC_NEXT,SC_PREV,SC_FILTER,SC_CLEAR,SC_BACK
};
static json_t *sourceCwd(const char *cwd){return json_pack("{s:s}","cwd",cwd);}
static bool resolveCheckout(json_t *context){
    const char *id=str(context,"threadId");
    if(*id){
        json_t *reply=NULL,*info=IS(context,"open")?conversationInfo:NULL;
        if(!GET(info,"worktreePath")){
            reply=rpc("t3_thread_read",json_pack("{s:s,s:s,s:i,s:i}","threadId",id,"view","messages","limit",1,"runLimit",1));
            info=GET(reply,"thread");
        }
        if(!GET(info,"worktreePath")){
            json_decref(reply);strcpy(status,"Cannot verify thread checkout");return false;
        }
        json_object_set(context,"sourceTree",GET(info,"worktreePath"));
        if(GET(info,"branch"))json_object_set(context,"sourceBranch",GET(info,"branch"));
        if(*str(info,"worktreePath"))putString(context,"cwd",str(info,"worktreePath"));
        else if(GET(context,"project")){
            int project=NUM(context,"project");
            if(project>=0&&project<nproj&&!strcmp(projs[project].id,str(context,"projectId"))&&json_is_string(projs[project].root))
                json_object_set(context,"cwd",projs[project].root);
        }
        json_decref(reply);
    }
    if(!*str(context,"cwd")){strcpy(status,"No checkout path for this project");return false;}
    return true;
}
static void sourcePageOpen(int kind,json_t *context){
    if(resolveCheckout(context))fetchPage(kind,"vcs.refreshStatus",sourceCwd(str(context,"cwd")));
}
static void sourceStats(char *buf,size_t len,json_t *v){
    snprintf(buf,len,"+%d  -%d",GET(v,"additions")?NUM(v,"additions"):NUM(v,"insertions"),NUM(v,"deletions"));
}
static void sourceFileRows(Page *p,json_t *files){
    int n=(int)json_array_size(files);
    if(p->index>=n)p->index=n?((n-1)/100)*100:0;
    if(p->index)action(SC_PREV,"Previous files");
    for(int i=p->index;i<n&&i<p->index+100;i++){
        json_t *f=json_array_get(files,i);
        char stats[48];sourceStats(stats,sizeof stats,f);
        bool edit=p->kind==LOCAL_COMMIT;
        option(edit?SC_TOGGLE:SC_FILE,i,str(f,"path"),edit?(inList(GET(p->args,"filePaths"),str(f,"path"))?"Yes":"No"):stats,
               edit?stats:str(f,"changeType"));
    }
    if(p->index+100<n)action(SC_NEXT,"More files");
}
static void sourcePageRows(Page *p){
    json_t *d=p->data,*a=p->args,*tree=GET(d,"workingTree"),*files=GET(tree,"files"),*v;
    size_t i;
    switch(p->kind){
    case CHANGES:case BRANCHES:
        rowName(p,p->kind==CHANGES?"Local changes":"Branches & worktrees","");
        if(GET(d,"outcome")){action(SC_REFRESH,"Refresh checkout");break;}
        if(!IS(d,"isRepo"))break;
        if(p->kind==BRANCHES){
            action(SC_REFS,"Browse branches & worktrees");
            action(SC_NEW,"Create and switch branch");
            if(*str(d,"refName"))action(SC_WORKTREE,"New worktree from current branch");
        }
        if(json_array_size(files)&&!IS(tree,"filesOmitted"))action(SC_COMMIT,"Choose files & commit");
        if(IS(d,"hasPrimaryRemote")&&*str(d,"refName")){
            action(SC_PULL,"Pull latest");
            action(SC_PUSH,"Push branch");
        }
        if(p->kind==CHANGES)action(SC_REFS,"Compare or switch branch");
        action(SC_RANGE,"Branch changes");
        action(SC_LOG,"Branch commits");
        sourceFileRows(p,files);
        break;
    case LOCAL_REFS:
        rowName(p,"Choose a branch","Search");
        option(SC_FILTER,0,"Search branches",str(a,"query"),NULL);
        if(*str(a,"query"))action(SC_CLEAR,"Clear search");
        if(NUM(a,"cursor"))action(SC_PREV,"Previous branches");
        EACH(GET(d,"refs"),i,v)
            option(SC_REF,i,str(v,"name"),IS(v,"current")?"Current":IS(v,"isRemote")?"Remote":
                *str(v,"worktreePath")?"In use":IS(v,"isDefault")?"Default":"Local",str(v,"worktreePath"));
        if(json_is_integer(GET(d,"nextCursor")))action(SC_NEXT,"More branches");
        break;
    case LOCAL_TREE:
        rowName(p,"Branch actions","");
        if(!IS(a,"current")&&!*str(a,"worktreePath"))action(SC_SWITCH,"Switch to this branch");
        action(SC_WORKTREE,"New worktree from here");
        if(!IS(a,"current")){
            action(SC_RANGE,"Compare checkout with branch");
            action(SC_LOG,"Commits since branch");
        }
        break;
    case LOCAL_COMMIT:{
        int n=(int)json_array_size(GET(a,"filePaths"));
        char countText[32];snprintf(countText,sizeof countText,"%d / %d",n,(int)json_array_size(files));
        rowName(p,"Commit changes","Message");
        option(SC_MESSAGE,0,"Commit message",*str(a,"commitMessage")?"Edit":"Auto",str(a,"commitMessage"));
        option(SC_FEATURE,0,"New feature branch",IS(a,"featureBranch")?"Yes":"No",NULL);
        if(n){
            action(SC_SEND,"Review commit");
            if(IS(d,"hasPrimaryRemote"))action(SC_BOTH,"Review commit & push");
        }
        option(SC_ALL,0,n?"Clear selection":"Select all",countText,NULL);
        sourceFileRows(p,files);
        break;
    }
    case LOCAL_DIFF:
        if(GET(d,"commits")){
            rowName(p,"Branch commits","");
            EACH(GET(d,"commits"),i,v)if(canAdd())option(SC_REV,i,str(v,"subject"),NULL,str(v,"sha"));
        }else{
            rowName(p,GET(a,"file")?"File patch":"Changed files","");
            option(SC_SPACE,0,"Ignore whitespace",IS(a,"ignoreWhitespace")?"Yes":"No",NULL);
            if(!GET(a,"file"))sourceFileRows(p,GET(json_array_get(GET(d,"sources"),0),"files"));
        }
        break;
    }
    if(!optionCount&&!waiting())action(SC_BACK,"Back");
}
static void sourcePageText(Page *p){
    json_t *a=p->args,*d=p->data,*v,*tree=GET(d,"workingTree");
    int code=sel<optionCount?options[sel].code:0,arg=sel<optionCount?options[sel].arg:0;
    size_t i;char stats[80];
    if(p->kind==LOCAL_TREE||p->kind==LOCAL_REFS){
        v=p->kind==LOCAL_TREE?a:json_array_get(GET(d,"refs"),arg);
        if(p->kind==LOCAL_REFS){
            countPair("Matching branches",NUM(d,"totalCount"));
            pair("Search",str(a,"query"));
            if(code!=SC_REF)return;
        }
        note(str(v,"name"),EMPHASIS);pair("Checkout",str(v,"worktreePath"));pair("Upstream",str(v,"upstreamRef"));
        if(IS(v,"current"))note("Already checked out here.",FADED);
        else if(*str(v,"worktreePath"))note("This branch is in another checkout.",FADED);
        if(code==SC_WORKTREE)note("Creates a new branch in its own directory.",PLAIN);
        return;
    }
    if(p->kind==LOCAL_DIFF){
        pair("Base",str(a,"baseRef"));pair("Commit",str(a,"commitSha"));
        if(GET(d,"commits")){
            if(!json_array_size(GET(d,"commits")))note("No commits in this range.",FADED);
            if(IS(d,"truncated")||json_array_size(GET(d,"commits"))>MAX_OPTIONS)note("Showing recent commits only.",FADED);
            v=json_array_get(GET(d,"commits"),arg);
            note(str(v,"subject"),EMPHASIS);note(str(v,"sha"),CODE_LINE);note(str(v,"committedAt"),FADED);
            return;
        }
        if(IS(d,"incomplete"))note("Partial preview",REMOVED);
        if(!json_array_size(GET(d,"sources")))note("No differences to show.",FADED);
        EACH(GET(d,"sources"),i,v){
            note(str(v,"title"),EMPHASIS);
            if(IS(v,"truncated"))note("Patch truncated by the server.",REMOVED);
            if(GET(a,"file")||!json_array_size(GET(v,"files"))){
                note(str(GET(a,"file"),"path"),FADED);
                if(*str(v,"diff"))codeLines(str(v,"diff"),true);
                else note("No text patch available.",FADED);
            }else if(code==SC_FILE){
                json_t *f=json_array_get(GET(v,"files"),arg);
                pair("From",str(f,"previousPath"));note(str(f,"path"),CODE_LINE);
                sourceStats(stats,sizeof stats,f);note(stats,PLAIN);
            }else countPair("Files",(int)json_array_size(GET(v,"files")));
        }
        return;
    }
    note(str(a,"cwd"),FADED);
    if(!d)return;
    if(GET(d,"outcome")){
        note(str(d,"outcome"),EMPHASIS);
        note("Thread metadata unchanged. Refresh to see the checkout.",FADED);
        return;
    }
    if(!IS(d,"isRepo")){note("No repository here.",PLAIN);return;}
    note(*str(d,"refName")?str(d,"refName"):"Detached HEAD",EMPHASIS);
    if(IS(d,"isDefaultRef"))note("Default branch",FADED);
    snprintf(stats,sizeof stats,"%d ahead   %d behind",NUM(d,"aheadCount"),NUM(d,"behindCount"));
    if(IS(d,"hasPrimaryRemote"))note(stats,PLAIN);
    sourceStats(stats,sizeof stats,tree);
    pair(IS(d,"hasWorkingTreeChanges")?"Changes":"Clean checkout",stats);
    if(IS(tree,"filesOmitted"))note("File list incomplete. Refresh before committing.",REMOVED);
    if(code==SC_FILE||code==SC_TOGGLE){gap();note(str(json_array_get(GET(tree,"files"),arg),"path"),CODE_LINE);}
    if(p->kind==LOCAL_COMMIT){
        countPair("Selected",(int)json_array_size(GET(a,"filePaths")));
        if(*str(a,"commitMessage"))note(str(a,"commitMessage"),PLAIN);
        else note("The host will generate a commit message.",FADED);
    }
}
static Page *sourceOverview(void){
    for(int i=depth-1;i>=0;i--)if(stack[i].kind==CHANGES||stack[i].kind==BRANCHES)return &stack[i];
    return NULL;
}
static void sourceId(json_t *args,const char *field){
    static unsigned seq;
    char id[64];snprintf(id,sizeof id,"3ds-git-%llu-%u",(unsigned long long)osGetTime(),++seq);
    putString(args,field,id);
}
static void sourceSelect(json_t *a,json_t *files,bool all){
    json_t *paths=json_array(),*f;size_t i;
    if(all)EACH(files,i,f)json_array_append(paths,GET(f,"path"));
    json_object_set_new(a,"filePaths",paths);
}
static void sourceSubmit(Page *root,Page *p,int code,json_t *ctx){
    const char *branch=str(root->data,"refName"),*cwd=str(root->args,"cwd");
    bool push=code==SC_PUSH;
    json_t *a=push?sourceCwd(cwd):json_deep_copy(p->args);
    if(!a)return;
    putString(a,"action",push?"push":code==SC_BOTH?"commit_push":"commit");
    if(*branch)putString(a,"expectedBranch",branch);
    if(*str(ctx,"threadId"))putString(a,"threadId",str(ctx,"threadId"));
    if(*str(ctx,"projectId"))putString(a,"projectId",str(ctx,"projectId"));
    sourceId(a,"actionId");
    char *paths=push?NULL:json_dumps(GET(a,"filePaths"),JSON_INDENT(1));
    if(!push&&(!paths||!json_array_size(GET(a,"filePaths")))){
        free(paths);json_decref(a);strcpy(status,"Check selected files");return;
    }
    const char *message=push?"Push commits to the configured remote":*str(a,"commitMessage")?str(a,"commitMessage"):"Generate message on host";
    size_t len=strlen(branch)+strlen(message)+(paths?strlen(paths):0)+160;
    char *preview=malloc(len);
    if(preview){
        snprintf(preview,len,"%s%s\n%s\n%s",*branch?branch:"Detached HEAD",IS(a,"featureBranch")?" -> new feature branch":"",
                 message,paths?paths:"");
        confirmWrite("git.runStackedAction",a,push?"Push branch":code==SC_BOTH?"Commit & push":"Commit files",cwd,preview,false);
        free(preview);
    }else{json_decref(a);strcpy(status,"Not enough memory");}
    free(paths);
}
static void sourcePagePick(Page *p,int code,int arg,int delta){
    (void)delta;
    Page *root=sourceOverview(),*context=parentKind(CONTEXT);
    if(code==SC_BACK){previousPage();return;}
    if(!root)return;
    json_t *ctx=context?context->args:NULL,*a=p->args,*d=p->data,*args,*f,*paths=GET(a,"filePaths");
    json_t *files=GET(GET(d,"workingTree"),"files");
    const char *cwd=str(root->args,"cwd"),*ref=p->kind==LOCAL_TREE?str(a,"name"):str(root->data,"refName");
    if(code==-1)code=p->kind==LOCAL_COMMIT?SC_MESSAGE:SC_FILTER;
    switch(code){
    case SC_REFRESH:reloadPage();break;
    case SC_REFS:
        fetchPage(LOCAL_REFS,"vcs.listRefs",json_pack("{s:s,s:i,s:b,s:s}","cwd",cwd,"limit",100,"refresh",1,"refKind","all"));break;
    case SC_NEXT:case SC_PREV:
        if(p->kind!=LOCAL_REFS){p->index+=code==SC_NEXT?100:-100;sel=listY=0;break;}
        putInt(a,"cursor",code==SC_NEXT?NUM(d,"nextCursor"):NUM(a,"cursor")>100?NUM(a,"cursor")-100:0);
        sel=listY=0;reloadPage();break;
    case SC_FILTER:case SC_CLEAR:
        if(code==SC_FILTER){
            if(!keyboard("Find branch",str(a,"query")))break;
            putString(a,"query",entry);
        }else json_object_del(a,"query");
        putInt(a,"cursor",0);sel=listY=0;reloadPage();break;
    case SC_REF:showPage(LOCAL_TREE,json_incref(json_array_get(GET(d,"refs"),arg)));break;
    case SC_NEW:case SC_WORKTREE:case SC_SWITCH:{
        bool create=code==SC_NEW,worktree=code==SC_WORKTREE;
        if((create||worktree)&&!keyboard(worktree?"New worktree branch":"New branch name",""))break;
        const char *target=cwd;
        if(worktree&&GET(ctx,"project")){
            int project=NUM(ctx,"project");
            if(project>=0&&project<nproj&&!strcmp(projs[project].id,str(ctx,"projectId"))&&json_is_string(projs[project].root))
                target=json_string_value(projs[project].root);
        }
        args=sourceCwd(target);putString(args,"refName",create?entry:ref);
        if(create)json_object_set_new(args,"switchRef",json_true());
        if(worktree){putString(args,"newRefName",entry);json_object_set_new(args,"path",json_null());}
        char preview[4500];
        snprintf(preview,sizeof preview,"%s%s%s",worktree?"Base branch\n":create?"Create and check out\n":"Check out\n",
                 create?entry:ref,worktree?"\nNew branch in host-selected directory\n":"");
        if(worktree)snprintf(preview+strlen(preview),sizeof preview-strlen(preview),"%s",entry);
        confirmWrite(worktree?"vcs.createWorktree":create?"vcs.createRef":"vcs.switchRef",args,
                     worktree?"Create worktree":create?"Create branch":"Switch branch",target,preview,false);
        break;
    }
    case SC_PULL:confirmWrite("vcs.pull",sourceCwd(cwd),"Pull latest",cwd,ref,false);break;
    case SC_PUSH:case SC_SEND:case SC_BOTH:sourceSubmit(root,p,code,ctx);break;
    case SC_COMMIT:{
        int was=depth;
        args=sourceCwd(cwd);sourceSelect(args,files,true);
        showPage(LOCAL_COMMIT,args);
        if(depth>was){currentPage()->data=json_incref(d);renderPage();}
        break;
    }
    case SC_MESSAGE:
        if(keyboard("Commit message",str(a,"commitMessage")))putString(a,"commitMessage",entry);
        break;
    case SC_FEATURE:json_object_set_new(a,"featureBranch",json_boolean(!IS(a,"featureBranch")));break;
    case SC_ALL:sourceSelect(a,files,!json_array_size(paths));break;
    case SC_TOGGLE:{
        f=json_array_get(files,arg);
        size_t i;json_t *path;
        EACH(paths,i,path)if(!strcmp(json_string_value(path),str(f,"path")))break;
        if(i<json_array_size(paths))json_array_remove(paths,i);
        else json_array_append(paths,GET(f,"path"));
        break;
    }
    case SC_LOG:case SC_RANGE:case SC_REV:
        args=sourceCwd(cwd);
        if(p->kind==LOCAL_TREE)putString(args,"baseRef",ref);
        if(code==SC_REV)putString(args,"commitSha",str(json_array_get(GET(d,"commits"),arg),"sha"));
        if(code==SC_RANGE)putString(args,"sourceKind","branch-range");
        if(code!=SC_LOG)json_object_set_new(args,"metadataOnly",json_true());
        fetchPage(LOCAL_DIFF,code==SC_LOG?"review.getBranchCommits":"review.getDiffPreview",args);break;
    case SC_FILE:{
        json_t *src=json_array_get(GET(d,"sources"),0);
        f=json_array_get(src?GET(src,"files"):files,arg);
        args=src?json_copy(a):sourceCwd(cwd);
        json_object_del(args,"metadataOnly");
        if(!src)putString(args,"sourceKind","working-tree");
        if(GET(src,"mergeBase"))json_object_set(args,"mergeBase",GET(src,"mergeBase"));
        json_t *file=json_pack("{s:s,s:s,s:O}","path",str(f,"path"),"sourceKind",src?str(src,"kind"):"working-tree",
                               "previousPath",GET(f,"previousPath")?GET(f,"previousPath"):json_null());
        if(GET(f,"changeType"))json_object_set(file,"changeType",GET(f,"changeType"));
        json_object_set_new(args,"file",file);
        fetchPage(LOCAL_DIFF,"review.getDiffPreview",args);break;
    }
    case SC_SPACE:json_object_set_new(a,"ignoreWhitespace",json_boolean(!IS(a,"ignoreWhitespace")));reloadPage();break;
    }
}
static void sourcePageSaved(const Remote *r){
    Page *root=sourceOverview(),*context=parentKind(CONTEXT);
    json_t *ctx=context?context->args:NULL,*result=GET(r->value,"result");
    if(!result)result=r->value;
    json_t *tree=GET(result,"worktree"),*commit=GET(result,"commit"),*push=GET(result,"push");
    bool metadata=!strcmp(r->tag,"orchestration.dispatchCommand");
    const char *ref=tree?str(tree,"refName"):GET(result,"branch")?str(GET(result,"branch"),"name"):str(result,"refName");
    char summary[4608];
    if(metadata){
        if(*str(r->args,"worktreePath")){
            json_object_set(ctx,"cwd",GET(r->args,"worktreePath"));
            json_object_set(ctx,"sourceTree",GET(r->args,"worktreePath"));
        }
        json_object_set(ctx,"sourceBranch",GET(r->args,"branch"));
        strcpy(summary,"Thread checkout updated");
    }else if(tree)snprintf(summary,sizeof summary,"Created %s\n%s",ref,str(tree,"path"));
    else if(commit||push)snprintf(summary,sizeof summary,"%s  %s  %s",str(GET(result,"toast"),"title"),
        ref,str(commit,"commitSha"));
    else snprintf(summary,sizeof summary,"%s  %s",!strcmp(str(result,"status"),"skipped_up_to_date")?"Already up to date":
        !strcmp(r->tag,"vcs.pull")?"Pulled":"Checked out",ref);
    previousPage();
    if(!root)return;
    while(currentPage()!=root)popPage();
    sel=listY=root->selection=root->y=root->scroll=0;
    json_decref(root->data);root->data=NULL;
    if(metadata)json_object_set(root->args,"cwd",GET(ctx,"cwd"));
    bool sync=!metadata&&*ref&&*str(ctx,"threadId")&&strcmp(r->tag,"vcs.pull");
    if(sync){
        json_t *cmd=json_pack("{s:s,s:s,s:s}","type","thread.metadata.update","threadId",str(ctx,"threadId"),"branch",ref);
        sourceId(cmd,"commandId");
        if(GET(ctx,"sourceTree"))json_object_set(cmd,"expectedWorktreePath",GET(ctx,"sourceTree"));
        if(GET(ctx,"sourceBranch"))json_object_set(cmd,"expectedBranch",GET(ctx,"sourceBranch"));
        if(tree)json_object_set(cmd,"worktreePath",GET(tree,"path"));
        root->data=json_pack("{s:s}","outcome",summary);
        renderPage();
        confirmWrite("orchestration.dispatchCommand",cmd,"Update thread checkout",str(ctx,"title"),summary,false);
    }else{
        reloadPage();
        if(tree)snprintf(status,sizeof status,"Created %.84s",ref);
        else snprintf(status,sizeof status,"%.90s",*summary?summary:"Git action complete");
    }
}
