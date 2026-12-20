/* Pull requests and issues use the same list conventions, but different
   repository identities and capabilities. Keep exact references in JSON.
   Human-readable titles must never be used to address a write. */
typedef struct {
    json_t *response,*filter;
    int start;
    u64 fetched;
    char error[96];
    bool more,partial;
} TicketList;
static TicketList boards[2];
static bool issues(void){return tab==ISSUE_TAB;}
static TicketList *board(void){return &boards[issues()];}
static const char *ticketTitle(void){return issues()?"Issues":"Pull requests";}
static const char *scopeField(void){return issues()?"scope":"repository";}
static const char *listState[]={"open","closed","all","merged"};
static const char *stateLabel[]={"Open","Closed","All states","Merged"};
static const char *involvement[2][4]={{"all","reviewing","authored",NULL},{"all","assigned","authored","mentioned"}};
static const char *myFilter[2][4]={{"Everyone","Reviewing","Authored",NULL},{"Everyone","Assigned","Authored","Mentioned"}};
static int wordIndex(const char *s,const char *const *items,int n){
    for(int i=0;i<n;i++)if(!strcmp(s,items[i]))return i;
    return 0;
}
static void releaseTickets(void){
    for(int i=0;i<2;i++){
        json_decref(boards[i].response);json_decref(boards[i].filter);
        memset(&boards[i],0,sizeof boards[i]);
    }
}
static json_t *ticketFilter(void){
    TicketList *b=board();
    if(!b->filter)b->filter=json_pack("{s:s,s:s,s:i}","state","open","involvement","all","limit",12);
    return b->filter;
}
static int filterState(void){return wordIndex(str(ticketFilter(),"state"),listState,issues()?3:4);}
static int filterWho(void){return wordIndex(str(ticketFilter(),"involvement"),involvement[issues()],issues()?4:3);}
static json_t *tickets(void){return GET(board()->response,"entries");}
static json_t *ticketAt(int n){return json_array_get(tickets(),n);}
static json_t *ticketRef(json_t *item){
    if(issues())return json_pack("{s:s,s:s,s:s,s:s,s:s}","projectId",str(item,"projectId"),
        "tracker",str(item,"tracker"),"host",str(item,"host"),"scope",str(item,"scope"),"key",str(item,"key"));
    return json_pack("{s:s,s:s,s:s,s:i}","projectId",str(item,"projectId"),"host",str(item,"host"),
                     "repository",str(item,"repository"),"number",NUM(item,"number"));
}
static void fetchTickets(bool more){
    TicketList *b=board();b->error[0]=0;
    json_t *args=json_deep_copy(ticketFilter());
    b->more=more;
    if(more)json_object_set(args,"cursors",GET(b->response,"nextCursors"));
    else if(issues()&&b->response)json_object_set_new(args,"refresh",json_true());
    request(issues()?"issues.list":"pullRequests.list",args,false);
}
static void enterTickets(void){
    if(!board()->response||osGetTime()>board()->fetched+90000)fetchTickets(false);
}
static void buildTickets(void){
    int n=(int)json_array_size(tickets());
    for(int i=0;i<n;i++)rowv[nrows++]=(Row){R_TICKET,0,i};
    if(json_object_size(GET(board()->response,"nextCursors"))&&n<2000)rowv[nrows++]=(Row){R_NEXT,0,0};
}
static int orderTickets(const void *l,const void *r){
    const char *k=!strcmp(str(ticketFilter(),"sort"),"created")?"createdAt":"updatedAt";
    json_t *a=*(json_t *const *)l,*b=*(json_t *const *)r;
    int order=strcmp(str(b,k),str(a,k));
    if(order)return order;
    order=strcmp(str(a,scopeField()),str(b,scopeField()));
    if(order)return order;
    return issues()?strcmp(str(b,"key"),str(a,"key")):NUM(b,"number")-NUM(a,"number");
}
static void receiveTickets(const Remote *r){
    TicketList *b=board();
    json_t *v=r->value;
    if(r->error[0]||!json_is_array(GET(v,"entries"))){
        COPY(b->error,r->error[0]?r->error:"Unexpected list response");
        return;
    }
    json_t *old=sel<(int)json_array_size(tickets())?ticketRef(ticketAt(sel)):NULL;
    json_t *merged=json_array(),*seen=json_object();
    json_t **sorted=calloc(2000,sizeof *sorted);
    if(!sorted){strcpy(b->error,"Not enough memory");json_decref(merged);json_decref(seen);json_decref(old);return;}
    int n=0;b->partial=false;
    for(int j=0;j<2;j++){
        json_t *rows=j?(b->more?tickets():NULL):GET(v,"entries");
        size_t k;json_t *item;
        EACH(rows,k,item){
            const char *url=str(item,"url");
            if(*url&&GET(seen,url))continue;
            if(*url)json_object_set_new(seen,url,json_true());
            if(n>=2000){b->partial=true;break;}
            sorted[n++]=item;
        }
    }
    qsort(sorted,n,sizeof *sorted,orderTickets);
    for(int i=0;i<n;i++){
        json_array_append(merged,sorted[i]);
        if(old){
            json_t *key=ticketRef(sorted[i]);
            if(json_equal(key,old))sel=i;
            json_decref(key);
        }
    }
    free(sorted);json_decref(seen);json_decref(old);
    if(b->more&&!GET(v,"scopes")&&GET(b->response,"scopes"))json_object_set(v,"scopes",GET(b->response,"scopes"));
    json_object_set_new(v,"entries",merged);
    json_decref(b->response);b->response=json_incref(v);b->fetched=osGetTime();
    b->partial|=n>=2000&&json_object_size(GET(v,"nextCursors"));
    if(trackerOpen()){build();ensureVisible();}
}
static void applyFilter(json_t *filter){
    TicketList *b=board();
    json_incref(filter);
    if(view==OVERLAY)leaveOverlay();
    json_decref(b->response);b->response=NULL;
    json_decref(b->filter);b->filter=filter;sel=listY=b->start=0;b->partial=false;
    fetchTickets(false);build();
}
static void trackerShortcut(int key){
    if(key==KEY_X){showPage(FILTERS,json_deep_copy(ticketFilter()));return;}
    if(key==KEY_ZL){
        if(!keyboard("Search or enter * to clear",str(ticketFilter(),"query")))return;
        if(strlen(entry)>200){strcpy(status,"Use up to 200 characters");return;}
        json_t *f=ticketFilter();
        if(!strcmp(entry,"*"))json_object_del(f,"query");else putString(f,"query",entry);
        applyFilter(f);return;
    }
    if(key==KEY_ZR){if(issues())showPage(SCOPE,json_pack("{s:b}","create",1));else prCreateOpen(NULL);return;}
    int size=issues()?3:4;
    putString(ticketFilter(),"state",listState[(filterState()+size+((key&KEY_DLEFT)?-1:1))%size]);
    applyFilter(ticketFilter());
}
static void openTicket(int i){
    json_t *row=ticketAt(i);if(!row)return;
    fetchPage(ITEM,issues()?"issues.detail":"pullRequests.detail",ticketRef(row));
}
static void itemLabel(char *s,size_t cap,json_t *item){
    if(issues())snprintf(s,cap,"%s  %s",str(item,"scope"),str(item,"displayKey"));
    else snprintf(s,cap,"%s  #%d",str(item,"repository"),NUM(item,"number"));
}
static const char *itemState(json_t *item){
    if(issues())return str(GET(item,"state"),"name");
    return IS(item,"isDraft")?"draft":str(item,"state");
}
static const char *const emotes[]={"thumbs-up","thumbs-down","laugh","hooray","confused","heart","rocket","eyes"};
static const char *const reactionGlyphs[]={"👍","👎","😄","🎉","😕","❤️","🚀","👀"};
static const char *const reactionNames[]={"Thumbs up","Thumbs down","Laugh","Hooray","Confused","Heart","Rocket","Eyes"};
static json_t *reactionFor(json_t *item,int j){
    size_t i;json_t *e;
    EACH(GET(item,"reactions"),i,e)if(!strcmp(str(e,"content"),emotes[j]))return e;
    return NULL;
}
static void reactionSummary(json_t *item){
    char row[192]={0};
    for(int j=0;j<8;j++){
        int n=NUM(reactionFor(item,j),"count");
        if(n>0){
            size_t used=strlen(row);
            snprintf(row+used,sizeof row-used,"%s%s %d",used?"    ":"",reactionGlyphs[j],n);
        }
    }
    if(*row){gap();note(row,PLAIN);}
}
static void ticketProse(const char *s){
    /* Shortcodes are a presentation detail. Retain the source for edits. */
    if(!strchr(s,':')){richText(&inspector,s,NULL);return;}
    size_t len=strlen(s);
    char *expanded=len<=512*1024?malloc(4*len+1):NULL;
    if(expanded)expandEmoji(expanded,4*len+1,s);
    richText(&inspector,expanded?expanded:s,NULL);free(expanded);
}
static void itemSummary(json_t *item,bool body){
    char label[260];itemLabel(label,sizeof label,item);
    note(label,EMPHASIS);ticketProse(str(item,"title"));
    const char *author=str(GET(item,"author"),"login");
    snprintf(label,sizeof label,"%s    %s%s    %.10s",itemState(item),*author?"@":"",author,str(item,"updatedAt"));
    note(label,FADED);gap();
    if(!issues()){
        snprintf(label,sizeof label,"%s  ->  %s",str(item,"headBranch"),str(item,"baseBranch"));note(label,PLAIN);
        if(body||NUM(item,"additions")||NUM(item,"deletions")){
            snprintf(label,sizeof label,"+%d    -%d    %s",NUM(item,"additions"),NUM(item,"deletions"),str(item,"mergeability"));
            note(label,EMPHASIS);
        }
        pair("Checks",str(item,"checksState"));pair("Review",str(item,"reviewDecision"));
        namesLine("Reviewers",GET(item,"reviewers"),"login");
    }else{
        namesLine("Assigned",GET(item,"assignees"),"login");countPair("Comments",NUM(item,"commentCount"));
    }
    namesLine("Labels",GET(item,"labels"),"name");
    if(body){gap();ticketProse(*str(item,"body")?str(item,"body"):"No description");reactionSummary(item);}
}
static void threadFromReference(json_t *v){
    Inbox a={0};
    COPY(a.pid,str(v,"projectId"));COPY(a.th.id,str(v,"id"));COPY(a.th.title,str(v,"title"));
    if(!*a.th.id){strcpy(status,"Thread unavailable");return;}
    leaveOverlay();chooseTab(PROJECT_TAB);openInbox(&a);
}
static void workOnItem(json_t *d){
    int p=0;while(p<nproj&&strcmp(projs[p].id,str(d,"projectId")))p++;
    if(p==nproj){strcpy(status,"Open this project on the machine first");return;}
    char draft[1024];
    snprintf(draft,sizeof draft,"%s %s",issues()?"Work on issue":"Review pull request",str(d,"url"));
    if(!keyboard("Start a thread in this project",draft))return;
    leaveOverlay();chooseTab(PROJECT_TAB);launchDraft(p,entry);
}
enum {
    Q_APPLY=1,Q_QUERY,Q_STATE,Q_INVOLVE,Q_PROJECT,Q_LABEL,Q_AUTHOR,Q_CHECK,Q_DRAFT,Q_SORT,Q_CLEAR,Q_CREATE,
    Q_DESCRIPTION,Q_ACTIVITY,Q_CHECKS,Q_PATCH,Q_LINK,Q_WORK,Q_EDIT,Q_COMMENT,Q_REVIEW,Q_LABELS,Q_ASSIGNEES,
    Q_REVIEWERS,Q_ACTION,Q_REACT,Q_TITLE,Q_BODY,Q_CHANGE,Q_SUBMIT,Q_SCOPE,Q_CANDIDATE,Q_SELECT,Q_SEND,
    Q_THREAD,Q_RESOLVE,Q_REPLY,Q_MORE,Q_COMMIT,Q_REVIEW_LINE,Q_OLD,Q_REACTION,Q_STATE_CHANGE,Q_QUESTION,
    Q_DISCUSS,Q_EDIT_COMMENT,Q_OPEN_PR,Q_MERGE,Q_PICK_METHOD,Q_DIFF_FILE,Q_VIEWED,Q_AUDIENCE,Q_ERROR
};
static const char *pickLabel(int code){
    switch(code){
    case Q_REVIEWERS:return "Reviewers";
    case Q_ASSIGNEES:return "Assignees";
    case Q_LABELS:return "Labels";
    default:return "Choices";
    }
}
static json_t *itemData(void){Page *p=parentKind(ITEM);return p?p->data:NULL;}
static json_t *ref(void){Page *p=parentKind(ITEM);return p?json_deep_copy(p->args):json_object();}
static json_t *candidateList(Page *p){
    return GET(p->data,issues()?p->mode==Q_LABELS?"labels":"assignees":"candidates");
}
static const char *choiceName(Page *p,json_t *v){return str(v,p->mode==Q_LABELS?"name":"login");}
static bool chosen(Page *p,json_t *v){
    if(!issues())return IS(v,"isApplied")||IS(v,"isRequested");
    size_t i;json_t *it;
    EACH(GET(itemData(),p->mode==Q_LABELS?"labels":"assignees"),i,it)
        if(!strcmp(choiceName(p,v),choiceName(p,it)))return true;
    return false;
}
static json_t *discussionList(Page *p){
    return GET(p->data,"comments");
}
static json_t *discussionThread(Page *p,int i){
    int n=(int)json_array_size(GET(p->data,"reviewThreads"));
    return i<n?json_array_get(GET(p->data,"reviewThreads"),i):json_array_get(GET(p->data,"overviewThreads"),i-n);
}
static void commentOptions(Page *p,json_t *d){
    size_t i;json_t *v;char previewText[144];
    EACH(discussionList(p),i,v){
        char date[16];snprintf(date,sizeof date,"%.10s",str(v,"createdAt"));
        expandEmoji(previewText,sizeof previewText,*str(v,"body")?str(v,"body"):str(v,"reviewState"));
        option(Q_DISCUSS,i,str(GET(v,"author"),"login"),IS(v,"internal")?"Internal":date,previewText);
    }
    for(int j=0;(v=discussionThread(p,j))&&canAdd();j++){
        json_t *m=json_array_get(GET(v,"comments"),0);
        expandEmoji(previewText,sizeof previewText,str(m,"body"));
        option(Q_THREAD,j,*str(v,"path")?str(v,"path"):"Discussion",IS(v,"isResolved")?"Resolved":"Open",previewText);
    }
    EACH(GET(p->data,"commits"),i,v)option(Q_COMMIT,i,str(v,"messageHeadline"),"Commit",str(v,"committedDate"));
    if(*str(p->data,"commentsCursor")||*str(p->data,"nextCursor"))action(Q_OLD,"Older comments");
    if(IS(GET(d,"viewerPermissions"),"comment"))action(Q_COMMENT,"Add comment");
}
static void diffOptions(Page *p);
static void prActions(json_t *d);
static void ticketRows(Page *p){
    json_t *v=p->data,*a=p->args,*d=itemData(),*perm=GET(d,"viewerPermissions"),*caps=GET(d,"capabilities");
    bool writable=!issues()||IS(d,"writable");
    bool comment=writable&&IS(perm,"comment")&&IS(caps,"comment");
    char line[126];size_t i;json_t *it;
    switch(p->kind){
    case FILTERS:{
        rowName(p,"Filters","Apply");
        option(Q_QUERY,0,"Search",*str(a,"query")?str(a,"query"):"Any",NULL);
        option(Q_STATE,0,"State",stateLabel[wordIndex(str(a,"state"),listState,issues()?3:4)],NULL);
        option(Q_INVOLVE,0,"Involvement",myFilter[issues()][wordIndex(str(a,"involvement"),involvement[issues()],issues()?4:3)],NULL);
        option(Q_PROJECT,0,"Project",*str(a,"projectId")?projectName(str(a,"projectId")):"All",NULL);
        if(issues()){
            option(Q_SORT,0,"Sort by",*str(a,"sort")?str(a,"sort"):"updated",NULL);
            option(Q_AUTHOR,0,"Assignee",*str(a,"assignee")?str(a,"assignee"):"Any",NULL);
        }else{
            json_t *f=GET(a,"filters");
            option(Q_AUTHOR,0,"Author",*str(f,"author")?str(f,"author"):"Any",NULL);
            option(Q_CHECK,0,"Checks",*str(f,"checks")?str(f,"checks"):"Any",NULL);
            option(Q_DRAFT,0,"Drafts",*str(f,"draft")?str(f,"draft"):"Include",NULL);
        }
        option(Q_LABEL,0,"Label",GET(issues()?a:GET(a,"filters"),"labels")?"Selected":"Any",NULL);
        action(Q_CLEAR,"Clear filters");action(Q_APPLY,"Apply filters");
        action(Q_CREATE,issues()?"New issue":"New pull request");
        break;
    }
    case SCOPE:
        if(IS(a,"create")){
            rowName(p,"New issue in","");
            EACH(GET(board()->response,"scopes"),i,it)
                option(Q_SCOPE,i,str(it,"scope"),str(it,"tracker"),projectName(str(it,"projectId")));
        }else{
            rowName(p,"Choose project","");action(Q_SCOPE,"All projects");
            for(int j=0;j<nproj;j++)option(Q_SCOPE,j+1,projs[j].title,NULL,NULL);
        }
        break;
    case ITEM:
        rowName(p,issues()?"Issue":"Pull request",comment?"Comment":"");
        if(!v)break;
        action(Q_ACTIVITY,"Discussion");
        if(!issues()){
            snprintf(line,sizeof line,"%zu",json_array_size(GET(d,"checks")));
            option(Q_CHECKS,0,"Checks",line,NULL);
            if(IS(caps,"diff")){
                snprintf(line,sizeof line,"%d files",NUM(d,"changedFiles"));
                option(Q_PATCH,0,"Changes",line,NULL);
            }
            if(json_array_size(GET(perm,"verdicts")))action(Q_REVIEW,"Review changes");
        }
        action(Q_WORK,issues()?"Work on this issue":"Review with T3");
        action(Q_LINK,"Linked threads");
        if(writable)action(Q_EDIT,issues()?"Edit issue":"Edit pull request");
        if(IS(caps,"reactions")&&writable)action(Q_REACT,"React");
        if(comment)action(Q_COMMENT,IS(d,"commentAudiences")?"Internal note":"Add comment");
        if(comment&&IS(d,"commentAudiences"))action(Q_AUDIENCE,"Public reply");
        break;
    case CHECKS:
        rowName(p,"Checks","");
        EACH(GET(v,"checks"),i,it)option(Q_SELECT,i,str(it,"name"),str(it,"status"),IS(it,"required")?"Required":NULL);
        break;
    case DISCUSSION:
        rowName(p,"Discussion",comment?"Comment":"");
        if(!v)break;
        if(p->mode==Q_THREAD||p->mode==Q_DISCUSS){
            if(p->mode==Q_THREAD){
                if(IS(GET(caps,"review"),"reply")&&comment)action(Q_REPLY,"Reply to thread");
                if(IS(perm,"resolve")&&!json_is_false(GET(v,"canResolve")))
                    action(Q_RESOLVE,IS(v,"isResolved")?"Reopen thread":"Resolve thread");
            }else{
                if(IS(v,"canEdit")&&!issues()&&strcmp(str(v,"kind"),"review"))action(Q_EDIT_COMMENT,"Edit comment");
                if(IS(caps,"reactions")&&writable)action(Q_REACT,"React to comment");
            }
            action(Q_DESCRIPTION,"Back to discussion");
        }else commentOptions(p,d);
        break;
    case PATCH:
        rowName(p,"Changes","");
        if(v)diffOptions(p);
        break;
    case LINKED:
        rowName(p,"Linked threads","");
        EACH(GET(v,"threads"),i,it)
            option(Q_LINK,i,str(it,"title"),*str(it,"archivedAt")?"Archived":IS(it,"settled")?"Settled":"Active",NULL);
        break;
    case NEW_ISSUE:
        rowName(p,"New issue","Create");
        option(Q_TITLE,0,"Title",*str(a,"title")?"Edit":"Required",NULL);
        option(Q_BODY,0,"Description",*str(a,"body")?"Edit":"Optional",NULL);
        action(Q_CREATE,"Create issue");
        break;
    case REACTIONS:
        rowName(p,"React","");
        for(int j=0;j<8;j++){
            json_t *e=reactionFor(v,j);
            char name[48];snprintf(name,sizeof name,"%s   %s",reactionGlyphs[j],reactionNames[j]);
            int count=NUM(e,"count");
            if(count)snprintf(line,sizeof line,"%d   %s",count,IS(e,"viewerHasReacted")?"Remove":"Add");
            else strcpy(line,"Add");
            option(Q_REACTION,j,name,line,NULL);
        }
        break;
    case EDIT_ITEM:
        rowName(p,"Edit","");
        if(issues()?IS(perm,"edit")&&IS(caps,"edit"):IS(GET(caps,"edit"),"changeRequest")&&!json_is_false(GET(perm,"editChangeRequest"))){
            action(Q_TITLE,"Edit title");action(Q_BODY,"Edit description");
        }
        if(IS(caps,"labels")&&!json_is_false(GET(perm,"labels")))action(Q_LABELS,"Labels");
        if(issues()){
            if(IS(caps,"assignees")&&IS(perm,"assignees"))action(Q_ASSIGNEES,"Assignees");
            if(IS(perm,"setState"))EACH(GET(d,"states"),i,it)if(strcmp(str(it,"name"),itemState(d)))
                option(Q_STATE_CHANGE,i,"Change state",str(it,"name"),NULL);
        }else{
            if(IS(perm,"requestReviewers"))action(Q_REVIEWERS,"Reviewers");
            prActions(d);
        }
        break;
    case REVIEW:
        rowName(p,"Review changes","");
        EACH(GET(perm,"verdicts"),i,it){
            const char *s=json_string_value(it);if(!s)continue;
            if(!strcmp(s,"comment"))option(Q_SUBMIT,i,"Comment",NULL,NULL);
            if(*str(d,"headSha")&&!strcmp(s,"approve"))option(Q_SUBMIT,i,"Approve",NULL,NULL);
            if(*str(d,"headSha")&&!strcmp(s,"request-changes"))option(Q_SUBMIT,i,"Request changes",NULL,NULL);
        }
        break;
    case CHOICES:
        rowName(p,pickLabel(p->mode),"");
        EACH(candidateList(p),i,it)option(Q_CANDIDATE,i,choiceName(p,it),chosen(p,it)?"Remove":"Add",NULL);
        break;
    }
}
static const char *prCommands[]={"merge","ready","draft","close","reopen","delete-branch","update-branch",
    "enable-auto-merge","disable-auto-merge","revert","approve-workflows"};
