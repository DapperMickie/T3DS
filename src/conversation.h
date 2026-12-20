/* One visible row per message. T3 can send a message and its turn item in
   either order, then update each independently or with one mirrored delta.
   Keep the two bases separate. Offsets count JavaScript UTF-16 code units. */
static struct {
    char request[16];
    json_int_t sequence;
    bool needSnapshot,haveSnapshot,fullUpdates,writing,unread;
    u64 retryAt,deadline;
    unsigned retries;
    json_t *tail; /* Borrowed until a structural change. */
    int tailLine;
    WrapPoint wrap[2];
} feed;
static void redrawMessages(void){
    feed.tail=NULL;changed=true;
}
static void subscribeThread(bool first){
    if(first){
        feed.fullUpdates=false;
        snprintf(feed.request,sizeof feed.request,"%u",++serial);
    }else{
        char cancel[80];
        snprintf(cancel,sizeof cancel,"{\"_tag\":\"Interrupt\",\"requestId\":\"%s\"}",feed.request);
        enqueue(cancel);
        snprintf(feed.request,sizeof feed.request,"%u",++serial);
        /* A server with a different delta base can still send full rows. */
        feed.fullUpdates=true;
    }
    feed.haveSnapshot=feed.needSnapshot=false;
    feed.retryAt=0;feed.deadline=osGetTime()+45000;
    feed.sequence=-1;
    /* No work log expands on this screen. Let T3 fold old tool bodies so
       the bounded snapshot has room for more of the actual conversation. */
    json_t *req=json_pack("{s:s,s:s,s:s,s:{s:s,s:b,s:b,s:b,s:b,s:b},s:[]}",
        "_tag","Request","id",feed.request,"tag","orchestration.subscribeThread",
        "payload","threadId",thread,"acceptBoundedSnapshot",1,"acceptTextDeltas",!feed.fullUpdates,
        "requestCompletionMarker",1,"acceptDeferredWork",1,"acceptCompactItemBodies",1,"headers");
    char *data=json_dumps(req,JSON_COMPACT);json_decref(req);
    if(data){enqueue(data);free(data);}else broken=true;
}
static json_t *turnMessage(const char *id){
    const char *key;json_t *m;
    if(!*id)return NULL;
    json_object_foreach(messages,key,m){
        (void)key;
        if(!strcmp(str(m,"turnId"),id))return m;
    }
    return NULL;
}
static bool isChatItem(json_t *item){
    const char *type=str(item,"type");
    return !strcmp(type,"user_message")||!strcmp(type,"assistant_message");
}
static bool chatHidden(json_t *item){
    return !strcmp(str(item,"createdBy"),"system")||json_is_true(GET(item,"workflowScript"))||
           json_is_object(GET(item,"delegatedCompletion"))||json_is_object(GET(item,"notification"));
}
static void changeRow(json_t *row){
    if(feed.tail!=row)feed.tail=NULL;
    changed=true;
}
static void updateMessage(json_t *v,bool record){
    const char *id=str(v,"id"),*mid=record?id:str(v,"messageId");
    if(!*mid)mid=id;
    if(!*id||(!record&&!isChatItem(v)))return;
    if(record&&strcmp(str(v,"role"),"user")&&strcmp(str(v,"role"),"assistant"))return;
    json_t *m=GET(messages,mid);
    if(chatHidden(v)){
        if(m){redrawMessages();json_object_del(messages,mid);}
        return;
    }
    bool user=record?!strcmp(str(v,"role"),"user"):!strcmp(str(v,"type"),"user_message");
    if(!m){
        if(json_object_size(messages)>=64){
            redrawMessages();
            json_object_del(messages,json_object_iter_key(json_object_iter(messages)));
        }
        m=json_pack("{s:b}","user",user);
        if(!m||json_object_set_new(messages,mid,m))return;
    }
    if(!record){
        json_object_set(m,"turnId",GET(v,"id"));
        json_object_set_new(m,"progress",json_boolean(!strcmp(str(v,"phase"),"commentary")&&
                            strcmp(str(v,"delivery"),"async")));
    }
    if(json_is_string(GET(v,"runId")))json_object_set(m,"runId",GET(v,"runId"));
    if(json_is_array(GET(v,"attachments"))){
        json_object_set(m,"attachments",GET(v,"attachments"));
        json_object_set_new(m,"files",json_integer(json_array_size(GET(v,"attachments"))));
    }
    /* A replacement is not necessarily an append. Invalidate the wrapped
       suffix even when it is still the same message object. */
    if(m==feed.tail)memset(feed.wrap,0,sizeof feed.wrap);
    json_t *body=GET(v,"text");
    if(json_is_true(GET(v,"textOmitted")))body=GET(m,record?"turn":"record");
    if(json_is_string(body)){
        json_object_set(m,record?"record":"turn",body);
        json_object_set(m,"text",body);
    }
    json_object_set_new(m,"streaming",json_boolean(!user&&json_is_true(GET(v,"streaming"))));
    changeRow(m);
}
static json_t *appendDelta(json_t *base,json_t *delta){
    const char *chunk=str(delta,"chunk");
    json_t *offset=GET(delta,"offset");
    if(!json_is_string(base)||!json_is_string(GET(delta,"chunk"))||!json_is_integer(offset)||
       json_integer_value(offset)!=(json_int_t)utf16Length(json_string_value(base)))return NULL;
    size_t n=json_string_length(base),extra=json_string_length(GET(delta,"chunk"));
    if(!extra)return json_incref(base);
    if(n+extra>1024*1024)return NULL;
    char *text=malloc(n+extra+1);
    if(!text)return NULL;
    memcpy(text,json_string_value(base),n);memcpy(text+n,chunk,extra+1);
    json_t *next=json_stringn_nocheck(text,n+extra);
    free(text);return next;
}
static bool applyTextDelta(json_t *d){
    const char *target=str(d,"target"),*id=str(d,"id"),*mirror=str(d,"mirrorItemId");
    if(!strcmp(target,"plan")){
        if(!runPlan||strcmp(str(runPlan,"id"),id))return true;
        json_t *next=appendDelta(GET(runPlan,"markdown"),d);
        if(!next)return false;
        json_object_set_new(runPlan,"markdown",next);return true;
    }
    bool record=!strcmp(target,"message");
    if(!record&&strcmp(target,"turn-item"))return true;
    json_t *m=record?GET(messages,id):turnMessage(id);
    /* Untracked turn items include private reasoning, never shown as chat. */
    if(!m)return !record;
    if(json_is_true(GET(m,"user")))return false;
    const char *key=record?"record":"turn";
    json_t *base=GET(m,key);
    if(!base)base=GET(m,"text");
    if(*mirror&&(strcmp(str(m,"turnId"),mirror)||
       (GET(m,"turn")&&!json_equal(GET(m,"turn"),base))))return false;
    json_t *next=appendDelta(base,d);
    if(!next)return false;
    json_t *shown=GET(m,"text");
    size_t before=json_string_length(shown),after=json_string_length(next);
    bool samePrefix=shown&&(base==shown||!memcmp(json_string_value(shown),json_string_value(next),
                         before<after?before:after));
    json_object_set(m,key,next);
    if(*mirror)json_object_set(m,"turn",next);
    /* Split deltas can trail their mirror by more than one frame. Advance
       both wire bases, but never flicker back to a shorter prefix. */
    if(samePrefix&&before>after&&!json_is_true(GET(d,"done"))){json_decref(next);return true;}
    if(feed.tail==m&&(!samePrefix||after<before))memset(feed.wrap,0,sizeof feed.wrap);
    json_object_set_new(m,"text",next);
    json_object_set_new(m,"streaming",json_boolean(!json_is_true(GET(d,"done"))));
    changeRow(m);return true;
}
static void receiveSnapshot(json_t *part){
    json_t *p=GET(part,"projection");
    if(*str(GET(p,"thread"),"id")&&strcmp(str(GET(p,"thread"),"id"),thread))return;
    clearActivity();redrawMessages();json_object_clear(messages);received=true;
    feed.haveSnapshot=true;feed.retries=0;feed.retryAt=0;
    if(!strncmp(status,"Stream lost.",12)||!strncmp(status,"Live connection failed.",23))status[0]=0;
    feed.sequence=json_integer_value(GET(part,"snapshotSequence"));
    clearConversationInfo();
    conversationInfo=json_incref(GET(p,"thread"));
    requirements=json_incref(GET(p,"runtimeRequests"));
    if(!json_is_false(GET(part,"hasMoreHistory")))historyCursor=json_incref(GET(part,"historyCursor"));
    json_t *runs=GET(p,"runs"),*plans=GET(p,"plans");
    if(json_array_size(plans))runPlan=json_incref(json_array_get(plans,json_array_size(plans)-1));
    const char *runState=str(conversationInfo,"status");
    if(!*runState&&json_array_size(runs))runState=str(json_array_get(runs,json_array_size(runs)-1),"status");
    if(*runState)COPY(state,runState);
    if(*str(conversationInfo,"title"))COPY(title,str(conversationInfo,"title"));
    /* Bounded snapshots may end in tool work. Retain the last completed
       reply of each earlier run plus any unmapped streaming messages. */
    json_t *visible=GET(p,"turnItems"),*prior=GET(p,"messages");
    json_t *mapped=json_object(),*last=json_object(),*records=json_object();
    size_t i;json_t *v;
    json_array_foreach(visible,i,v)if(*str(v,"messageId"))
        json_object_set_new(mapped,str(v,"messageId"),json_true());
    json_array_foreach(prior,i,v){
        json_object_set(records,str(v,"id"),v);
        if(!strcmp(str(v,"role"),"assistant"))json_object_set(last,str(v,"runId"),v);
    }
    json_array_foreach(prior,i,v){
        if(GET(mapped,str(v,"id"))||chatHidden(v)||json_is_true(GET(v,"streaming")))continue;
        if(strcmp(str(v,"role"),"user")){
            if(GET(last,str(v,"runId"))!=v)continue;
            bool finished=!json_array_size(runs);size_t k;json_t *r;
            json_array_foreach(runs,k,r)if(!strcmp(str(r,"id"),str(v,"runId"))&&
                    !strcmp(str(r,"status"),"completed"))finished=true;
            if(!finished)continue;
        }
        updateMessage(v,true);
    }
    json_array_foreach(visible,i,v){
        if(working(state))updateActivity(v);
        if(!isChatItem(v)){noteApp(v);continue;}
        json_t *r=GET(records,str(v,"messageId"));
        if(r&&chatHidden(r))continue;
        if(r)updateMessage(r,true);
        updateMessage(v,false);
    }
    json_array_foreach(prior,i,v)if(!GET(mapped,str(v,"id"))&&json_is_true(GET(v,"streaming")))
        updateMessage(v,true);
    json_decref(mapped);json_decref(last);json_decref(records);
}
static void threadEvent(json_t *part){
    if(feed.needSnapshot)return;
    if(json_is_object(GET(part,"projection"))){receiveSnapshot(part);return;}
    if(!feed.haveSnapshot)return;
    json_t *event=GET(part,"event"),*payload=GET(event,"payload"),*seq=GET(part,"sequence");
    if(*str(event,"threadId")&&strcmp(str(event,"threadId"),thread))return;
    if(json_is_integer(seq)){
        if(json_integer_value(seq)<=feed.sequence)return;
        feed.sequence=json_integer_value(seq);
    }
    const char *type=str(event,"type");
    if(!strcmp(str(part,"kind"),"text-delta")){
        if(!applyTextDelta(part))feed.needSnapshot=true;
    }else if(!strcmp(type,"message.updated"))updateMessage(payload,true);
    else if(!strcmp(type,"turn-item.updated")){
        if(isChatItem(payload))updateMessage(payload,false);
        else if(noteApp(payload)|updateActivity(payload))changed=true;
    }
    else if(!strcmp(type,"runtime-request.updated"))updateRequirement(payload);
    else if(!strcmp(type,"plan.updated")){
        json_decref(runPlan);runPlan=json_incref(payload);changed=true;
    }else if((!strcmp(type,"run.updated")||!strcmp(type,"run.created"))&&*str(payload,"status")){
        if(!working(str(payload,"status")))clearActivity();
        COPY(state,str(payload,"status"));redrawMessages();
    }else if(!strcmp(type,"thread.metadata-updated")&&*str(payload,"title")){
        COPY(title,str(payload,"title"));changed=true;
    }
}
static void threadUnavailable(void){
    /* A missing/revoked thread is scoped to one RPC. Preserve the shell,
       previews and any unrelated request already awaiting confirmation. */
    feed.request[0]=0;feed.haveSnapshot=feed.needSnapshot=feed.writing=false;
    clearActivity();
    if(view==CHAT&&!waiting())strcpy(status,"Conversation unavailable. Y retries");
    changed=true;
}
static void receiveMessage(json_t *root){
    heartbeatDeadline=0;
    if(!strcmp(str(root,"_tag"),"Pong"))return;
    if(receiveSidebar(root)||receiveThumbnail(root))return;
    if(!*feed.request||strcmp(str(root,"requestId"),feed.request)){
        receiveUsage(root);receiveRemote(root);return;
    }
    if(!strcmp(str(root,"_tag"),"Exit")){threadUnavailable();return;}
    if(strcmp(str(root,"_tag"),"Chunk"))return;
    size_t i;json_t *part;
    json_array_foreach(GET(root,"values"),i,part)threadEvent(part);
    char ack[72];snprintf(ack,sizeof ack,"{\"_tag\":\"Ack\",\"requestId\":\"%s\"}",feed.request);
    enqueue(ack);
}
