/* The device RPC creates a ready PR for the current checkout. The MCP
   create tool requires an invocation-bound thread, not a threadId argument. */
enum { PC_PROJECT=900,PC_CURRENT,PC_TREES,PC_TREE,PC_MORE,PC_PREV,PC_LOG,PC_REVIEW,PC_BACK };

static void prCreateOpen(json_t *optionalContext){
    if(!optionalContext){showPage(PR_PROJECT,NULL);return;}
    json_t *ctx=json_copy(optionalContext);
    if(!ctx)return;
    if(*str(ctx,"threadId")){
        /* Never fall back to a previously cached worktree when the thread moves. */
        json_object_del(ctx,"cwd");
        for(int j=0;j<nproj;j++)if(!strcmp(projs[j].id,str(ctx,"projectId"))){
            putInt(ctx,"project",j);break;
        }
        json_object_del(ctx,"sourceBranch");
        json_object_set_new(ctx,"open",json_false());
    }
    if(resolveCheckout(ctx))showPage(PR_CREATE,ctx);
    else json_decref(ctx);
}

static const char *prBlock(Page *p){
    json_t *d=p->data;
    Page *ctx=parentKind(PR_CREATE);
    Page *trees=parentKind(PR_BASE);
    json_t *selected=trees?json_array_get(GET(trees->data,"refs"),trees->index):NULL;
    const char *expected=trees?str(selected,"name"):str(ctx?ctx->args:NULL,"sourceBranch");
    if(trees&&!*expected)return "Select the branch again.";
    if(!ctx||*p->error||!d||IS(d,"omitted"))return "Refresh to verify the checkout.";
    if(!IS(d,"isRepo"))return "No repository at this path.";
    if(!*str(d,"refName"))return "Detached HEAD. Check out a branch first.";
    if(*expected&&strcmp(expected,str(d,"refName")))return "Checkout changed. Go back and select the branch again.";
    if(!IS(d,"hasPrimaryRemote"))return "Configure a remote first.";
    if(IS(d,"isDefaultRef"))return "Select a feature branch instead of the default branch.";
    return NULL;
}
static void prCreateRows(Page *p){
    size_t i;json_t *v;
    switch(p->kind){
    case PR_PROJECT:
        rowName(p,"Choose a project","");
        for(int j=0;j<nproj;j++)if(json_is_string(projs[j].root))
            option(PC_PROJECT,j,projs[j].title,NULL,json_string_value(projs[j].root));
        break;
    case PR_CREATE:
        rowName(p,"New pull request","");
        action(PC_CURRENT,"Check current branch");
        if(!*str(p->args,"threadId"))action(PC_TREES,"Choose a checked-out branch");
        break;
    case PR_BASE:
        rowName(p,"Checked-out branches","");
        if(NUM(p->args,"cursor"))action(PC_PREV,"Previous branches");
        if(!*p->error)EACH(GET(p->data,"refs"),i,v)
            if(!IS(v,"isRemote")&&*str(v,"name")&&(IS(v,"current")||*str(v,"worktreePath")))
                option(PC_TREE,i,str(v,"name"),IS(v,"current")?"Current":"Worktree",str(v,"worktreePath"));
        if(json_is_integer(GET(p->data,"nextCursor")))action(PC_MORE,"More branches");
        break;
    case PR_ACTIONS:
        if(p->command&&!strcmp(p->command,"review.getBranchCommits")){
            rowName(p,"Branch commits","");
            EACH(GET(p->data,"commits"),i,v)option(PC_BACK,i,str(v,"subject"),NULL,str(v,"sha"));
        }else{
            rowName(p,"Review branch","");
            if(!prBlock(p)){
                action(PC_LOG,"Preview branch commits");
                action(PC_REVIEW,"Review PR creation");
            }
        }
        break;
    }
    if(!optionCount&&!waiting())action(PC_BACK,"Back");
}
static const char prEffects[]=
    "T3 may push all committed changes, set the upstream and run push hooks. "
    "Pushes use the configured remote. No commit, branch switch or new worktree. Uncommitted edits stay local.\n"
    "T3 chooses the base and generates the title and body for a ready PR, or returns an existing PR. "
    "A push can succeed even if PR creation fails.";