static const char *prVerb[]={"Merge","Mark ready","Convert to draft","Close pull request","Reopen pull request",
    "Delete head branch","Update branch","Enable auto-merge","Disable auto-merge","Revert","Approve workflows"};
static const char *mergeMethod[]={"merge","squash","rebase","fast-forward"};
static void prActions(json_t *d){
    json_t *perm=GET(d,"viewerPermissions"),*caps=GET(d,"capabilities");
    bool open=!strcmp(str(d,"state"),"open"),draft=IS(d,"isDraft");
    for(int i=0;i<11;i++){
        const char *name=prCommands[i];
        if(!inList(GET(perm,"actions"),name)||!inList(GET(caps,"actions"),name))continue;
        if(!open&&i!=4&&i!=5&&i!=9)continue;
        if((i==4&&strcmp(str(d,"state"),"closed"))||(i==9&&strcmp(str(d,"state"),"merged")))continue;
        if((i==1&&!draft)||(i==2&&draft)||(i==5&&open)||(i==10&&!NUM(d,"workflowApprovalsRequired")))continue;
        if((i==7&&IS(d,"autoMergeEnabled"))||(i==8&&!IS(d,"autoMergeEnabled")))continue;
        if(i==0||i==7){
            if(draft||!*str(d,"headSha")||!strcmp(str(d,"mergeability"),"conflicting"))continue;
            for(int j=0;j<4;j++)if(IS(GET(d,"mergeCapabilities"),mergeMethod[j])&&inList(GET(caps,"mergeMethods"),mergeMethod[j]))
                option(Q_MERGE,i*4+j,prVerb[i],mergeMethod[j],NULL);
        }else if(i==6){
            if(!*str(d,"headSha"))continue;
            for(int j=0;j<=2;j+=2)if(inList(GET(caps,"updateMethods"),mergeMethod[j])&&
                (!GET(perm,"updateMethods")||inList(GET(perm,"updateMethods"),mergeMethod[j])))
                option(Q_MERGE,4*i+j,prVerb[i],mergeMethod[j],NULL);
        }else option(Q_ACTION,i,prVerb[i],NULL,NULL);
    }
}
static const char *nextFile(const char *s){
    const char *more=strstr(s,"\ndiff --git ");return more?more+1:NULL;
}
static void patchName(const char *s,char *path,size_t cap){
    const char *start=strstr(s," b/"),*nl=strchr(s,'\n');
    if(!start||!nl||start>=nl){copy(path,cap,"Changes");return;}
    start+=3;size_t len=(size_t)(nl-start);
    if(len>=cap)len=cap-1;
    memcpy(path,start,len);path[len]=0;
}
static void diffOptions(Page *p){
    const char *s=str(p->data,"patch");
    if(p->mode){
        rowName(p,"File changes","");action(Q_DESCRIPTION,"Back to files");
        json_t *caps=GET(itemData(),"capabilities");
        if(IS(GET(caps,"review"),"inlineComment")&&*str(itemData(),"headSha")&&
           inList(GET(GET(itemData(),"viewerPermissions"),"verdicts"),"comment")){
            if(p->mode==1)action(Q_REVIEW_LINE,"Comment on a changed line");
            else{char name[68];snprintf(name,sizeof name,"Comment on line %+d",p->mode+(p->mode>0?-1:1));action(Q_REVIEW_LINE,name);}
        }
        if(*str(caps,"viewedFiles")){action(Q_VIEWED,"Mark viewed");option(Q_VIEWED,1,"Mark unviewed",NULL,NULL);}
        return;
    }
    for(const char *file=s;file&&*file&&optionCount<MAX_OPTIONS-1;file=nextFile(file)){
        char path[512];patchName(file,path,sizeof path);
        option(Q_DIFF_FILE,(int)(file-s),path,NULL,NULL);
    }
    if(*str(p->data,"nextCursor"))action(Q_MORE,"More files");
}
static void ticketText(Page *p){
    json_t *v=p->data,*a=p->args,*d=itemData(),*it;size_t i;
    Option *selected=&options[sel];
    if(p->kind==ITEM){if(v)itemSummary(v,true);return;}
    if(p->kind==REACTIONS){
        if(!v)return;
        if(p->mode)note(str(GET(v,"author"),"login"),EMPHASIS);
        else{char name[192];itemLabel(name,sizeof name,d);note(name,EMPHASIS);}
        ticketProse(p->mode?str(v,"body"):str(d,"title"));
        reactionSummary(v);
        gap();note("Choose a reaction below. You can review it before sending.",FADED);
        return;
    }
    if(p->kind==FILTERS){
        note(ticketTitle(),EMPHASIS);note("Choose filters below. Press X to apply.",PLAIN);gap();
        pair("Project",*str(a,"projectId")?projectName(str(a,"projectId")):"All projects");
        pair("Search",*str(a,"query")?str(a,"query"):"Any text");
        json_t *label=json_array_get(GET(issues()?a:GET(a,"filters"),"labels"),0);
        if(!issues())label=json_array_get(label,0);
        if(json_is_string(label))pair("Label",json_string_value(label));
        gap();note("Use Left and Right to change a value.",FADED);
        if(issues())note("ZR starts a new issue from the list.",FADED);
        return;
    }
    if(p->kind==SCOPE){
        note(IS(a,"create")?"Choose a repository or tracker":"Choose a project",EMPHASIS);
        gap();note(optionCount?selected->label:"No issue scopes were returned.",PLAIN);
        if(optionCount)note(selected->sub,FADED);
        return;
    }
    if(p->kind==NEW_ISSUE){
        note(str(a,"scope"),EMPHASIS);gap();
        ticketProse(*str(a,"title")?str(a,"title"):"Add a title to start your issue.");
        gap();ticketProse(str(a,"body"));return;
    }
    if(p->kind==PATCH){
        const char *s=str(v,"patch");
        if(IS(v,"truncated"))note("Partial patch from the host",REMOVED);
        if(!*s){note("No patch available",FADED);return;}
        int off=p->mode?p->index:optionCount&&selected->code==Q_DIFF_FILE?selected->arg:0;
        if((size_t)off>=strlen(s))off=0;
        const char *file=s+off,*end=nextFile(file);
        char *slice=end?strndup(file,(size_t)(end-file)):NULL;
        codeLines(slice?slice:file,true);free(slice);
        return;
    }
    if(p->kind==DISCUSSION){
        if(p->mode==Q_THREAD||(!p->mode&&optionCount&&selected->code==Q_THREAD)){
            json_t *t=p->mode?v:discussionThread(p,selected->arg);
            note(str(t,"path"),EMPHASIS);if(NUM(t,"line"))countPair("Line",NUM(t,"line"));
            if(IS(t,"isOutdated"))note("Outdated",REMOVED);
            EACH(GET(t,"comments"),i,it){gap();note(str(GET(it,"author"),"login"),EMPHASIS);ticketProse(str(it,"body"));reactionSummary(it);}
        }else if(p->mode==Q_DISCUSS||(optionCount&&selected->code==Q_DISCUSS)){
            it=p->mode?v:json_array_get(discussionList(p),selected->arg);
            note(str(GET(it,"author"),"login"),EMPHASIS);
            note(str(it,"createdAt"),FADED);
            if(IS(it,"internal"))note("Internal note",REMOVED);
            note(str(it,"reviewState"),FADED);gap();ticketProse(str(it,"body"));reactionSummary(it);
        }else if(optionCount&&selected->code==Q_COMMIT){
            it=json_array_get(GET(v,"commits"),selected->arg);
            note(str(it,"messageHeadline"),EMPHASIS);gap();note(str(it,"oid"),PLAIN);
            namesLine("Authors",GET(it,"authors"),"login");note(str(it,"committedDate"),FADED);
        }else note(IS(v,"commentsUnavailable")?"Comments unavailable":!json_array_size(discussionList(p))?"No comments yet":"Discussion",FADED);
        if(IS(v,"commentsTruncated")||IS(v,"reviewThreadsTruncated"))note("Partial discussion from the host",FADED);
        return;
    }
    if(p->kind==CHECKS){
        if(!optionCount){note("No checks reported",FADED);return;}
        it=json_array_get(GET(v,"checks"),sel);
        note(str(it,"name"),EMPHASIS);pair("Status",str(it,"status"));gap();
        note(str(it,"description"),PLAIN);return;
    }
    char target[256];itemLabel(target,sizeof target,d);note(target,EMPHASIS);note(str(d,"title"),PLAIN);
    gap();
    if(optionCount){note(selected->label,PLAIN);note(selected->value,FADED);}
    else if(!*p->error)note(p->kind==LINKED?"No linked threads":"No available actions",FADED);
    if(p->kind==REVIEW)pair("Head",str(d,"headSha"));
    if(p->kind==EDIT_ITEM)pair("State",itemState(d));
    if(p->kind==CHOICES&&IS(v,"truncated"))note("Partial list from the host",FADED);
}
static void itemWrite(const char *tag,json_t *args,const char *label,const char *preview){
    char target[320];itemLabel(target,sizeof target,itemData());
    confirmWrite(tag,args,label,target,preview,false);
}
static void cycleValue(json_t *a,const char *key,const char *const *values,int n,int delta){
    int i=(wordIndex(str(a,key),values,n)+n+(delta<0?-1:1))%n;
    if(!*values[i])json_object_del(a,key);else putString(a,key,values[i]);
}
static void changeFilter(Page *p,int code,int delta){
    json_t *a=p->args,*f=a;
    if(code==-1||code==Q_APPLY){applyFilter(a);return;}
    if(code==Q_CREATE){if(issues())showPage(SCOPE,json_pack("{s:b}","create",1));else prCreateOpen(NULL);return;}
    if(code==Q_CLEAR){
        json_object_clear(a);putString(a,"state","open");putString(a,"involvement","all");putInt(a,"limit",12);return;
    }
    if(code==Q_PROJECT){showPage(SCOPE,NULL);return;}
    if(code==Q_STATE)cycleValue(a,"state",listState,issues()?3:4,delta);
    if(code==Q_INVOLVE)cycleValue(a,"involvement",involvement[issues()],issues()?4:3,delta);
    if(code==Q_SORT)putString(a,"sort",!strcmp(str(a,"sort"),"created")?"updated":"created");
    if(!issues()&&code!=Q_QUERY){
        if(!GET(a,"filters"))json_object_set_new(a,"filters",json_object());
        f=GET(a,"filters");
    }
    if(code==Q_CHECK)cycleValue(f,"checks",(const char *[]){"","passing","failing"},3,delta);
    if(code==Q_DRAFT)cycleValue(f,"draft",(const char *[]){"","only","hide"},3,delta);
    if(code==Q_LABEL||code==Q_QUERY||code==Q_AUTHOR){
        const char *key=code==Q_LABEL?"labels":code==Q_QUERY?"query":issues()?"assignee":"author";
        if(!keyboard("Enter a value or * to clear",str(f,key)))return;
        if(strlen(entry)>200){strcpy(status,"Use up to 200 characters");return;}
        if(!strcmp(entry,"*"))json_object_del(f,key);
        else if(code==Q_LABEL)json_object_set_new(f,key,json_pack(issues()?"[s]":"[[s]]",entry));
        else putString(f,key,entry);
    }
}
static void selectCandidate(Page *p,int index){
    json_t *v=json_array_get(candidateList(p),index);
    if(!v)return;
    const char *name=choiceName(p,v);
    bool remove=chosen(p,v);
    char label[96];snprintf(label,sizeof label,"%s %s",remove?"Remove":"Add",
        p->mode==Q_ASSIGNEES?"assignee":p->mode==Q_REVIEWERS?"reviewer":"label");
    json_t *args=ref();
    if(!issues()){
        if(p->mode==Q_REVIEWERS){
            json_object_set_new(args,"reviewers",json_pack("[{s:s,s:s}]","id",str(v,"id"),"kind",str(v,"kind")));
            json_object_set_new(args,"requested",json_boolean(!remove));
            itemWrite("pullRequests.requestReviewers",args,label,name);
        }else{
            json_object_set_new(args,"labels",json_pack("[s]",name));json_object_set_new(args,"applied",json_boolean(!remove));
            itemWrite("pullRequests.setLabels",args,label,name);
        }
        return;
    }
    const char *field=p->mode==Q_LABELS?"labels":"assignees";
    json_t *values=json_array(),*old;size_t i;
    EACH(GET(itemData(),field),i,old){
        if(remove&&!strcmp(choiceName(p,old),name))continue;
        const char *id=choiceName(p,old);
        if(p->mode==Q_ASSIGNEES){
            json_t *other;size_t j;const char *known=NULL;
            EACH(candidateList(p),j,other)if(!strcmp(str(other,"login"),id))known=str(other,"id");
            if(!known){json_decref(args);json_decref(values);strcpy(status,"Missing an assignee ID. No changes made");return;}
            id=known;
        }
        json_array_append_new(values,json_string(id));
    }
    if(!remove)json_array_append_new(values,json_string(p->mode==Q_LABELS?name:str(v,"id")));
    json_object_set_new(args,field,values);itemWrite("issues.update",args,label,name);
}
static void pickReviewLine(Page *p){
    const char *start=str(p->data,"patch")+p->index;
    char path[1024];patchName(start,path,sizeof path);
    if(!strcmp(path,"Changes")||strlen(path)==sizeof path-1){strcpy(status,"File path unavailable");return;}
    if(p->mode==1){
        if(!keyboard("Changed line number (+12 or -7)",""))return;
        char *end=NULL;
        long n=strtol(entry,&end,10);bool added=n>0;
        if(!end||*end||!n||n>10000000||n< -10000000){strcpy(status,"Enter a changed line, such as +12");return;}
        int before=0,after=0;bool found=false;
        for(const char *s=strchr(start,'\n');s&&s[1];s=strchr(s,'\n')){
            s++;
            if(!strncmp(s,"diff --git ",11))break;
            if(!strncmp(s,"@@ -",4)){
                const char *plusSign=strchr(s,'+');before=atoi(s+4);after=plusSign?atoi(plusSign+1):0;continue;
            }
            if(!before&&!after)continue;
            if((*s=='+'&&added&&after==n)||(*s=='-'&&!added&&before==-n)){found=true;break;}
            if(*s=='+'||*s==' ')after++;
            if(*s=='-'||*s==' ')before++;
        }
        if(!found){strcpy(status,"Choose an added or deleted line in this file");return;}
        p->mode=(int)(n>0?n+1:n-1);return;
    }
    int line=p->mode>0?p->mode-1:p->mode+1;
    if(!keyboard("Inline review comment",""))return;
    json_t *a=ref();
    putString(a,"expectedHeadSha",str(itemData(),"headSha"));putString(a,"verdict","comment");putString(a,"body","");
    json_object_set_new(a,"comments",json_pack("[{s:s,s:s,s:{s:s,s:i}}]","path",path,"body",entry,"position",
        "kind",line>0?"added":"deleted",line>0?"newLine":"oldLine",abs(line)));
    char preview[2400];snprintf(preview,sizeof preview,"%.252s   %+d\n%s",path,line,entry);
    itemWrite("pullRequests.submitReview",a,"Post inline comment",preview);
}
static void ticketPick(Page *p,int code,int arg,int delta){
    json_t *d=itemData(),*a=p->args,*v=p->data,*it,*args;
    if(p->kind==FILTERS){changeFilter(p,code,delta);return;}
    if(p->kind==SCOPE){
        if(IS(a,"create")){
            it=json_array_get(GET(board()->response,"scopes"),arg);if(!it)return;
            args=json_deep_copy(it);
            putString(args,"title","");putString(args,"body","");
            json_object_set_new(args,"labels",json_array());json_object_set_new(args,"assignees",json_array());
            showPage(NEW_ISSUE,args);
        }else{
            Page *parent=parentKind(FILTERS);if(!parent)return;
            if(arg)putString(parent->args,"projectId",projs[arg-1].id);
            else json_object_del(parent->args,"projectId");
            previousPage();
        }
        return;
    }
    if(p->kind==NEW_ISSUE){
        if(code==Q_TITLE||code==Q_BODY){
            const char *field=code==Q_TITLE?"title":"body";
            if(keyboard(code==Q_TITLE?"Issue title":"Describe the issue",str(a,field)))putString(a,field,entry);
        }else if(!*str(a,"title"))strcpy(status,"Enter an issue title first");
        else{
            char buf[2304];snprintf(buf,sizeof buf,"%s\n%s",str(a,"title"),str(a,"body"));
            confirmWrite("issues.create",json_deep_copy(a),"Create issue",str(a,"scope"),buf,false);
        }
        return;
    }
    if(!d)return;
    if(code==-1)code=Q_COMMENT;
    switch(code){
    case Q_DESCRIPTION:
        if(p->kind==PATCH){p->mode=p->scroll=0;sel=p->selection;listY=p->y;}
        else previousPage();
        break;
    case Q_SELECT:break;
    case Q_ACTIVITY:
        if(issues()){showPage(DISCUSSION,NULL);currentPage()->data=json_incref(d);renderPage();}
        else fetchPage(DISCUSSION,"pullRequests.activity",ref());
        break;
    case Q_COMMIT:
        args=ref();putString(args,"commit",str(json_array_get(GET(v,"commits"),arg),"oid"));
        fetchPage(PATCH,"patch",args);break;
    case Q_OLD:
        args=ref();putString(args,"cursor",*str(v,"commentsCursor")?str(v,"commentsCursor"):str(v,"nextCursor"));
        fetchPage(DISCUSSION,"issues.comments",args);break;
    case Q_DISCUSS:case Q_THREAD:
        it=code==Q_DISCUSS?json_array_get(discussionList(p),arg):discussionThread(p,arg);
        if(it){showPage(DISCUSSION,NULL);currentPage()->data=json_incref(it);currentPage()->mode=code;renderPage();}
        break;
    case Q_PATCH:fetchPage(PATCH,"patch",ref());break;
    case Q_DIFF_FILE:
        p->index=arg;p->mode=1;p->selection=sel;p->y=listY;p->scroll=sel=listY=0;break;
    case Q_MORE:
        args=json_deep_copy(a);putString(args,"cursor",str(v,"nextCursor"));fetchPage(PATCH,"patch",args);break;
    case Q_REVIEW_LINE:pickReviewLine(p);break;
    case Q_VIEWED:{
        char path[512];patchName(str(v,"patch")+p->index,path,sizeof path);
        if(!strcmp(path,"Changes")||strlen(path)==sizeof path-1){strcpy(status,"File path unavailable");break;}
        args=ref();
        json_object_set_new(args,"files",json_pack("[{s:s,s:b}]","path",path,"viewed",!arg));
        itemWrite("pullRequests.setFilesViewed",args,arg?"Mark unviewed":"Mark viewed",path);break;
    }
    case Q_CHECKS:fetchPage(CHECKS,"pullRequests.checks",ref());break;
    case Q_WORK:workOnItem(d);break;
    case Q_LINK:
        if(p->kind==LINKED)threadFromReference(json_array_get(GET(v,"threads"),arg));
        else fetchPage(LINKED,issues()?"issues.linkedThreads":"pullRequests.linkedThreads",ref());
        break;
    case Q_EDIT:showPage(EDIT_ITEM,NULL);break;
    case Q_REVIEW:showPage(REVIEW,NULL);break;
    case Q_REACT:
        if(!issues()&&p->kind==ITEM)fetchPage(REACTIONS,"pullRequests.activity",ref());
        else{
            showPage(REACTIONS,NULL);currentPage()->data=json_incref(v);
            currentPage()->mode=p->kind==DISCUSSION;renderPage();
        }
        break;
    case Q_REACTION:{
        if(!v||arg<0||arg>=8)break;
        bool mine=IS(reactionFor(v,arg),"viewerHasReacted");
        if(p->mode&&!*str(v,"id")){strcpy(status,"Missing comment ID");break;}
        args=ref();putString(args,"content",emotes[arg]);json_object_set_new(args,"reacted",json_boolean(!mine));
        if(p->mode)putString(args,"subjectId",str(v,"id"));
        char choice[64];snprintf(choice,sizeof choice,"%s  %s",reactionGlyphs[arg],reactionNames[arg]);
        itemWrite(issues()?"issues.react":"pullRequests.setReaction",args,mine?"Remove reaction":"Add reaction",choice);break;
    }
    case Q_LABELS:case Q_ASSIGNEES:case Q_REVIEWERS:
        args=ref();if(issues())json_object_del(args,"key");
        fetchPage(CHOICES,issues()?"issues.candidates":code==Q_REVIEWERS?"pullRequests.reviewerCandidates":"pullRequests.labelCandidates",args);
        currentPage()->mode=code;renderPage();break;
    case Q_CANDIDATE:selectCandidate(p,arg);break;
    case Q_TITLE:case Q_BODY:case Q_EDIT_COMMENT:{
        const char *key=code==Q_TITLE?"title":"body";
        const char *original=str(code==Q_EDIT_COMMENT?v:d,key);
        if(strlen(original)>512){strcpy(status,"Too long for the keyboard. Edit on the host");break;}
        if(!keyboard(code==Q_TITLE?"Edit title":"Edit text",original))break;
        args=ref();putString(args,key,entry);
        if(code==Q_EDIT_COMMENT){
            putString(args,"commentId",str(v,"id"));putString(args,"kind",str(v,"kind"));
            itemWrite("pullRequests.updateComment",args,"Update comment",entry);
        }else itemWrite(issues()?"issues.update":"pullRequests.update",args,code==Q_TITLE?"Save title":"Save description",entry);
        break;
    }
    case Q_REPLY:case Q_COMMENT:case Q_AUDIENCE:{
        bool internal=code==Q_COMMENT&&IS(d,"commentAudiences");
        const char *label=code==Q_REPLY?"Post reply":internal?"Add internal note":code==Q_AUDIENCE?"Post public reply":"Post comment";
        if(!keyboard(label,""))break;
        args=ref();putString(args,"body",entry);
        if(code==Q_REPLY)putString(args,"threadId",str(v,"id"));
        if(IS(d,"commentAudiences"))putString(args,"audience",internal?"internal":"public");
        itemWrite(code==Q_REPLY?"pullRequests.replyToThread":issues()?"issues.comment":"pullRequests.comment",args,label,entry);
        break;
    }
    case Q_RESOLVE:
        args=ref();putString(args,"threadId",str(v,"id"));json_object_set_new(args,"resolved",json_boolean(!IS(v,"isResolved")));
        itemWrite("pullRequests.setThreadResolution",args,IS(v,"isResolved")?"Reopen thread":"Resolve thread",str(v,"path"));break;
    case Q_STATE_CHANGE:{
        const char *name=str(json_array_get(GET(d,"states"),arg),"name");
        args=ref();putString(args,"state",name);itemWrite("issues.setState",args,"Change issue state",name);break;
    }
    case Q_SUBMIT:{
        const char *verdict=json_string_value(json_array_get(GET(GET(d,"viewerPermissions"),"verdicts"),arg));
        if(!verdict||!keyboard("Review message",""))break;
        args=ref();putString(args,"verdict",verdict);putString(args,"body",entry);
        if(*str(d,"headSha"))putString(args,"expectedHeadSha",str(d,"headSha"));
        json_object_set_new(args,"comments",json_array());
        itemWrite("pullRequests.submitReview",args,options[sel].label,entry);break;
    }
    case Q_ACTION:case Q_MERGE:{
        int cmd=code==Q_ACTION?arg:arg/4;
        args=ref();putString(args,"action",prCommands[cmd]);
        if(*str(d,"headSha"))putString(args,"expectedHeadSha",str(d,"headSha"));
        if(code==Q_MERGE)putString(args,cmd==6?"updateMethod":"mergeMethod",mergeMethod[arg%4]);
        char summary[512];snprintf(summary,sizeof summary,"%s  ->  %s\n%s\n%s",
            str(d,"headBranch"),str(d,"baseBranch"),str(d,"headSha"),code==Q_MERGE?mergeMethod[arg%4]:"");
        itemWrite("pullRequests.runAction",args,prVerb[cmd],summary);break;
    }
    }
}
static void trackerSaved(const Remote *r){
    board()->fetched=0;
    if(!strcmp(r->tag,"issues.create")){
        json_t *a=json_deep_copy(r->args);
        json_object_del(a,"title");json_object_del(a,"body");json_object_del(a,"labels");json_object_del(a,"assignees");
        putString(a,"key",str(r->value,"key"));
        clearPages();fetchPage(ITEM,"issues.detail",a);strcpy(status,"Issue created");return;
    }
    while(depth&&currentPage()->kind!=ITEM)popPage();
    if(depth){
        sel=listY=0;
        if(issues())json_object_set_new(currentPage()->args,"refresh",json_true());
        reloadPage();
    }else leaveOverlay();
    strcpy(status,"Saved");
}
