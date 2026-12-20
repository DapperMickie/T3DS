/* The metadata subscription is environment-wide. Only expose sessions belonging
   to the thread that opened the sheet. Keep UI context out of wire payloads. */
enum { M_REFRESH=700,M_NEW,M_SESSION,M_WRITE,M_BREAK,M_CLOSE,M_DEVICE,M_SCAN,
       M_CONNECT,M_DISCONNECT,M_TAB,M_URL,M_RELOAD,M_TAB_CLOSE,M_VIEW,M_EXIT,M_CONTROL,M_COPY,M_ROTATE,M_OPEN_LINK,M_THEME,M_SHAKE,M_KEYS,M_FIT,M_ZOOM,M_FOLLOW,M_CLEAR };
static bool browserURL(const char *url){
    size_t n=!strncasecmp(url,"https://",8)?8:!strncasecmp(url,"http://",7)?7:0;
    if(!n||!url[n]||strpbrk(url," \r\n\t")||strlen(url)>2048)return false;
    size_t end=strcspn(url+n,"/?#");
    return end&&!memchr(url+n,'@',end);
}
static void openBrowserURL(const char *id,const char *url){
    if(!browserURL(url)){strcpy(status,"Enter an HTTP or HTTPS address");return;}
    json_t *q=json_pack("{s:s,s:s,s:s,s:o,s:b}","threadId",id,"url",url,"runtime","server",
                        "viewport",browserSize(400,240),"reveal",0);
    confirmWrite("preview.open",q,"Open on 3DS",id,url,false);
}
static const char *machineThread(void){
    Page *c=parentKind(CONTEXT);
    if(parentKind(READER))return str(parentKind(READER)->args,"threadId");
    return c?str(c->args,"threadId"):"";
}
static void machinePageOpen(int kind,json_t *context){
    const char *id=str(context,"threadId");
    if(kind!=DEVICES&&!*id){strcpy(status,"Select a thread first");return;}
    if(kind==TERMINAL)fetchPage(kind,"subscribeTerminalMetadata",json_object());
    else if(kind==DEVICES)fetchPage(kind,"device.list",json_pack("{s:b}","inspectOnly",1));
    else if(kind==PREVIEWS)fetchPage(kind,"preview.list",json_pack("{s:s}","threadId",id));
}
static void machineObserve(const char *tid,const char *id){
    fetchPage(REMOTE_TERM,"terminal.observe",json_pack("{s:s,s:s,s:i}",
        "threadId",tid,"terminalId",id,"maxHistoryBytes",98304));
}
static void machinePageRows(Page *p){
    json_t *d=p->data,*v,*a=p->args;size_t i;
    const char *tid=machineThread();
    switch(p->kind){
    case TERMINAL:
        rowName(p,"Terminals","");
        if(*tid&&d)action(M_NEW,"Open new terminal");
        EACH(GET(d,"terminals"),i,v){
            if(strcmp(tid,str(v,"threadId"))||!*str(v,"terminalId"))continue;
            option(M_SESSION,i,*str(v,"label")?str(v,"label"):str(v,"terminalId"),
                   str(v,"status"),str(v,"cwd"));
        }
        break;
    case REMOTE_TERM:
        rowName(p,"Terminal output","");
        v=GET(d,"snapshot");
        if(!strcmp(str(v,"status"),"running")&&!strcmp(str(v,"threadId"),tid)
           &&!strcmp(str(v,"terminalId"),str(a,"terminalId"))){
            if(term.screen&&*terminalSubscription)
                option(M_KEYS,0,"Live keyboard","", "Keys go straight to this shell");
            action(M_WRITE,"Send command");action(M_BREAK,"Send Ctrl+C");
            if(term.screen&&*terminalSubscription){
                option(M_FIT,0,"Resize shared PTY",term.zoom?"50 x 16":"80 x 24","Affects all connected clients");
                action(M_CLEAR,"Clear terminal");
            }
            action(M_CLOSE,"Close terminal");
        }
        if(term.screen){
            option(M_ZOOM,0,"Text size",term.zoom?"Large":"Compact","Circle Pad pans the screen");
            action(M_FOLLOW,"Follow cursor");
        }
        break;
    case DEVICES:
        rowName(p,"Emulator previews","");
        EACH(GET(d,"sessions"),i,v)if(!strcmp(tid,str(v,"threadId"))&&*str(v,"deviceId"))
            option(M_DISCONNECT,i,"Disconnect session",str(v,"platform"),str(v,"deviceId"));
        EACH(GET(d,"devices"),i,v)if(*str(v,"id")&&*str(v,"hostId"))
            option(M_DEVICE,i,str(v,"name"),IS(v,"booted")?"Running":"Stopped",str(v,"hostId"));
        if(d)action(M_SCAN,"Discover devices");
        break;
    case REMOTE_DEVICE:
        rowName(p,IS(a,"physical")?"Device":!strcmp(str(a,"platform"),"ios")?"iOS simulator":"Android emulator","");
        if(IS(a,"booted")){action(M_VIEW,"Watch preview");action(M_CONTROL,"Control on 3DS");}
        if(*tid)action(M_CONNECT,IS(a,"booted")?"Connect to thread":"Boot and connect");
        if(IS(a,"booted")){action(M_OPEN_LINK,"Open URL on device");action(M_ROTATE,"Rotate device");action(M_THEME,"Change appearance");action(M_SHAKE,"Shake device");}
        return;
    case PREVIEWS:
        rowName(p,"Browser previews","");
        if(d)action(M_URL,"Open URL on 3DS");
        EACH(GET(d,"sessions"),i,v){
            if(strcmp(tid,str(v,"threadId"))||!*str(v,"tabId"))continue;
            json_t *n=GET(v,"navStatus");
            const char *kind=!strcmp(str(v,"runtime"),"server")?"Live":"Desktop";
            option(M_TAB,i,*str(n,"title")?str(n,"title"):"New tab",kind,str(n,"url"));
        }
        break;
    case REMOTE_VIEW:
        rowName(p,*str(a,"tabId")?"Live preview":"Device screen","Retry");
        action(M_EXIT,"Return to details");
        action(M_REFRESH,"Reconnect");
        return;
    case REMOTE_BROWSER:
        rowName(p,"Browser tab","");
        if(!strcmp(str(a,"runtime"),"server")){
            action(M_VIEW,"Watch live preview");action(M_CONTROL,"Control on 3DS");
        }else if(browserURL(str(GET(a,"navStatus"),"url")))action(M_COPY,"Open a copy on 3DS");
        action(M_RELOAD,"Hard reload");action(M_TAB_CLOSE,"Close tab");return;
    }
    action(M_REFRESH,"Refresh");
}
/* Low-memory fallback. Suppress CSI, OSC and other terminal control strings. */
static void machineHistory(const char *s){
    size_t n=strlen(s);
    if(n>4096){s+=n-4096;while((*s&0xc0)==0x80)s++;}
    char *buf=malloc(4097);if(!buf)return;
    size_t used=0;
    while(*s){
        unsigned char c=*s++;
        if(c==27&&*s){
            char op=*s++;
            if(op=='['){
                while(*s){unsigned char b=*s++;if(b>=64&&b<=126)break;}
            }else if(strchr("]P^_X",op)){
                while(*s&&*s!=7&&!(s[0]==27&&s[1]=='\\'))s++;
                if(*s)s+=*s==7?1:2;
            }else if((op=='('||op==')')&&*s)s++;
        }else if(c=='\r'){if(*s!='\n')buf[used++]='\n';}
        else if(c=='\n'||c=='\t'||(c>=32&&c!=127))buf[used++]=c;
    }
    buf[used]=0;codeLines(buf,false);free(buf);
}
static void terminalEvent(json_t *event){
    Page *p=parentKind(REMOTE_TERM);if(!p)return;
    json_t *v=GET(foreground.done&&foreground.tag&&!strcmp(foreground.tag,"terminal.observe")?foreground.value:p->data,"snapshot");
    if(!v||strcmp(str(p->args,"threadId"),str(event,"threadId"))||
       strcmp(str(p->args,"terminalId"),str(event,"terminalId")))return;
    const char *type=str(event,"type");
    json_int_t seq=json_integer_value(GET(event,"sequence"));
    if(seq&&seq<=term.sequence&&!GET(event,"snapshot"))return;
    if(seq)term.sequence=seq;
    if(!strcmp(type,"output")){
        termWrite(str(event,"data"),json_string_length(GET(event,"data")));
        const char *s=str(v,"history"),*data=str(event,"data");
        size_t m=strlen(s),n=strlen(data);
        if(n>4096){data+=n-4096;n=4096;}
        if(m>4096-n){s+=m-(4096-n);m=4096-n;}
        char buf[4097];
        memcpy(buf,s,m);memcpy(buf+m,data,n);buf[m+n]=0;
        char *first=buf;while((*first&0xc0)==0x80)first++;
        putString(v,"history",first);
    }else if(!strcmp(type,"cleared")){
        putString(v,"history",str(event,"pendingControlSequence"));
        json_object_del(v,"historySequenceState");putInt(v,"sequence",seq);termBegin(v);
    }else if(!strcmp(type,"activity")){
        if(GET(event,"cols")&&GET(event,"rows")){
            putInt(v,"cols",NUM(event,"cols"));putInt(v,"rows",NUM(event,"rows"));
            termSize(NUM(event,"cols"),NUM(event,"rows"));
        }
        if(*str(event,"label"))putString(v,"label",str(event,"label"));
    }else if(!strcmp(type,"exited")||!strcmp(type,"closed")||!strcmp(type,"error")){
        termEndInput();putString(v,"status",type);
        if(GET(event,"exitCode"))json_object_set(v,"exitCode",GET(event,"exitCode"));
    }else if(GET(event,"snapshot")){
        json_t *next=GET(event,"snapshot");
        if(strcmp(str(next,"threadId"),str(p->args,"threadId"))||strcmp(str(next,"terminalId"),str(p->args,"terminalId")))return;
        json_object_clear(v);json_object_update(v,next);termBegin(v);
    }
    else return;
    terminalChanged=true;
}
static void machinePageText(Page *p){
    json_t *a=p->args,*d=p->data,*v;
    if(p->kind==REMOTE_TERM){
        v=GET(d,"snapshot");
        note(str(a,"terminalId"),EMPHASIS);pair("Status",str(v,"status"));pair("Path",str(v,"cwd"));
        if(json_is_integer(GET(v,"exitCode")))countPair("Exit",NUM(v,"exitCode"));
        note(*terminalSubscription?"Live output":"Y refreshes recent output",FADED);
        if(d&&!v)note("No terminal snapshot received",REMOVED);
        if(!term.screen)machineHistory(str(v,"history"));
        return;
    }
    if(p->kind==REMOTE_DEVICE){
        note(str(a,"name"),EMPHASIS);pair("Host",str(a,"hostId"));pair("Device",str(a,"id"));
        pair("Platform",str(a,"platform"));pair("Version",str(a,"version"));
        note(IS(a,"physical")?"Physical device":"Virtual device",FADED);
        gap();note("Watch only, or choose Control for taps, swipes and keyboard input. B exits.",PLAIN);
        if(!*machineThread())note("Select a thread to connect",FADED);
        return;
    }
    if(p->kind==REMOTE_BROWSER){
        v=GET(a,"navStatus");note(str(v,"title"),EMPHASIS);note(str(v,"url"),PLAIN);
        pair("Status",str(v,"_tag"));gap();
        if(!strcmp(str(a,"runtime"),"server")){
            note("Watch without taking control, or use the touchscreen to interact.",PLAIN);
            note("B leaves the viewer and keeps the tab open.",FADED);
        }else{
            note("This tab is on the desktop.",EMPHASIS);
            note("A copy opens the URL in the host's server browser. Sign-ins and unsaved input stay on the desktop.",PLAIN);
        }
        return;
    }
    Page *context=parentKind(CONTEXT);
    if(context)note(str(context->args,"title"),EMPHASIS);
    if(p->kind==DEVICES){
        pair("Host",str(d,"hostStatus"));
        if(d&&!json_array_size(GET(d,"devices")))note("No devices listed. Choose Discover devices to search the host.",PLAIN);
        if(sel>=0&&sel<optionCount){
            Option *selected=&options[sel];
            if(selected->code==M_DEVICE){
                v=json_array_get(GET(d,"devices"),selected->arg);
                gap();note(str(v,"name"),EMPHASIS);
                pair(!strcmp(str(v,"platform"),"ios")?"iOS":"Android",str(v,"version"));
                note(IS(v,"booted")?"Open to watch the screen or control it by touch.":"Open to boot and connect to this thread.",FADED);
                return;
            }
            if(selected->code==M_SCAN)note("Discovery can start host tools. You can review before continuing.",FADED);
        }
    }else if(d&&optionCount==2)note(p->kind==TERMINAL?"No terminals in this thread":"No tabs in this thread",FADED);
    if(p->kind==PREVIEWS&&d){
        gap();note("Live tabs run on your connected computer.",PLAIN);
        note("New tabs open at 400 x 240. Tap the lower screen to click and drag to scroll.",FADED);
    }
    if(sel>=0&&sel<optionCount){
        Option *o=&options[sel];gap();note(o->label,PLAIN);note(o->sub,FADED);
        if(o->code==M_SESSION)pair("Session",str(json_array_get(GET(d,"terminals"),o->arg),"terminalId"));
    }
}
static void machinePagePick(Page *p,int code,int arg,int delta){
    (void)delta;
    json_t *a=p->args,*d=p->data,*v,*q;
    const char *tid=machineThread();
    char target[768];
    switch(code){
    case M_CONTROL:case M_VIEW:{
        int before=depth;showPage(REMOTE_VIEW,json_incref(a));
        if(depth<=before)break;
        currentPage()->mode=code==M_CONTROL;
        /* The new page retains the same immutable session descriptor. */
    }
    /* fall through */
    case -1:
        if(*str(a,"tabId"))previewStart(tid,str(a,"tabId"),NULL,currentPage()->mode!=0);
        else previewStart(str(a,"hostId"),str(a,"id"),str(a,"platform"),currentPage()->mode!=0);
        break;
    case M_EXIT:previousPage();break;
    case M_REFRESH:reloadPage();break;
    case M_NEW:{
        Page *c=parentKind(CONTEXT);
        if(!c||!*tid)return;
        const char *cwd=str(c->args,"cwd");
        if(!keyboard("Shell working directory",cwd))return;
        char id[64];snprintf(id,sizeof id,"3ds-%llu",(unsigned long long)osGetTime());
        q=json_pack("{s:s,s:s,s:s,s:i,s:i}","threadId",tid,"terminalId",id,"cwd",entry,"cols",80,"rows",24);
        snprintf(target,sizeof target,"%s / %s",tid,id);
        confirmWrite("terminal.open",q,"Start shell",target,entry,false);break;
    }
    case M_SESSION:
        v=json_array_get(GET(d,"terminals"),arg);
        if(v)machineObserve(tid,str(v,"terminalId"));
        break;
    case M_KEYS:
        if(term.screen&&*terminalSubscription){term.keyboard=true;termLive();}
        break;
    case M_ZOOM:term.zoom=!term.zoom;termLive();renderPage();break;
    case M_FOLLOW:termLive();break;
    case M_FIT:case M_CLEAR:
        q=json_pack("{s:s,s:s}","threadId",tid,"terminalId",str(a,"terminalId"));
        if(code==M_FIT){
            putInt(q,"cols",termWidth());putInt(q,"rows",termHeight());
            confirmWrite("terminal.resize",q,"Resize shell",str(a,"terminalId"),
                         term.zoom?"Change the shared terminal to 50 x 16":"Change the shared terminal to 80 x 24",false);
        }else confirmWrite("terminal.clear",q,"Clear shell",str(a,"terminalId"),"Remove the shared scrollback.",false);
        break;
    case M_WRITE:case M_BREAK:case M_CLOSE:{
        const char *id=str(a,"terminalId");
        if(!*id||!*tid)return;
        snprintf(target,sizeof target,"%s / %s",tid,id);
        if(code==M_WRITE&&!keyboard("Command followed by Enter",""))return;
        q=json_pack("{s:s,s:s}","threadId",tid,"terminalId",id);
        if(code==M_CLOSE){
            confirmWrite("terminal.close",q,"Close terminal",target,"Stop this shell and its running process.",false);break;
        }
        char line[sizeof entry+1];
        if(code==M_WRITE)snprintf(line,sizeof line,"%s\r",entry);
        putString(q,"data",code==M_WRITE?line:"\003");
        v=GET(d,"snapshot");
        if(IS(v,"supportsConditionalWrites")&&NUM(v,"pid")>0)putInt(q,"expectedPid",NUM(v,"pid"));
        confirmWrite("terminal.write",q,code==M_WRITE?"Send command + Enter":"Send Ctrl+C",target,
                     code==M_WRITE?entry:"Interrupt the foreground process.",false);break;
    }
    case M_SCAN:
        confirmWrite("device.list",json_object(),"Discover devices","Configured device hosts",
                     "Start device services and install required tools if needed.",false);break;
    case M_DEVICE:case M_TAB:
        v=json_array_get(GET(d,code==M_DEVICE?"devices":"sessions"),arg);
        if(v)showPage(code==M_DEVICE?REMOTE_DEVICE:REMOTE_BROWSER,json_incref(v));
        break;
    case M_OPEN_LINK:case M_ROTATE:case M_THEME:case M_SHAKE:{
        const char *type=code==M_OPEN_LINK?"openUrl":code==M_ROTATE?"setOrientation":code==M_THEME?"setAppearance":"shake";
        const char *name=code==M_OPEN_LINK?"Open on device":code==M_ROTATE?"Rotate device":code==M_THEME?"Change appearance":"Shake device";
        const char *value="Send a shake gesture to this device.";
        if(code==M_OPEN_LINK){
            if(!keyboard("Address on device","https://"))return;
            if(!browserURL(entry)){strcpy(status,"Use an HTTP or HTTPS address");return;}value=entry;
        }else if(code==M_ROTATE)value=IS(pageState(p),"wide")?"portrait":"landscape_left";
        else if(code==M_THEME)value=IS(pageState(p),"dark")?"light":"dark";
        q=json_pack("{s:s,s:s,s:s}","hostId",str(a,"hostId"),"deviceId",str(a,"id"),"type",type);
        if(code!=M_SHAKE)putString(q,code==M_OPEN_LINK?"url":"value",value);
        confirmWrite("device.action",q,name,str(a,"name"),value,false);break;
    }
    case M_CONNECT:case M_DISCONNECT:{
        bool open=code==M_CONNECT;
        v=open?a:json_array_get(GET(d,"sessions"),arg);
        const char *id=str(v,open?"id":"deviceId"),*host=str(v,"hostId");
        if(!*tid||!*id||!*host)return;
        q=json_pack("{s:s,s:s,s:s}","threadId",tid,"hostId",host,"deviceId",id);
        if(open)putString(q,"platform",str(v,"platform"));
        snprintf(target,sizeof target,"%s / %s / %s",tid,host,id);
        confirmWrite(open?"device.open":"device.close",q,open?"Connect device":"Disconnect device",target,
                     open?"Boot if needed and connect to this thread. Host charges may apply.":"Leave the device running.",false);break;
    }
    case M_COPY:openBrowserURL(tid,str(GET(a,"navStatus"),"url"));break;
    case M_URL:
        if(!keyboard("HTTP or HTTPS URL","https://"))return;
        openBrowserURL(tid,entry);break;
    case M_RELOAD:case M_TAB_CLOSE:
        snprintf(target,sizeof target,"%s / %s",tid,str(a,"tabId"));
        q=json_pack("{s:s,s:s}","threadId",tid,"tabId",str(a,"tabId"));
        if(code==M_RELOAD)json_object_set_new(q,"hardReload",json_true());
        confirmWrite(code==M_RELOAD?"preview.adjust":"preview.close",q,
                     code==M_RELOAD?"Hard reload":"Close tab",target,str(GET(a,"navStatus"),"url"),false);break;
    }
}
static void machinePageSaved(const Remote *r){
    previousPage();
    Page *p=currentPage();if(!p)return;
    if(!strcmp(r->tag,"device.action")&&p->kind==REMOTE_DEVICE){
        if(!strcmp(str(r->args,"type"),"setOrientation"))putFlag(pageState(p),"wide",!strcmp(str(r->args,"value"),"landscape_left"));
        if(!strcmp(str(r->args,"type"),"setAppearance"))putFlag(pageState(p),"dark",!strcmp(str(r->args,"value"),"dark"));
        strcpy(status,"Sent to device");return;
    }
    if(!strcmp(r->tag,"terminal.open")){
        if(p->kind==TERMINAL&&json_is_object(r->value)&&*str(r->value,"terminalId"))
            json_array_append(GET(p->data,"terminals"),r->value);
        machineObserve(str(r->args,"threadId"),str(r->args,"terminalId"));return;
    }
    if(!strcmp(r->tag,"preview.open")){
        if(p->kind==REMOTE_BROWSER){previousPage();p=currentPage();}
        if(p&&p->kind==PREVIEWS&&!strcmp(str(r->value,"runtime"),"server")&&
           !strcmp(str(r->value,"threadId"),machineThread())&&*str(r->value,"tabId")){
            json_t *sessions=GET(p->data,"sessions");
            if(json_is_array(sessions))json_array_append(sessions,r->value);
            int before=depth;showPage(REMOTE_BROWSER,json_incref(r->value));
            if(depth>before)machinePagePick(currentPage(),M_CONTROL,0,0);
            return;
        }
    }
    if(p->kind==REMOTE_DEVICE||p->kind==REMOTE_BROWSER||!strcmp(r->tag,"terminal.close"))previousPage();
    reloadPage();
}
