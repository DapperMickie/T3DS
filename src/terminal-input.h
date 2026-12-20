/* The live keyboard is an explicit mode. Its queue belongs to the current
   subscription, disappears on reconnect, and is never retried after failure. */
static bool termPage(void){return onPage()&&currentPage()->kind==REMOTE_TERM&&term.screen;}
static bool termCanWrite(void){
    if(!termPage()||!term.keyboard||!*terminalSubscription)return false;
    Page *p=currentPage();json_t *v=GET(p->data,"snapshot");
    return !strcmp(str(v,"status"),"running")&&!strcmp(machineThread(),str(v,"threadId"))&&
        !strcmp(str(v,"terminalId"),str(p->args,"terminalId"));
}
static bool termService(void){
    if(!term.keyboard||waiting())return false;
    if(!termCanWrite()){termEndInput();return true;}
    if(!term.queued&&!term.nreply)return false;
    json_t *v=GET(currentPage()->data,"snapshot");
    bool reply=term.nreply>0;
    json_t *data=reply?json_stringn(term.reply,term.nreply):json_stringn(term.queue,term.queued);
    if(!data){termEndInput();COPY(status,"Input could not be encoded");return true;}
    json_t *q=json_pack("{s:s,s:s,s:o}","threadId",str(v,"threadId"),"terminalId",str(v,"terminalId"),"data",data);
    if(IS(v,"supportsConditionalWrites")&&NUM(v,"pid")>0)putInt(q,"expectedPid",NUM(v,"pid"));
    if(reply){putFlag(q,"reply",true);term.nreply=0;}
    else{memset(term.queue,0,sizeof term.queue);term.queued=0;}
    request("terminal.write",q,true);return true;
}
static void termKey(int key,int cp,const char *paste){
    if(!termCanWrite())return;
    term.n=0;term.overflow=false;term.encoding=true;
    if(paste){
        vterm_keyboard_start_paste(term.vt);
        termOutput(paste,strlen(paste),NULL);
        vterm_keyboard_end_paste(term.vt);
    }else if(key)vterm_keyboard_key(term.vt,key,term.mods);
    else vterm_keyboard_unichar(term.vt,cp,term.mods);
    term.encoding=false;term.mods=0;
    if(term.overflow||!term.n||term.n>sizeof term.queue-term.queued)COPY(status,"Input buffer full. Wait for the server");
    else{
        memcpy(term.queue+term.queued,term.keys,term.n);term.queued+=term.n;
        termLive();termService();
    }
    memset(term.keys,0,sizeof term.keys);
}
static const char termBase[]="1234567890qwertyuiopasdfghjkl;zxcvbnm,./";
static const char termShift[]="!@#$%^&*()QWERTYUIOPASDFGHJKL:ZXCVBNM<>?";
static const char termSymbols[]="-_=+[]{}\\|'\"\x60~:;<>@#";
static const char *termSpecial[]={"Ins","Del","Top","End","PgUp","PgDn","←","↓","↑","→"};
static const int termSpecialKeys[]={VTERM_KEY_INS,VTERM_KEY_DEL,VTERM_KEY_HOME,VTERM_KEY_END,VTERM_KEY_PAGEUP,
    VTERM_KEY_PAGEDOWN,VTERM_KEY_LEFT,VTERM_KEY_DOWN,VTERM_KEY_UP,VTERM_KEY_RIGHT};
static int termHit(int x,int y){
    if(x<0||x>=320||y<0||y>=240)return -1;
    if(y<34)return 50+x/80;
    if(y<162)return (y-34)/32*10+x/32;
    if(y<200)return 40+x/64;
    return 45+x/64;
}
static void termActivate(int id){
    if(id==50){termEndInput();status[0]=0;renderPage();return;}
    if(id==51){
        if(keyboardButton("Insert text without Enter","","Paste"))termKey(0,0,entry);
        memset(entry,0,sizeof entry);return;
    }
    if(id==52){term.fn=!term.fn;return;}
    if(id==53){term.zoom=!term.zoom;termLive();return;}
    if(id<0||id>=50)return;
    if(id<40){
        if(!term.fn)termKey(0,(term.mods&VTERM_MOD_SHIFT?termShift:termBase)[id],NULL);
        else if(id<10)termKey(VTERM_KEY_FUNCTION(id+1),0,NULL);
        else if(id<20)termKey(termSpecialKeys[id-10],0,NULL);
        else termKey(0,termSymbols[id-20],NULL);
    }else if(id==40)term.mods^=VTERM_MOD_CTRL;
    else if(id==41)term.mods^=VTERM_MOD_ALT;
    else if(id==42)term.mods^=VTERM_MOD_SHIFT;
    else if(id==43)termKey(VTERM_KEY_TAB,0,NULL);
    else if(id==44)termKey(VTERM_KEY_BACKSPACE,0,NULL);
    else if(id==45)termKey(VTERM_KEY_ESCAPE,0,NULL);
    else if(id==46||id==47)termKey(VTERM_KEY_FUNCTION(id-35),0,NULL);
    else if(id==48)termKey(0,' ',NULL);
    else termKey(VTERM_KEY_ENTER,0,NULL);
}
static bool termMove(u32 k){
    if(k&(KEY_CPAD_UP|KEY_CSTICK_UP))termPan(0,-1);
    else if(k&(KEY_CPAD_DOWN|KEY_CSTICK_DOWN))termPan(0,1);
    else if(k&KEY_CPAD_LEFT)termPan(-4,0);
    else if(k&KEY_CPAD_RIGHT)termPan(4,0);
    else if(k&KEY_ZL)termPan(0,1-termHeight());
    else if(k&KEY_ZR)termPan(0,termHeight()-1);
    else return false;
    return true;
}
static bool termInput(u32 k){
    if(k&KEY_B){termActivate(50);return true;}
    if(k&KEY_TOUCH){
        touchPosition t;hidTouchRead(&t);
        term.hot=termHit(t.px,t.py);term.touch=true;return true;
    }
    if(term.touch){
        if(hidKeysHeld()&KEY_TOUCH){
            touchPosition t;hidTouchRead(&t);
            int hot=termHit(t.px,t.py);
            if(hot==term.hot)return false;
            term.hot=hot;return true;
        }
        term.touch=false;termActivate(term.hot);return true;
    }
    if(termMove(k))return true;
    if(k&KEY_A)termActivate(49);
    else if(k&KEY_X)termActivate(51);
    else if(k&KEY_Y)termActivate(52);
    else if(k&KEY_SELECT)termActivate(53);
    else if(k&KEY_L)termActivate(45);
    else if(k&KEY_R)termActivate(43);
    else if(k&KEY_DUP)termKey(VTERM_KEY_UP,0,NULL);
    else if(k&KEY_DDOWN)termKey(VTERM_KEY_DOWN,0,NULL);
    else if(k&KEY_DLEFT)termKey(VTERM_KEY_LEFT,0,NULL);
    else if(k&KEY_DRIGHT)termKey(VTERM_KEY_RIGHT,0,NULL);
    else return false;
    return true;
}
