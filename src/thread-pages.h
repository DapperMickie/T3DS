/* Each sheet owns its drafts. Only the confirmation page owns a write. */
enum {
    TP_REFRESH=400,TP_MODEL,TP_RUNTIME,TP_INTERACTION,TP_SEARCH,TP_PROVIDER,TP_CHOOSE,
    TP_SETTING,TP_VALUE,TP_SAVE,TP_MESSAGE,TP_EDIT,TP_CANCEL,TP_UP,TP_DOWN,TP_STEER,
    TP_RUN,TP_REQUEST,TP_DECISION,TP_ANSWER,TP_CUSTOM,TP_CLEAR,TP_SUBMIT,TP_DISMISS
};
static const char *tpModes[]={"approval-required","auto-accept-edits","auto","full-access","default","plan"};
static const char *tpLabels[]={"Ask for approval","Auto-accept edits","Auto","Full access","Default","Plan"};
static Page *modelDraft(void){
    Page *draft=parentKind(NEW_DRAFT);return draft?draft:parentKind(SCHEDULE_EDIT);
}
static const char *tpValue(json_t *v){
    return json_is_true(v)?"On":json_is_false(v)?"Off":json_is_string(v)?json_string_value(v):"Default";
}
static json_t *tpFind(json_t *list,const char *id){
    size_t i;json_t *v;
    EACH(list,i,v)if(!strcmp(str(v,"id"),id))return v;
    return NULL;
}
static json_t *tpTarget(Page *p){
    return json_pack("{s:s}","threadId",str(p->args,"threadId"));
}
static void tpShow(int kind,int mode,json_t *args,json_t *data){
    int before=depth;showPage(kind,args);
    if(depth==before){json_decref(data);return;}
    Page *p=currentPage();p->mode=mode;p->data=data;renderPage();
}
static void tpRead(Page *p){
    json_t *args=tpTarget(p);
    bool queue=p->kind==QUEUE_PAGE;
    if(queue){
        putString(args,"action","list");/* Include neighbours so moves across page boundaries keep their exact destination. */
        putInt(args,"cursor",p->index?p->index-1:0);putInt(args,"limit",p->index?53:52);
    }
    json_t *v=rpc(queue?"t3_queue":"t3_thread_configure",args);
    json_decref(p->data);p->data=v;
    sel=listY=p->scroll=0;renderPage();
}
static void threadPageOpen(int kind,json_t *context){
    const char *id=str(context,"threadId");if(!*id)return;
    if(kind==APPROVALS){
        fetchPage(kind,"orchestration.getThreadProjection",
            json_pack("{s:s,s:[s,s]}","threadId",id,"fields","runtimeRequests","turnItems"));
        return;
    }
    int before=depth;showPage(kind,json_incref(context));
    if(depth>before)tpRead(currentPage());
}
static void tpAppend(char *buf,size_t len,const char *s){
    size_t used=strlen(buf);
    if(used+1<len)snprintf(buf+used,len-used,"%s",s);
}
static void tpAnswerText(char *buf,size_t len,json_t *answer){
    if(json_is_array(answer)){
        size_t i;json_t *v;
        EACH(answer,i,v){if(i)tpAppend(buf,len,", ");tpAppend(buf,len,tpValue(v));}
    }else tpAppend(buf,len,answer&&!json_is_null(answer)?tpValue(answer):"Skipped");
}
static void tpConfirm(Page *p,const char *tool,json_t *args,const char *label,const char *preview){
    Page *ctx=parentKind(CONTEXT);
    char summary[8192]={0};
    json_t *model=GET(args,"modelSelection"),*it;size_t i;
    if(model){
        snprintf(summary,sizeof summary,"%s\n%s\n",str(model,"model"),str(model,"instanceId"));
        EACH(GET(model,"options"),i,it){
            tpAppend(summary,sizeof summary,"\n");tpAppend(summary,sizeof summary,str(it,"id"));
            tpAppend(summary,sizeof summary,"    ");tpAppend(summary,sizeof summary,tpValue(GET(it,"value")));
        }
    }else if(GET(args,"decision")){
        json_t *o=json_array_get(GET(p->data,"options"),options[sel].arg);
        snprintf(summary,sizeof summary,"%s\n%s\n%s",str(o,"warning"),str(p->data,"prompt"),str(p->data,"reason"));
    }else if(GET(args,"answers")||!strcmp(str(args,"type"),"thread.user-input.dismiss")){
        EACH(GET(p->data,"questions"),i,it){
            tpAppend(summary,sizeof summary,str(it,"question"));tpAppend(summary,sizeof summary,"\n");
            tpAnswerText(summary,sizeof summary,GET(GET(args,"answers"),str(it,"id")));tpAppend(summary,sizeof summary,"\n\n");
        }
    }
    confirmWrite(tool,args,label,ctx?str(ctx->args,"title"):str(p->args,"title"),*summary?summary:preview,
                 strcmp(tool,"orchestration.dispatchCommand")!=0);
}
static json_t *tpCommand(Page *p,const char *type){
    char id[72];snprintf(id,sizeof id,"t3ds-%llu-%u",(unsigned long long)osGetTime(),++serial);
    return json_pack("{s:s,s:s,s:s}","type",type,"commandId",id,"threadId",str(p->args,"threadId"));
}
static void tpCatalog(Page *p,const char *search,int mode){
    json_t *args=json_object();
    if(search&&*search)putString(args,"search",search);
    json_t *v=rpc("orchestrator_capabilities",args);if(!v)return;
    json_t *providers=GET(v,"providers"),*provider;size_t i;
    if(mode==TP_RUNTIME){
        EACH(providers,i,provider)if(!strcmp(str(provider,"providerInstanceId"),str(GET(p->data,"modelSelection"),"instanceId"))){
            tpShow(THREAD_PICKER,mode,json_incref(p->args),json_incref(provider));
            json_decref(v);return;
        }
        strcpy(status,"Current provider unavailable");json_decref(v);return;
    }
    if(p->kind==MODELS){
        json_decref(p->data);p->data=v;sel=listY=p->scroll=0;
    }else tpShow(MODELS,TP_MODEL,json_incref(p->args),v);
}
static json_t *tpItem(Page *p,json_t *req){
    json_t *items=GET(p->data,"turnItems");
    const char *type=!strcmp(str(req,"kind"),"user_input")?"user_input_request":"approval_request";
    for(size_t n=json_array_size(items);n;n--){
        json_t *v=json_array_get(items,n-1);
        if(!strcmp(str(v,"type"),type)&&!strcmp(str(v,"requestId"),str(req,"id")))return v;
    }
    return NULL;
}
static json_t *tpQuestion(Page *p){return json_array_get(GET(p->data,"questions"),p->index);}
static json_t *tpChoice(json_t *v){return GET(v,"value")?GET(v,"value"):GET(v,"label");}
static void tpQuestionRows(Page *p){
    json_t *q=tpQuestion(p),*a=GET(GET(p->args,"answers"),str(q,"id")),*v;size_t i;
    char titleText[64];snprintf(titleText,sizeof titleText,"Question %d / %u",p->index+1,(unsigned)json_array_size(GET(p->data,"questions")));
    rowName(p,titleText,"Review");
    EACH(GET(q,"options"),i,v){
        bool checked=json_equal(a,tpChoice(v))||inList(a,tpValue(tpChoice(v)));
        option(TP_ANSWER,i,str(v,"label"),checked?"Selected":"",str(v,"description"));
    }
    if(!json_is_false(GET(q,"allowCustomAnswer")))action(TP_CUSTOM,"Write an answer");
    if(a)action(TP_CLEAR,"Clear answer");
    if(p->index)action(W_PREV,"Previous question");
    if(json_array_get(GET(p->data,"questions"),p->index+1))action(W_MORE,"Next question");
    action(TP_SUBMIT,"Review answers");
    if(IS(p->args,"dismissible"))action(TP_DISMISS,"Dismiss request");
}
static void threadPageRows(Page *p){
    json_t *d=p->data,*v,*m=GET(d,"modelSelection");size_t i;
    if(p->kind==OPTIONS){
        rowName(p,"Thread settings","Refresh");
        if(d){
            option(TP_MODEL,0,"Provider and model",str(m,"model"),str(m,"instanceId"));
            option(TP_RUNTIME,0,"Permissions",str(d,"runtimeMode"),NULL);
            option(TP_INTERACTION,0,"Interaction",str(d,"interactionMode"),NULL);
        }
        action(TP_REFRESH,"Refresh settings");
    }else if(p->kind==MODELS){
        rowName(p,"Providers","Search");
        EACH(GET(d,"providers"),i,v){
            const char *name=str(v,"displayName");char count[32];
            snprintf(count,sizeof count,"%u%s model%s",(unsigned)json_array_size(GET(v,"models")),NUM(v,"omittedModels")?"+":"",json_array_size(GET(v,"models"))==1&&!NUM(v,"omittedModels")?"":"s");
            if(json_array_size(GET(v,"models")))option(TP_PROVIDER,i,*name?name:str(v,"driverKind"),count,str(v,"providerInstanceId"));
        }
        action(TP_SEARCH,"Search all models");
    }else if(p->kind==THREAD_OPTIONS){
        rowName(p,"Model settings",modelDraft()?"Use model":"Review");
        EACH(GET(d,"options"),i,v){
            json_t *chosen=tpFind(GET(GET(p->args,"selection"),"options"),str(v,"id"));
            option(TP_SETTING,i,str(v,"id"),tpValue(GET(chosen,"value")),NULL);
        }
        action(TP_SAVE,modelDraft()?"Use this model":"Review model change");
    }else if(p->kind==QUEUE_PAGE){
        rowName(p,"Message queue","Refresh");
        if(p->index)action(W_PREV,"Previous page");
        EACH(GET(d,"items"),i,v){
            int offset=(int)i-(p->index?1:0);
            if(offset<0||offset>=50)continue;
            char number[24];snprintf(number,sizeof number,"#%u",(unsigned)(p->index+offset+1));
            option(TP_MESSAGE,i,*str(v,"text")?str(v,"text"):"Attachment",number,NULL);
        }
        if(json_array_get(GET(d,"items"),p->index?51:50))action(W_MORE,"Next page");
        action(TP_REFRESH,"Refresh queue");
    }else if(p->kind==APPROVALS){
        rowName(p,"Pending requests","Refresh");
        EACH(GET(d,"runtimeRequests"),i,v){
            const char *k=str(v,"kind");
            if(strcmp(str(v,"status"),"pending")||!strcmp(k,"auth_refresh")||!strcmp(k,"dynamic_tool_call"))continue;
            json_t *it=tpItem(p,v);bool input=!strcmp(k,"user_input");
            const char *s=input?str(json_array_get(GET(it,"questions"),0),"header"):str(it,"prompt");
            option(TP_REQUEST,i,*s?s:k,input?"Answer":"Review",str(v,"createdAt"));
        }
        action(TP_REFRESH,"Refresh requests");
    }else if(p->kind==THREAD_QUESTIONS)tpQuestionRows(p);
    else switch(p->mode){
    case TP_RUNTIME:case TP_INTERACTION:
        rowName(p,p->mode==TP_RUNTIME?"Permissions":"Interaction","");
        for(int j=p->mode==TP_RUNTIME?0:4;j<(p->mode==TP_RUNTIME?4:6);j++){
            if(GET(d,"runtimeModes")&&!inList(GET(d,"runtimeModes"),tpModes[j]))continue;
            option(p->mode,j,tpLabels[j],NULL,NULL);
        }break;
    case TP_PROVIDER:
        rowName(p,"Choose model","");
        EACH(GET(d,"models"),i,v)option(TP_CHOOSE,i,*str(v,"label")?str(v,"label"):str(v,"id"),IS(v,"favorite")?"Favorite":"",str(v,"id"));
        break;
    case TP_SETTING:
        rowName(p,str(d,"id"),"");
        option(TP_VALUE,-1,"Provider default",GET(d,"default")?tpValue(GET(d,"default")):"",NULL);
        EACH(GET(d,"values"),i,v)option(TP_VALUE,i,tpValue(v),NULL,NULL);
        break;
    case TP_MESSAGE:{
        rowName(p,"Queued message","");
        Page *q=parentKind(QUEUE_PAGE);int j=NUM(p->args,"position");
        if(!IS(d,"truncated")&&strlen(str(d,"text"))<=512)action(TP_EDIT,"Edit text");
        if(j>0)action(TP_UP,"Move up");
        if(json_array_get(GET(q->data,"items"),j+1)&&(json_array_get(GET(q->data,"items"),j+2)||!json_is_integer(GET(q->data,"nextCursor"))))action(TP_DOWN,"Move down");
        action(TP_STEER,"Steer active run");action(TP_CANCEL,"Remove from queue");break;
    }
    case TP_STEER:
        rowName(p,"Active run","");
        EACH(GET(d,"runs"),i,v)if(!strcmp(str(v,"status"),"running"))option(TP_RUN,i,"Steer now",NULL,str(v,"id"));
        break;
    case TP_DECISION:
        rowName(p,"Approval","");
        EACH(GET(d,"options"),i,v)option(TP_DECISION,i,str(v,"label"),NULL,str(v,"warning"));
        break;
    default:rowName(p,"Loading","");
    }
}
static void tpDetails(json_t *v){
    if(!v)return;
    if(GET(v,"values")){
        char values[400]={0};tpAnswerText(values,sizeof values,GET(v,"values"));gap();
        note(str(v,"id"),EMPHASIS);pair("Choices",values);
        pair("Default",tpValue(GET(v,"default")));return;
    }
    if(json_is_string(v)||json_is_array(v)){
        char buf[640]={0};tpAnswerText(buf,sizeof buf,v);note(buf,PLAIN);return;
    }
    const char *key;json_t *value;
    json_object_foreach(v,key,value)if(json_is_string(value)||json_is_boolean(value))pair(key,tpValue(value));
}
static void threadPageText(Page *p){
    json_t *d=p->data,*v;size_t i;
    if(!d)return;
    int code=sel>=0&&sel<optionCount?options[sel].code:0;
    int arg=code?options[sel].arg:0;
    note(str(p->args,"title"),FADED);
    if(p->kind==OPTIONS){
        v=GET(d,"modelSelection");note(str(v,"model"),EMPHASIS);pair("Provider",str(v,"instanceId"));
        json_t *o;EACH(GET(v,"options"),i,o)pair(str(o,"id"),tpValue(GET(o,"value")));
        gap();pair("Permissions",str(d,"runtimeMode"));pair("Interaction",str(d,"interactionMode"));
        note("Choose the current model to adjust its options.",FADED);
    }else if(p->kind==MODELS){
        v=json_array_get(GET(d,"providers"),arg);
        if(code==TP_PROVIDER){
            note(str(v,"displayName"),EMPHASIS);note(str(v,"providerInstanceId"),FADED);
            namesLine("Models",GET(v,"models"),"id");
        }
        note("Search by model name or ID to include unlisted models.",FADED);
    }else if(p->kind==THREAD_OPTIONS){
        note(str(d,"id"),EMPHASIS);pair("Provider",str(GET(p->args,"selection"),"instanceId"));
        note("Unspecified options use provider defaults.",FADED);
        if(code==TP_SETTING)tpDetails(json_array_get(GET(d,"options"),arg));
    }else if(p->kind==QUEUE_PAGE){
        if(!json_array_get(GET(d,"items"),p->index?1:0))note("No queued messages here.",FADED);
        if(code==TP_MESSAGE){
            v=json_array_get(GET(d,"items"),arg);note(str(v,"text"),PLAIN);
            if(IS(v,"truncated"))note("Open for more text.",FADED);
        }
    }else if(p->kind==APPROVALS){
        if(optionCount==1)note("No pending requests.",FADED);
        if(code!=TP_REQUEST)return;
        v=json_array_get(GET(d,"runtimeRequests"),arg);json_t *it=tpItem(p,v);
        note(str(v,"kind"),EMPHASIS);note(str(it,"prompt"),PLAIN);note(str(it,"reason"),FADED);
        note(str(json_array_get(GET(it,"questions"),0),"question"),PLAIN);
        note(str(GET(v,"responseCapability"),"reason"),REMOVED);
        if(!it)note("Request details unavailable. Refresh before responding.",REMOVED);
    }else if(p->kind==THREAD_QUESTIONS){
        json_t *q=tpQuestion(p),*a=GET(GET(p->args,"answers"),str(q,"id"));
        note(str(q,"header"),EMPHASIS);note(str(q,"question"),PLAIN);
        if(IS(q,"multiSelect"))note("Choose all that apply.",FADED);
        if(NUM(q,"minSelections"))countPair("Minimum choices",NUM(q,"minSelections"));
        if(json_is_false(GET(q,"required")))note("Optional",FADED);
        if(code==TP_ANSWER){
            v=json_array_get(GET(q,"options"),arg);gap();note(str(v,"label"),EMPHASIS);
            note(str(v,"description"),PLAIN);note(str(v,"preview"),FADED);
        }
        if(a){gap();note("Your answer",EMPHASIS);tpDetails(a);}
    }else switch(p->mode){
    case TP_PROVIDER:
        v=json_array_get(GET(d,"models"),arg);note(str(v,"id"),EMPHASIS);
        namesLine("Options",GET(v,"options"),"id");note("Changing models resets model options.",FADED);break;
    case TP_SETTING:tpDetails(d);break;
    case TP_MESSAGE:
        note(str(d,"text"),PLAIN);
        if(IS(d,"truncated"))note("Preview truncated by server.",REMOVED);
        else if(strlen(str(d,"text"))>512)note("Too long for keyboard editing.",FADED);
        break;
    case TP_STEER:
        if(!optionCount)note("No running turn to steer.",FADED);
        else{note("Send to the running turn now",EMPHASIS);note(str(stack[depth-2].data,"text"),PLAIN);}
        break;
    case TP_DECISION:
        note(str(d,"appName"),EMPHASIS);note(str(d,"prompt"),PLAIN);note(str(d,"reason"),FADED);
        pair("Full access exception",str(d,"fullAccessOverride"));
        if(GET(d,"pushHooks"))tpDetails(GET(d,"pushHooks"));
        if(code==TP_DECISION){
            v=json_array_get(GET(d,"options"),arg);
            gap();note(str(v,"label"),EMPHASIS);note(str(v,"warning"),REMOVED);
        }
        break;
    case TP_RUNTIME:case TP_INTERACTION:
        if(code){note(tpLabels[arg],EMPHASIS);note(tpModes[arg],FADED);}
        if(code&&arg==3)note("Grants the agent full access to the host without routine approval prompts.",REMOVED);
        if(!optionCount)note("No modes advertised.",FADED);
        break;
    }
}
static void tpOpenRequest(Page *p,int arg){
    json_t *r=json_array_get(GET(p->data,"runtimeRequests"),arg),*it=tpItem(p,r);
    const char *cap=str(GET(r,"responseCapability"),"type");
    bool input=!strcmp(str(r,"kind"),"user_input");
    if(!it||(strcmp(cap,"live")&&(!input||strcmp(cap,"message")))){
        strcpy(status,"Cannot respond. Refresh requests");return;
    }
    json_t *args=tpTarget(p);putString(args,"requestId",str(r,"id"));
    if(input){
        json_t *answers=json_object(),*q;size_t i;
        json_object_set_new(args,"answers",answers);
        EACH(GET(it,"questions"),i,q)if(GET(q,"initialAnswer")&&!json_is_false(GET(q,"allowCustomAnswer")))
            json_object_set(answers,str(q,"id"),GET(q,"initialAnswer"));
        if(!strcmp(cap,"message")||!strcmp(str(it,"responseMode"),"message"))json_object_set_new(args,"dismissible",json_true());
        tpShow(THREAD_QUESTIONS,0,args,json_incref(it));
    }else{
        json_t *copyItem=json_copy(it);
        if(!GET(it,"options"))json_object_set_new(copyItem,"options",json_pack("[{s:s,s:s},{s:s,s:s}]",
            "label","Allow once","decision","accept","label","Decline","decision","decline"));
        tpShow(THREAD_PICKER,TP_DECISION,args,copyItem);
    }
}
static void tpRespond(Page *p,int code,int arg){
    json_t *answers=GET(p->args,"answers"),*q=tpQuestion(p),*v;size_t i;
    const char *id=str(q,"id");json_t *a=GET(answers,id);
    if(code==W_PREV||code==W_MORE){p->index+=code==W_MORE?1:-1;sel=listY=p->scroll=0;return;}
    if(code==TP_CLEAR){json_object_del(answers,id);return;}
    if(code==TP_CUSTOM){
        if(keyboard("Your answer",json_is_string(a)?json_string_value(a):""))putString(answers,id,entry);
        return;
    }
    if(code==TP_ANSWER){
        json_t *choice=tpChoice(json_array_get(GET(q,"options"),arg));
        if(!IS(q,"multiSelect"))json_object_set(answers,id,choice);
        else{
            if(!json_is_array(a)){a=json_array();json_object_set_new(answers,id,a);}
            EACH(a,i,v)if(json_equal(choice,v)){json_array_remove(a,i);return;}
            json_array_append(a,choice);
        }
        return;
    }
    bool dismiss=code==TP_DISMISS;
    json_t *cmd=tpCommand(p,dismiss?"thread.user-input.dismiss":"runtime-request.respond");
    putString(cmd,"requestId",str(p->args,"requestId"));
    const char *label="Send answers";char *summary=NULL;
    if(dismiss){label="Dismiss request";summary=json_dumps(GET(p->data,"questions"),JSON_INDENT(2));}
    else if(code==TP_DECISION){
        v=json_array_get(GET(p->data,"options"),arg);putString(cmd,"decision",str(v,"decision"));
        label=str(v,"label");
        json_t *review=json_pack("{s:O,s:O}","decision",v,"request",p->data);
        summary=json_dumps(review,JSON_INDENT(2));json_decref(review);
    }else{
        json_t *out=json_copy(answers),*review=json_array();
        EACH(GET(p->data,"questions"),i,q){
            id=str(q,"id");a=GET(out,id);
            int min=NUM(q,"minSelections");bool multi=IS(q,"multiSelect"),optional=json_is_false(GET(q,"required"));
            if(multi&&!a&&!IS(q,"required")){a=json_array();json_object_set_new(out,id,a);}
            if(optional&&!a&&!json_array_size(GET(q,"options"))){putString(out,id,"");a=GET(out,id);}
            if((!a&&!optional)||(multi&&((IS(q,"required")&&min&&!json_is_array(a))||
                (json_is_array(a)&&((IS(q,"required")&&!json_array_size(a))||(json_array_size(a)&&json_array_size(a)<(size_t)min)))))){
                p->index=(int)i;sel=listY=p->scroll=0;strcpy(status,"Complete this question first");
                json_decref(cmd);json_decref(out);json_decref(review);return;
            }
            json_array_append_new(review,json_pack("{s:s,s:O}","question",str(q,"question"),"answer",a?a:json_null()));
        }
        json_object_set_new(cmd,"answers",out);summary=json_dumps(review,JSON_INDENT(2));json_decref(review);
    }
    if(summary)tpConfirm(p,"orchestration.dispatchCommand",cmd,label,summary);
    else json_decref(cmd);
    free(summary);
}
static void tpQueuePick(Page *p,int code,int arg){
    Page *root=parentKind(QUEUE_PAGE);json_t *items=GET(root->data,"items");
    if(code==W_PREV||code==W_MORE){
        root->index+=code==W_MORE?50:-50;tpRead(root);return;
    }
    if(code==TP_STEER){
        int before=depth;
        fetchPage(THREAD_PICKER,"orchestration.getThreadProjection",
            json_pack("{s:s,s:[s]}","threadId",str(root->args,"threadId"),"fields","runs"));
        if(depth>before){currentPage()->mode=TP_STEER;renderPage();}
        return;
    }
    Page *message=code==TP_RUN?&stack[depth-2]:p;
    json_t *item=code==TP_MESSAGE?json_array_get(items,arg):message->data;
    json_t *args=tpTarget(root);putString(args,"queuedRunId",str(item,"queuedRunId"));
    if(code==TP_MESSAGE){
        putString(args,"action","read");json_t *full=rpc("t3_queue",args);
        if(full){json_t *a=json_copy(root->args);putInt(a,"position",arg);tpShow(THREAD_PICKER,TP_MESSAGE,a,full);}
        return;
    }
    const char *preview=str(item,"text"),*label="Remove from queue";
    if(code==TP_EDIT){
        if(!keyboard("Edit queued text",preview)){json_decref(args);return;}
        putString(args,"action","edit");putString(args,"text",entry);label="Replace queued text";
    }else if(code==TP_UP||code==TP_DOWN){
        int j=NUM(message->args,"position")+(code==TP_UP?-1:2);
        json_t *before=json_array_get(items,j);
        putString(args,"action","reorder");
        json_object_set(args,"beforeRunId",before?GET(before,"queuedRunId"):json_null());
        label=code==TP_UP?"Move message up":"Move message down";
    }else if(code==TP_RUN){
        putString(args,"action","promote_to_steer");label="Steer active run";
        putString(args,"targetRunId",str(json_array_get(GET(p->data,"runs"),arg),"id"));
    }else if(code==TP_CANCEL)putString(args,"action","cancel");
    else{json_decref(args);return;}
    char summary[2048]={0};
    if(code==TP_EDIT)tpAppend(summary,sizeof summary,"Revised message\n");
    if(IS(item,"truncated"))tpAppend(summary,sizeof summary,"Only the first part of this message is shown.\n");
    tpAppend(summary,sizeof summary,code==TP_EDIT?str(args,"text"):str(item,"text"));
    tpConfirm(root,"t3_queue",args,label,summary);
}
static void threadPagePick(Page *p,int code,int arg,int delta){
    (void)delta;
    json_t *d=p->data,*v,*args;
    if(code==-1)code=p->kind==MODELS?TP_SEARCH:p->kind==THREAD_OPTIONS?TP_SAVE:p->kind==THREAD_QUESTIONS?TP_SUBMIT:TP_REFRESH;
    if(code==TP_REFRESH){
        if(p->kind==APPROVALS)reloadPage();else if(p->kind==QUEUE_PAGE||p->kind==OPTIONS)tpRead(p);
        return;
    }
    if(p->kind==THREAD_QUESTIONS||code==TP_DECISION){tpRespond(p,code,arg);return;}
    if(p->kind==QUEUE_PAGE||p->mode==TP_MESSAGE||p->mode==TP_STEER){tpQueuePick(p,code,arg);return;}
    switch(code){
    case TP_REQUEST:tpOpenRequest(p,arg);break;
    case TP_MODEL:tpCatalog(p,NULL,TP_MODEL);break;
    case TP_SEARCH:
        if(keyboard("Search model name or ID","")){
            if(strlen(entry)>200)strcpy(status,"Search is too long");
            else tpCatalog(p,entry,TP_MODEL);
        }break;
    case TP_RUNTIME:case TP_INTERACTION:{
        if(p->kind==OPTIONS){
            if(code==TP_RUNTIME)tpCatalog(p,NULL,code);
            else tpShow(THREAD_PICKER,code,json_incref(p->args),json_object());
            break;
        }
        bool runtime=code==TP_RUNTIME;
        args=tpCommand(p,runtime?"thread.runtime-mode.set":"thread.interaction-mode.set");
        putString(args,runtime?"runtimeMode":"interactionMode",tpModes[arg]);
        tpConfirm(p,"orchestration.dispatchCommand",args,runtime?"Change permissions":"Change interaction",
            arg==3?"Full access. The agent can act without routine approval prompts.":tpLabels[arg]);break;
    }
    case TP_PROVIDER:
        tpShow(THREAD_PICKER,code,json_incref(p->args),json_incref(json_array_get(GET(d,"providers"),arg)));break;
    case TP_CHOOSE:{
        v=json_array_get(GET(d,"models"),arg);
        const char *instance=str(d,"providerInstanceId"),*model=str(v,"id");
        Page *draft=modelDraft();
        json_t *old=GET(draft?draft->args:parentKind(OPTIONS)->data,"modelSelection");
        bool same=!strcmp(instance,str(old,"instanceId"))&&!strcmp(model,str(old,"model"));
        json_t *selection=json_pack("{s:s,s:s,s:[]}","instanceId",instance,"model",model,"options");
        if(same&&json_is_array(GET(old,"options")))json_object_set_new(selection,"options",json_deep_copy(GET(old,"options")));
        args=json_copy(p->args);json_object_set_new(args,"selection",selection);
        tpShow(THREAD_OPTIONS,0,args,json_incref(v));break;
    }
    case TP_SETTING:
        tpShow(THREAD_PICKER,code,json_incref(p->args),json_incref(json_array_get(GET(d,"options"),arg)));break;
    case TP_VALUE:{
        json_t *list=GET(GET(p->args,"selection"),"options");size_t i;
        EACH(list,i,v)if(!strcmp(str(v,"id"),str(d,"id"))){json_array_remove(list,i);break;}
        if(arg>=0)json_array_append_new(list,json_pack("{s:s,s:O}","id",str(d,"id"),"value",json_array_get(GET(d,"values"),arg)));
        previousPage();break;
    }
    case TP_SAVE:{
        Page *draft=modelDraft();
        if(draft){
            Page *picker=parentKind(THREAD_PICKER);
            json_object_set(draft->args,"modelSelection",GET(p->args,"selection"));
            if(picker)json_object_set(draft->args,"runtimeModes",GET(picker->data,"runtimeModes"));
            if(!picker||!GET(picker->data,"runtimeModes"))json_object_del(draft->args,"runtimeModes");
            if(GET(draft->args,"runtimeModes")&&!inList(GET(draft->args,"runtimeModes"),str(draft->args,"runtimeMode")))
                putString(draft->args,"runtimeMode",tpModes[0]);
            while(currentPage()!=draft)previousPage();
            break;
        }
        args=tpTarget(p);v=GET(p->args,"selection");json_object_set(args,"modelSelection",v);
        char *summary=json_dumps(v,JSON_INDENT(2));
        if(summary)tpConfirm(p,"t3_thread_configure",args,"Apply model settings",summary);else json_decref(args);
        free(summary);break;
    }
    }
}
static void threadPageSaved(const Remote *r){
    (void)r;
    Page *root=parentKind(QUEUE_PAGE);
    if(!root)root=parentKind(OPTIONS);
    if(!root)root=parentKind(APPROVALS);
    if(!root||saving())return;
    while(currentPage()!=root)previousPage();
    if(!depth)return;
    Page *p=currentPage();
    if(p->kind==APPROVALS){sel=listY=p->scroll=0;json_decref(p->data);p->data=NULL;reloadPage();}
    else{p->index=0;tpRead(p);}
    if(!*status)strcpy(status,"Saved");
}
