/* Replay real subscription frames through the client. The web shell advances
   the sample one chunk at a time, independently of button presses. */
static void pushPart(json_t *part){
    json_t *frame=json_pack("{s:s,s:s,s:[o]}","_tag","Chunk","requestId",feed.request,"values",part);
    assert(frame);receiveMessage(frame);json_decref(frame);
}
static void pushEvent(int seq,const char *type,json_t *payload){
    pushPart(json_pack("{s:s,s:i,s:{s:s,s:s,s:o}}","kind","event","sequence",seq,
        "event","threadId",thread,"type",type,"payload",payload));
}
static void pushDelta(int seq,bool mirror,const char *target,const char *id,int offset,const char *chunk,bool done){
    json_t *d=json_pack("{s:s,s:i,s:s,s:s,s:i,s:s}","kind","text-delta","sequence",seq,
        "target",target,"id",id,"offset",offset,"chunk",chunk);
    if(mirror)putString(d,"mirrorItemId","turn");
    if(done)json_object_set_new(d,"done",json_true());
    pushPart(d);
}

static void simReplyEvent(const char *id,const char *body,int index){
    if(!ws||!feed.haveSnapshot||strcmp(thread,id))return;
    if(!body){
        pushEvent((int)feed.sequence+1,"run.updated",json_pack("{s:s}","status","interrupted"));
        return;
    }
    char mid[32];snprintf(mid,sizeof mid,"reply-%d",index);
    pushEvent((int)feed.sequence+1,"message.updated",json_pack("{s:s,s:s,s:s}","id",mid,"role","user","text",body));
}
static void demoActivity(void){
    if(!ws||!feed.haveSnapshot)return;
    pushEvent((int)feed.sequence+1,"run.updated",json_pack("{s:s}","status","running"));
    pushEvent((int)feed.sequence+1,"turn-item.updated",json_pack("{s:s,s:s,s:s,s:s,s:s}",
        "id","demo-tool","type","command_execution","status","running",
        "input","pwsh -NoProfile -Command \"Get-Content src/sidebar.ts\"","output","Hidden output"));
    step(0);
}
static void pushSidebar(json_t *part){
    json_t *frame=json_pack("{s:s,s:s,s:[o]}","_tag","Chunk","requestId",sidebar.request,"values",part);
    assert(frame);receiveMessage(frame);json_decref(frame);
}
static int demoClock=-1;
static void demoInbox(bool animate){
    json_t *rows=json_array(),*raw;size_t i;
    EACH(sampleThreads,i,raw){
        json_t *t=json_copy(raw);
        putString(t,"id",str(t,"threadId"));
        char date[48];snprintf(date,sizeof date,"2026-09-10T09:%02d:00Z",59-(int)i%60);
        putString(t,"updatedAt",date);
        if(!animate){
            putString(t,"createdAt",date);
            if(!i)putString(t,"status","idle");
            if(i==3)json_object_set_new(t,"group",json_pack("{s:s,s:s}","id","ui","name","Mobile"));
        }
        if(IS(t,"settled"))putString(t,"settledOverride","settled");
        if(IS(t,"snoozed"))putString(t,"snoozedUntil","2037-01-01T00:00:00Z");
        json_array_append_new(rows,t);
    }
    json_t *v=json_pack("{s:O,s:o,s:i}","projects",sampleProjects,"threads",rows,"snapshotSequence",45);
    bool ok=mobileSnapshot(v);json_decref(v);
    if(!ok)return;
    sidebar.dirty=true;tick();demoClock=animate?0:-1;
}
static void demoSidebar(void){demoInbox(true);}
static void demoSidebarStep(void){
    if(!sidebar.synced||demoClock<0)return;
    int step=++demoClock;
    json_t *sample=simThread("t3");
    bool here=ws&&feed.haveSnapshot&&!strcmp(thread,"t3");
    static const char *const pieces[]={
        "Yes. ","Press A ","on the ","open thread ","to jump ","back to ","the latest ",
        "message. ","When you ","scroll up, ","new replies ","will wait ","for you ",
        "at the ","bottom. ","👍"
    };
    const int first=18,last=first+(int)(sizeof pieces/sizeof *pieces)-1;
    if(step==8||step==last){
        const char *status=step==8?"running":"completed";
        pushSidebar(json_pack("{s:s,s:I,s:s,s:s,s:{s:s,s:s}}",
            "kind","thread.patched","sequence",sidebar.sequence+1,"location","active",
            "threadId","t3","patch","status",status,"updatedAt","2026-09-10T10:00:00Z"));
        putString(sample,"status",status);
    }
    if(step==8){
        simAppend("t3","Can you add a shortcut for the latest message?");
        json_object_set_new(sample,"sampleTool",json_true());
        if(here)demoActivity();
    }else if(step>=first&&step<=last){
        if(step==first){
            json_object_del(sample,"sampleTool");
            if(here)pushEvent((int)feed.sequence+1,"turn-item.updated",json_pack("{s:s,s:s,s:s}",
                "id","demo-tool","type","command_execution","status","completed"));
        }
        const char *piece=pieces[step-first],*prior=str(sample,"sampleAnswer");
        int offset=(int)utf16Length(prior);
        char updated[512];snprintf(updated,sizeof updated,"%s%s",prior,piece);
        putString(sample,"sampleAnswer",updated);
        json_object_set_new(sample,"sampleWriting",json_boolean(step<last));
        if(here){
            if(!GET(messages,"pc-answer"))
                pushEvent((int)feed.sequence+1,"message.updated",json_pack("{s:s,s:s,s:s,s:b}",
                    "id","pc-answer","role","assistant","text",updated,"streaming",step<last));
            else pushDelta((int)feed.sequence+1,false,"message","pc-answer",offset,piece,step==last);
            if(step==last)pushEvent((int)feed.sequence+1,"run.updated",json_pack("{s:s}","status","completed"));
        }
    }
    if(step>=8)tick();
    if(step>=last+8)demoClock=-1;
}
static const char *const demoChunks[]={
    "You can ","switch ","between ","Projects ","and Threads ","with L ","and R. ",
    "Each tab ","keeps ","its own ","selection ","and scroll ","position.\n\n",
    "If you ","scroll up ","while ","I’m ","writing, ","your place ","stays ","put. ",
    "Press A ","on the ","open thread ","to jump ","back to ","the latest ","reply. ","👍"
};
static int demoPart,demoOffset;
static bool demoStreaming(void){
    return demoPart>=0&&demoPart<(int)(sizeof demoChunks/sizeof *demoChunks)&&ws&&feed.haveSnapshot&&
        GET(messages,"demo-answer")&&working(state);
}
static void demoStart(void){
    if(!ws||!feed.haveSnapshot)return;
    demoPart=demoOffset=0;
    int seq=(int)feed.sequence;
    pushEvent(++seq,"run.updated",json_pack("{s:s}","status","running"));
    pushEvent(++seq,"message.updated",json_pack("{s:s,s:s,s:s}",
        "id","demo-user","role","user","text","What happens if I scroll up during a reply?"));
    pushEvent(++seq,"message.updated",json_pack("{s:s,s:s,s:s,s:b}",
        "id","demo-answer","role","assistant","text","Here’s how it works. ","streaming",1));
    pushEvent(++seq,"turn-item.updated",json_pack("{s:s,s:s,s:s,s:s,s:b}",
        "id","turn","type","assistant_message","messageId","demo-answer","text","Here’s how it works. ","streaming",1));
    demoOffset=(int)utf16Length(str(GET(messages,"demo-answer"),"text"));
    step(0);
}
static void demoAdvance(void){
    if(!demoStreaming())return;
    const char *chunk=demoChunks[demoPart++];
    bool done=!demoStreaming();
    pushDelta((int)feed.sequence+1,true,"message","demo-answer",demoOffset,chunk,done);
    demoOffset+=(int)utf16Length(chunk);
    if(done)pushEvent((int)feed.sequence+1,"run.updated",json_pack("{s:s}","status","completed"));
    step(0);
}
static void demoRich(void){
    if(!ws||!feed.haveSnapshot)return;
    int seq=(int)feed.sequence;
    pushEvent(++seq,"turn-item.updated",json_pack("{s:s,s:s,s:s,s:{s:{s:s,s:s,s:s,s:s}}}",
        "type","dynamic_tool_call","id","atlas-app","toolName","atlas.overview","output","t3McpApp",
        "server","atlas","tool","overview","resourceUri","ui://atlas/report","attachmentId","report.html"));
    pushEvent(++seq,"message.updated",json_pack("{s:s,s:s,s:s,s:[{s:s,s:s,s:s,s:s,s:i},{s:s,s:s,s:s,s:s,s:i}]}",
        "id","demo-markdown","role","assistant","text",
        "## Trail notes\nThe **ridge route** is ready. Open [the map](https://example.invalid/map) or check the files below.\n\n"
        "- [x] Cache the terrain tiles\n- [x] Verify \x60offline\x60 mode\n- [ ] Walk the route at sunset",
        "attachments","type","image","name","ridge.png","id","ridge.png","mimeType","image/png","sizeBytes",21700,
        "type","file","name","notes.md","id","notes.md","mimeType","text/markdown","sizeBytes",60));
    now+=900;tick();
}
