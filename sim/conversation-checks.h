static bool inChat(const char *text){
    for(int i=0;i<chat.length;i++)if(strstr(chat.text[i],text))return true;
    return false;
}
static void checkIncrementalWrap(void){
    pushEvent((int)feed.sequence+1,"run.updated",json_pack("{s:s}","status","running"));
    pushEvent((int)feed.sequence+1,"message.updated",json_pack("{s:s,s:s,s:b,s:s}",
        "id","large","role","assistant","streaming",1,"text","Hi"));
    pushEvent((int)feed.sequence+1,"turn-item.updated",json_pack("{s:s,s:s,s:s,s:s,s:b}",
        "id","large-turn","type","assistant_message","messageId","large","text","Hi","streaming",1));
    pushDelta((int)feed.sequence+1,false,"message","large",2," there",false);tick();
    pushDelta((int)feed.sequence+1,false,"turn-item","large-turn",2," t",false);tick();
    assert(inChat("Hi there")&&!strcmp(str(GET(messages,"large"),"turn"),"Hi t"));
    const char *pieces[]={" a word ","that grows"," over the edge of a line.","\n"," Another message",
                           " 🙋","🏽","‍♀️","   goed zo! ","🔥"," a very long line with a break\n\n"};
    int units=8;
    for(int i=0;i<320;i++){
        const char *piece=pieces[i%(sizeof pieces/sizeof *pieces)];
        pushDelta((int)feed.sequence+1,false,"message","large",units,piece,i==319);
        units+=(int)utf16Length(piece);step(0);
        assert(!feed.needSnapshot&&feed.haveSnapshot&&(!i||chat.first==lastLine(&chat)));
        if(i>10)assert(feed.wrap[0].line>feed.tailLine);
        if(i%17!=0&&i!=319)continue;
        /* Verify that resuming from the suffix is pixel-equivalent to a
           full rewrap, including split skin tones, joiners and newlines. */
        int lines=chat.length;
        for(int j=0;j<lines;j++){
            COPY(inspector.text[j],chat.text[j]);inspector.kind[j]=chat.kind[j];
        }
        redrawMessages();step(0);assert(chat.length==lines);
        for(int j=0;j<lines;j++)assert(inspector.kind[j]==chat.kind[j]&&!strcmp(inspector.text[j],chat.text[j]));
    }
    assert(!feed.writing);
}
static void testConversation(void){
    locateSample();
    latest();assert(json_is_true(GET(GET(json_array_get(pending,0),"payload"),"acceptTextDeltas")));
    assert(IS(GET(json_array_get(pending,0),"payload"),"acceptDeferredWork"));
    assert(IS(GET(json_array_get(pending,0),"payload"),"acceptCompactItemBodies"));
    tick();assert(ws&&feed.haveSnapshot);
    size_t before=json_object_size(messages);
    pushEvent(1,"run.updated",json_pack("{s:s}","status","running"));
    pushEvent(2,"turn-item.updated",json_pack("{s:s,s:s,s:s,s:s,s:s,s:b,s:s}",
        "type","assistant_message","id","work","messageId","w","phase","commentary",
        "text","Checking files","streaming",1,"runId","test"));
    tick();assert(inChat("Checking files"));
    pushDelta(3,false,"turn-item","work",14," now",true);
    tick();assert(inChat("Checking files now"));
    pushEvent(4,"message.updated",json_pack("{s:s,s:s,s:b,s:s}","id","answer","role","assistant","streaming",1,"text","Hi"));
    pushEvent(5,"turn-item.updated",json_pack("{s:s,s:s,s:s,s:s,s:b}",
        "id","turn","type","assistant_message","messageId","answer","text","Hi","streaming",1));
    pushDelta(6,true,"message","answer",2," 🚀",false);
    tick();assert(feed.writing&&json_object_size(messages)==before+2&&!inChat("Checking files"));
    assert(inChat("Hi 🚀")&&utf16Length("Hi 🚀")==5);
    assert(chat.first==lastLine(&chat));
    press(KEY_CPAD_UP);int first=chat.first;
    pushDelta(6,true,"message","answer",2,"duplicate",false);
    pushDelta(7,false,"message","answer",5," done",false);
    tick();assert(inChat("Hi 🚀 done")&&feed.unread&&chat.first==first);
    pushDelta(8,false,"turn-item","turn",5," done",false);
    pushDelta(9,false,"turn-item","private-reasoning",123,"Hidden",false);
    pushDelta(10,true,"message","answer",10,"!",true);
    tick();assert(!feed.writing&&!inChat("Hidden")&&inChat("Hi 🚀 done!")&&!inChat("duplicate"));
    assert(!strcmp(str(GET(messages,"answer"),"text"),"Hi 🚀 done!"));
    press(KEY_A);assert(!feed.unread&&chat.first==lastLine(&chat));
    press(KEY_SELECT);
    pushEvent(11,"message.updated",json_pack("{s:s,s:s,s:b,s:s}","id","record","role","assistant","streaming",1,"text","Also"));
    pushDelta(12,false,"message","record",4," arrives",true);tick();
    assert(view==OVERLAY&&inChat("Also arrives"));press(KEY_B);
    pushEvent(13,"plan.updated",json_pack("{s:s,s:s}","id","p","markdown","1."));
    pushDelta(14,false,"plan","p",2," Check",false);tick();
    assert(!strcmp(str(runPlan,"markdown"),"1. Check"));
    pushEvent(15,"run.updated",json_pack("{s:s}","status","completed"));tick();
    assert(!inChat("Checking files"));
    showProgress=PROGRESS_ALL;redrawMessages();tick();assert(inChat("Checking files"));
    showProgress=PROGRESS_HIDDEN;redrawMessages();tick();assert(!inChat("Checking files"));
    showProgress=PROGRESS_LIVE;
    /* An offset mismatch repairs the subscription, leaving other RPCs alone. */
    void *connection=ws;
    pushDelta(16,false,"message","record",723,"bad",false);
    assert(feed.needSnapshot);step(0);
    assert(ws==connection&&feed.fullUpdates&&!feed.haveSnapshot&&strcmp(feed.request,"1"));
    assert(json_is_false(GET(GET(json_array_get(pending,0),"payload"),"acceptTextDeltas")));
    json_t *stale=json_pack("{s:s,s:s}","_tag","Exit","requestId","1");receiveMessage(stale);json_decref(stale);
    tick();assert(feed.haveSnapshot&&ws&&!broken&&!inChat("bad"));
    int writes=simSent;
    simOffline=true;step(0);assert(!ws&&feed.retryAt);
    simOffline=false;now+=2000;tick();assert(ws&&feed.haveSnapshot&&!feed.retryAt&&simSent==writes);
    demoStart();assert(demoStreaming()&&feed.writing);
    press(KEY_CPAD_UP);demoAdvance();assert(feed.unread);
    touchTap(184,216);assert(chat.first==lastLine(&chat)&&!feed.unread);
    for(int i=0;i<48&&demoStreaming();i++)demoAdvance();
    assert(!demoStreaming()&&!feed.writing&&inChat("👍")&&!working(state));
    checkIncrementalWrap();
    press(KEY_B);assert(!feed.retryAt&&!ws&&!messages);
}