static void prCreateText(Page *p){
    int code=sel<optionCount?options[sel].code:0,arg=sel<optionCount?options[sel].arg:0;
    json_t *d=p->data;
    if(p->kind==PR_PROJECT){
        if(code==PC_PROJECT){note(projs[arg].title,EMPHASIS);note(json_string_value(projs[arg].root),PLAIN);}
        else note("No projects with checkout paths loaded.",FADED);
        return;
    }
    note(str(p->args,"cwd"),FADED);
    if(p->kind==PR_CREATE){
        note(str(p->args,"title"),EMPHASIS);pair("Thread branch",str(p->args,"sourceBranch"));
        note("Use an existing checkout. Switch branches in Branches & worktrees first if needed.",PLAIN);
    }else if(p->kind==PR_BASE){
        note("Only branches in existing checkouts are shown.",PLAIN);
        if(code==PC_TREE){
            json_t *v=json_array_get(GET(d,"refs"),arg);
            note(str(v,"name"),EMPHASIS);note(str(v,"worktreePath"),PLAIN);
        }
    }else if(p->command&&!strcmp(p->command,"review.getBranchCommits")){
        json_t *v=json_array_get(GET(d,"commits"),arg);
        note("Comparison range chosen by T3. The final PR base may differ.",FADED);
        note(v?str(v,"subject"):"No commits to show.",EMPHASIS);note(str(v,"sha"),CODE_LINE);
        if(IS(d,"truncated")||json_array_size(GET(d,"commits"))>MAX_OPTIONS)note("Partial list.",REMOVED);
    }else{
        note(str(d,"refName"),EMPHASIS);
        const char *why=prBlock(p);
        if(why){note(why,REMOVED);return;}
        countPair("Ahead",NUM(d,"aheadCount"));countPair("Behind",NUM(d,"behindCount"));
        if(IS(d,"hasWorkingTreeChanges"))note("Local edits excluded.",REMOVED);
        if(!strcmp(str(GET(d,"pr"),"state"),"open"))pair("Open PR",str(GET(d,"pr"),"title"));
        note(prEffects,PLAIN);
    }
}
static void prCreatePick(Page *p,int code,int arg,int delta){
    (void)delta;
    Page *root=parentKind(PR_CREATE);
    json_t *ctx=root?root->args:NULL,*a=p->args,*d=p->data;
    switch(code){
    case PC_BACK:previousPage();break;
    case PC_PROJECT:{
        if(arg<0||arg>=nproj||!json_is_string(projs[arg].root))break;
        json_t *projectCtx=json_pack("{s:s,s:s,s:O,s:i}","projectId",projs[arg].id,"title",projs[arg].title,
                                     "cwd",projs[arg].root,"project",arg);
        if(projectCtx){prCreateOpen(projectCtx);json_decref(projectCtx);}
        break;
    }
    case PC_CURRENT:
        fetchPage(PR_ACTIONS,"vcs.refreshStatus",sourceCwd(str(ctx,"cwd")));break;
    case PC_TREES:
        fetchPage(PR_BASE,"vcs.listRefs",json_pack("{s:s,s:s,s:i,s:b}","cwd",str(ctx,"cwd"),"refKind","local","limit",100,"refresh",1));break;
    case PC_MORE:case PC_PREV:
        putInt(a,"cursor",code==PC_MORE?NUM(d,"nextCursor"):NUM(a,"cursor")>100?NUM(a,"cursor")-100:0);
        sel=listY=0;reloadPage();break;
    case PC_TREE:{
        json_t *v=json_array_get(GET(d,"refs"),arg);
        const char *cwd=IS(v,"current")?str(ctx,"cwd"):str(v,"worktreePath");
        if(!*cwd||!*str(v,"name"))break;
        p->index=arg;
        fetchPage(PR_ACTIONS,"vcs.refreshStatus",sourceCwd(cwd));break;
    }
    case PC_LOG:fetchPage(PR_ACTIONS,"review.getBranchCommits",sourceCwd(str(a,"cwd")));break;
    case PC_REVIEW:{
        if(prBlock(p))break;
        const char *head=str(d,"refName"),*cwd=str(a,"cwd");
        json_t *payload=json_pack("{s:s,s:s,s:s}","cwd",cwd,"expectedBranch",head,"action","create_pr");
        if(!payload)break;
        sourceId(payload,"actionId");
        if(*str(ctx,"projectId"))json_object_set(payload,"projectId",GET(ctx,"projectId"));
        if(*str(ctx,"threadId"))json_object_set(payload,"threadId",GET(ctx,"threadId"));
        size_t len=strlen(head)+sizeof prEffects+180;
        char *preview=malloc(len);
        if(!preview){json_decref(payload);strcpy(status,"Not enough memory");break;}
        snprintf(preview,len,"Head: %s\n%s%s",head,*str(ctx,"threadId")?"T3 may use thread history for PR text.\n":"",prEffects);
        confirmWrite("git.runStackedAction",payload,"Open pull request",cwd,preview,false);
        free(preview);break;
    }
    }
}
static void prCreateSaved(const Remote *r){
    json_t *result=GET(r->value,"result"),*pr=GET(result,"pr");
    const char *state=str(pr,"status");
    const char *heading=!strcmp(state,"opened_existing")?"Existing pull request":
        !strcmp(state,"created")?"Pull request created":"Check PR status";
    char body[2048];
    snprintf(body,sizeof body,"%s\n%s\n%s\n%s",str(pr,"title"),str(pr,"url"),
        !strcmp(str(GET(result,"push"),"status"),"pushed")?"Branch pushed.":"",
        *str(pr,"url")?"":"Refresh Pull requests before retrying.");
    boards[0].fetched=0;
    while(depth&&(currentPage()->kind==CONFIRM||currentPage()->kind==PR_ACTIONS||
          currentPage()->kind==PR_BASE||currentPage()->kind==PR_CREATE||currentPage()->kind==PR_PROJECT))popPage();
    if(depth){sel=currentPage()->selection;listY=currentPage()->y;}
    showPage(RESULT,json_pack("{s:s,s:s}","title",heading,"body",body));
}
