/* Keep up to four unfinished composers in memory, scoped to this machine.
   A page borrows nothing from the sidebar after it has opened. */
enum { D_TEXT=800,D_ATTACH,D_VOICE,D_TITLE,D_MODEL,D_RUNTIME,D_INTERACTION,D_WORKSPACE,
       D_BRANCH,D_BASE,D_ORIGIN,D_PATH,D_MODE,D_FRESH,D_SEND,D_DISCARD,D_CLEAR,D_DEFAULT,D_ACTIVITY,D_INSERT };
static json_t *drafts;
static const char *const delivery[]={"queue","auto","steer","restart"};
static const char *const deliveryLabel[]={"Queue","Auto","Steer","Restart"};
static const char *const checkout[]={"root","worktree","existing_worktree"};
static const char *const checkoutLabel[]={"Project","New worktree","Existing tree"};
static bool draftScreen(int kind){
    return kind==INSERT_MENU||kind==INSERT_LIST||kind==INSERT_IMPORT||kind==NEW_DRAFT||kind==SEND_DRAFT||kind==ATTACHMENTS||kind==ATTACH_FILE||kind==NEW_CHOICE;
}
static void forgetDraft(json_t *draft){
    size_t i;json_t *v;
    EACH(drafts,i,v)if(v==draft){json_array_remove(drafts,i);break;}
}
static void startComposer(json_t *context,bool create){
    const char *key=create?"projectId":"threadId",*id=str(context,key);
    if(!*id){strcpy(status,create?"Select a project first":"Select a thread first");return;}
    if(!drafts)drafts=json_array();
    json_t *a=NULL,*it;size_t i;
    EACH(drafts,i,it)if(IS(it,"new")==create&&!strcmp(str(it,key),id)){
        a=json_incref(it);json_array_remove(drafts,i);break;
    }
    if(!a)a=json_pack("{s:b,s:s,s:s,s:s,s:i,s:i}","new",create,"projectId",str(context,"projectId"),
        "runtimeMode",tpModes[0],"interactionMode",tpModes[4],"delivery",prefs.delivery,"checkout",0);
    if(!a||!drafts){json_decref(a);strcpy(status,"Out of memory");return;}
    putString(a,"title",str(context,"title"));
    if(!create)putString(a,"threadId",id);
    if(GET(context,"cwd"))json_object_set(a,"cwd",GET(context,"cwd"));
    else json_object_del(a,"cwd");
    json_array_insert(drafts,0,a);
    if(json_array_size(drafts)>4)json_array_remove(drafts,4);
    showPage(create?NEW_DRAFT:SEND_DRAFT,a);
}
static void replyOptions(void){
    if(!*thread)return;
    json_t *a=json_pack("{s:s,s:s,s:s,s:b}","threadId",thread,"projectId",project,"title",title,"open",1);
    if(*str(conversationInfo,"worktreePath"))putString(a,"cwd",str(conversationInfo,"worktreePath"));
    else if(GET(conversationInfo,"worktreePath"))
        for(int i=0;i<nproj;i++)if(!strcmp(projs[i].id,project)&&projs[i].root)json_object_set(a,"cwd",projs[i].root);
    startComposer(a,false);json_decref(a);
}
static const char *lastPart(const char *s);
#include "insert.h"
static int runtimeIndex(json_t *a){
    for(int i=0;i<4;i++)if(!strcmp(tpModes[i],str(a,"runtimeMode")))return i;
    return 0;
}
static void draftRows(Page *p){
    if(insertPage(p->kind)){insertRows(p);return;}
    if(p->kind==ATTACHMENTS||p->kind==ATTACH_FILE){attachmentRows(p);return;}
    json_t *a=p->args,*model=GET(a,"modelSelection");
    bool create=IS(a,"new");
    if(p->kind==NEW_CHOICE){
        rowName(p,"Discard draft?","");
        action(W_BACK,"Keep writing");action(D_CLEAR,"Discard draft");return;
    }
    int files=(int)json_array_size(GET(a,"attachments")),tree=NUM(a,"checkout");
    rowName(p,create?"New thread":"Reply options","Review");
    option(D_TEXT,0,*str(a,"message")?"Edit message":"Write message",NULL,str(a,"message"));
    char count[24];snprintf(count,sizeof count,"%d of %d",files,ATT_MAX);
    option(D_ATTACH,0,"Attach files",files?count:NULL,NULL);
    action(D_VOICE,"Dictate");
    action(D_INSERT,"Skills, commands & more");
    if(create){
        option(D_MODEL,0,"Provider & model",model?str(model,"model"):"Default",NULL);
        if(model)action(D_DEFAULT,"Use project model");
        option(D_RUNTIME,0,"Permissions",tpLabels[runtimeIndex(a)],NULL);
        option(D_INTERACTION,0,"Interaction",!strcmp(str(a,"interactionMode"),"plan")?"Plan":"Default",NULL);
        option(D_WORKSPACE,0,"Workspace",checkoutLabel[tree],NULL);
        if(tree==1){
            option(D_BASE,0,"Base ref",*str(a,"baseRef")?str(a,"baseRef"):"Choose",NULL);
            option(D_ORIGIN,0,"Start from remote",IS(a,"origin")?"Yes":"No",NULL);
            option(D_BRANCH,0,"Branch name",*str(a,"branch")?str(a,"branch"):"Automatic",NULL);
        }else if(tree==2)option(D_PATH,0,"Worktree path",NULL,str(a,"worktreePath"));
        option(D_TITLE,0,"Thread title",NULL,*str(a,"custom")?str(a,"custom"):"From message");
    }else if(!files){
        option(D_MODE,0,"Delivery",deliveryLabel[NUM(a,"delivery")],NULL);
        option(D_FRESH,0,"Fresh context",IS(a,"fresh")?"Yes":"No",NULL);
    }
    action(D_SEND,create?"Review new thread":"Review message");
    action(D_DISCARD,"Discard draft");
    if(!create){
        action(D_ACTIVITY,"Thread activity");
        if(!strcmp(str(a,"threadId"),thread))action(W_READER,"Messages, apps & files");
    }
}
static void draftText(Page *p){
    if(insertPage(p->kind)){insertText(p);return;}
    if(p->kind==ATTACHMENTS||p->kind==ATTACH_FILE){attachmentText(p);return;}
    json_t *a=p->args,*model=GET(a,"modelSelection"),*v;size_t i;
    int code=optionCount?options[sel].code:0;
    note(str(a,"title"),EMPHASIS);
    if(p->kind==NEW_CHOICE){note("The message and selected files will be removed from this draft.",REMOVED);return;}
    if(code==D_MODEL&&model){
        pair("Model",str(model,"model"));pair("Provider",str(model,"instanceId"));
        EACH(GET(model,"options"),i,v)pair(str(v,"id"),tpValue(GET(v,"value")));
    }else if(code==D_MODE){
        static const char *const what[]={"Start a new turn after the current turn.","Let T3 choose when the message runs.",
            "Guide the running turn with this message.","Stop the current turn and start over."};
        note(what[NUM(a,"delivery")],PLAIN);
    }else if(code==D_FRESH)note("Starts a new provider session without earlier conversation context.",PLAIN);
    else if(code==D_WORKSPACE||code==D_ORIGIN||code==D_BASE||code==D_BRANCH||code==D_PATH){
        note(NUM(a,"checkout")==1?"Use a remote ref like origin/main, or an existing local branch. Uncommitted edits stay in the original checkout.":
             NUM(a,"checkout")==2?"Enter the full path of a registered Git worktree on the host.":str(a,"cwd"),PLAIN);
    }else if(code==D_RUNTIME)note(runtimeIndex(a)==3?"Full access lets the agent act without routine approvals.":"Choose when the remote agent needs your permission.",runtimeIndex(a)==3?REMOVED:PLAIN);
    else if(code==D_ATTACH)note("Choose files on the SD card or a text file from this checkout.",FADED);
    else if(code==D_INSERT)note("Insert a skill, a slash command, a file or model reference. Import prompts and edit multiple paragraphs.",FADED);
    else if(code==D_VOICE)note("Record a Dutch message, then edit it before sending.",FADED);
    else if(code==D_DISCARD)note("B keeps this draft in memory. Up to four recent drafts are kept on this machine until you switch hosts or quit.",FADED);
    else note("X reviews your message before it is sent.",FADED);
    if(GET(a,"attachments")){
        gap();namesLine("Files",GET(a,"attachments"),"name");
        if(!IS(a,"new"))note("Attached messages use standard delivery and keep the current context.",FADED);
    }
    gap();note(*str(a,"message")?str(a,"message"):"No message yet",*str(a,"message")?PLAIN:FADED);
}
static void reviewDraft(json_t *a){
    bool create=IS(a,"new"),files=json_array_size(GET(a,"attachments"))>0;
    const char *body=str(a,"message"),*custom=str(a,"custom");
    if(!auNonblank(body)&&!files&&(!create||!auNonblank(custom))){strcpy(status,"Write a message or attach a file");return;}
    int tree=NUM(a,"checkout");
    if(tree==1&&!auNonblank(str(a,"baseRef"))){strcpy(status,"Choose the base ref");return;}
    if(tree==2&&!auNonblank(str(a,"worktreePath"))){strcpy(status,"Enter a worktree path");return;}
    if(create&&GET(a,"runtimeModes")&&!inList(GET(a,"runtimeModes"),str(a,"runtimeMode"))){
        strcpy(status,"Choose supported permissions");return;
    }
    char info[8192]={0};
    json_t *payload=json_object(),*v;size_t i;
    if(create){
        char fallback[64];COPY(fallback,auNonblank(body)?body:"Attached files");
        const char *name=auNonblank(custom)?custom:fallback;
        putString(payload,"title",name);putString(payload,"projectId",str(a,"projectId"));
        putString(payload,"runtimeMode",str(a,"runtimeMode"));putString(payload,"interactionMode",str(a,"interactionMode"));
        json_t *model=GET(a,"modelSelection");
        if(model)json_object_set(payload,"modelSelection",model);
        json_t *space=json_pack("{s:s}","type",checkout[tree]);
        if(tree==1){
            putString(space,"baseRef",str(a,"baseRef"));
            json_object_set_new(space,"startFromOrigin",json_boolean(IS(a,"origin")));
            if(*str(a,"branch"))putString(space,"branch",str(a,"branch"));
        }else if(tree==2)putString(space,"worktreePath",str(a,"worktreePath"));
        json_object_set_new(payload,"workspaceStrategy",space);
        snprintf(info,sizeof info,"%s\n%s   /   %s   /   %s\n%s   /   %s\n",name,model?str(model,"model"):"Project model",
            tpLabels[runtimeIndex(a)],str(a,"interactionMode"),checkoutLabel[tree],tree==1?str(a,"baseRef"):tree==2?str(a,"worktreePath"):str(a,"cwd"));
        if(tree==1){
            tpAppend(info,sizeof info,IS(a,"origin")?"Remote base":"Local base");
            if(*str(a,"branch")){tpAppend(info,sizeof info,"   /   ");tpAppend(info,sizeof info,str(a,"branch"));}
            tpAppend(info,sizeof info,"\n");
        }
        if(runtimeIndex(a)==3)tpAppend(info,sizeof info,"Full access allows actions without routine approval.\n");
    }else{
        putString(payload,"threadId",str(a,"threadId"));
        if(files)tpAppend(info,sizeof info,"Standard attachment delivery\n");
        else{
            putString(payload,"mode",delivery[NUM(a,"delivery")]);
            if(IS(a,"fresh"))json_object_set_new(payload,"freshContext",json_true());
            snprintf(info,sizeof info,"%s%s\n",NUM(a,"delivery")==3?"Stop the current turn and restart":deliveryLabel[NUM(a,"delivery")],
                     IS(a,"fresh")?"   /   New provider session":"");
        }
    }
    if(files){
        json_object_set(payload,"attachments",GET(a,"attachments"));
        EACH(GET(a,"attachments"),i,v){
            tpAppend(info,sizeof info,GET(v,"contents")?"Workspace   ":GET(v,"photo")?"Camera   ":"SD   ");
            tpAppend(info,sizeof info,GET(v,"contents")?str(v,"relativePath"):str(v,"name"));tpAppend(info,sizeof info,"\n");
        }
    }
    if(auNonblank(body)){putString(payload,"message",body);tpAppend(info,sizeof info,"\n");tpAppend(info,sizeof info,body);}
    confirmWrite(create?"t3_thread_launch":files?"t3_thread_send_attachments":"t3_thread_send",payload,
                 create?"Start thread":"Send message",str(a,"title"),info,true);
}
static void draftPick(Page *p,int code,int arg,int delta){
    if(insertPage(p->kind)){insertPick(p,code,arg);return;}
    if(p->kind==ATTACHMENTS||p->kind==ATTACH_FILE){attachmentPick(p,code,arg,delta);return;}
    json_t *a=p->args;int step=delta?delta:1;
    switch(code){
    case W_BACK:previousPage();break;
    case D_ACTIVITY:openWorkHub(a);break;
    case D_DISCARD:showPage(NEW_CHOICE,json_incref(a));break;
    case D_CLEAR:forgetDraft(a);previousPage();previousPage();break;
    case D_INSERT:showPage(INSERT_MENU,json_incref(a));break;
    case D_TEXT:
        if(utf16Length(str(a,"message"))>512){
            if(typeMessage("Append to long message","","Done")&&insertInto(a,0,messageSeparator(a),entry,""))completeMessage(a);
        }else if(typeMessage("Message  ($ / @ for suggestions)",str(a,"message"),"Done")&&setMessage(a,entry))completeMessage(a);
        break;
    case D_TITLE:if(keyboard("Thread title",str(a,"custom")))putString(a,"custom",entry);break;
    case D_VOICE:{
        bool reconnect=ws!=NULL;
        if(reconnect)disconnectLive();
        if(dictate()&&typeMessage("Review dictation",transcript,"Done"))insertInto(a,0,messageSeparator(a),entry,"");
        if(reconnect&&*thread&&!ws&&!openSocket(true))disconnectLive();
        break;
    }
    case D_ATTACH:attachmentOpen(a);break;
    case D_MODEL:tpCatalog(p,NULL,TP_MODEL);break;
    case D_DEFAULT:json_object_del(a,"modelSelection");json_object_del(a,"runtimeModes");break;
    case D_RUNTIME:{
        int j=runtimeIndex(a);
        for(int i=0;i<4;i++){
            j=(j+step+4)%4;
            if(!GET(a,"runtimeModes")||inList(GET(a,"runtimeModes"),tpModes[j])){putString(a,"runtimeMode",tpModes[j]);break;}
        }break;
    }
    case D_INTERACTION:putString(a,"interactionMode",!strcmp(str(a,"interactionMode"),"plan")?"default":"plan");break;
    case D_WORKSPACE:putInt(a,"checkout",(NUM(a,"checkout")+3+step)%3);break;
    case D_ORIGIN:json_object_set_new(a,"origin",json_boolean(!IS(a,"origin")));break;
    case D_BASE:
        if(keyboard("Base ref on the host",str(a,"baseRef"))){
            putString(a,"baseRef",entry);json_object_set_new(a,"origin",json_boolean(!strncmp(entry,"origin/",7)));
        }break;
    case D_BRANCH:if(keyboard("New branch",str(a,"branch")))putString(a,"branch",entry);break;
    case D_PATH:if(keyboard("Full worktree path",str(a,"worktreePath")))putString(a,"worktreePath",entry);break;
    case D_MODE:{
        int j=(NUM(a,"delivery")+4+step)%4;
        if(j==2&&IS(a,"fresh"))j+=step;
        putInt(a,"delivery",j);break;
    }
    case D_FRESH:
        json_object_set_new(a,"fresh",json_boolean(!IS(a,"fresh")));
        if(IS(a,"fresh")&&NUM(a,"delivery")==2)putInt(a,"delivery",0);
        break;
    case -1:case D_SEND:reviewDraft(a);break;
    }
}
static void openCreated(const char *pid,const char *id,const char *name){
    leaveOverlay();chooseTab(PROJECT_TAB);inboxFetched=0;
    for(int j=0;j<nproj;j++)if(!strcmp(projs[j].id,pid)){
        didLaunch(j,id,name);return;
    }
    loadProjects(false);strcpy(status,"Created. Use Find to open this thread");
}
static void draftSaved(const Remote *r){
    Page *draft=parentKind(NEW_DRAFT);bool create=draft!=NULL;
    if(!draft)draft=parentKind(SEND_DRAFT);
    if(!draft)return;
    forgetDraft(draft->args);
    if(create)openCreated(str(r->args,"projectId"),str(r->value,"threadId"),str(r->args,"title"));
    else{
        bool same=!strcmp(str(r->args,"threadId"),thread);
        leaveOverlay();inboxFetched=0;
        if(same&&!ws)latest();
        if(!*status)strcpy(status,"Message sent");
    }
}
