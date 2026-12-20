/* Touch commits on release. Movement cancels a tap even if the drag
   started on a plus sign, a tab, or the stop button. */
static int touchX0,touchY0,listY0;
static bool touching,dragging,scrubbing;
static void recordVoice(void){
    bool resume=ws!=NULL;
    if(resume)disconnectLive();
    status[0]=0;
    if(dictate())sendDraft(transcript);
    if(resume&&!ws){
        char saved[sizeof status];memcpy(saved,status,sizeof saved);
        latest();if(*saved)memcpy(status,saved,sizeof status);
    }
}
static void toggleSettings(void){
    if(!count){showEnvironments();return;}
    if(view==OVERLAY){
        bool settings=!onPage()&&panel!=FIND;
        leaveOverlay();
        if(settings)return;
    }
    enterOverlay();
}
static void tap(int x,int y){
    if(saving())return;
    status[0]=0;
    if(y<40){
        if(x>=286)refresh();
        else if(x>=tabX[TAB_COUNT])toggleSettings();
        else for(int i=0;i<TAB_COUNT;i++)if(x<tabX[i+1]){chooseTab(i);break;}
        return;
    }
    if(view==OVERLAY&&y<LIST_TOP){
        if(onPage()&&x>=205&&currentPage()->shortcut[0])pageShortcut();
        else if(panel==FIND&&x>=222)findThreads(true);
        else if(panel==MACHINES&&x>=216)addEnvironment();
        else if(panel!=HOME&&detail&&x>232)toolAction(toolSel);
        else back();
        return;
    }
    if(trackerOpen()&&y<LIST_TOP){trackerShortcut(x<62?KEY_DLEFT:x<120?KEY_DRIGHT:x<197?KEY_X:x<275?KEY_ZL:KEY_ZR);return;}
    if(usageOpen()){
        if(y<82){pickMetric(x<110?COST:x<210?TOKENS:LIMITS);return;}
        if(metric!=LIMITS&&y<120){pickRange(x<84?0:x<160?1:x<236?2:3);return;}
        if(bar>=0){
            if(y>=208)bar=-1;
            else inspectBar(bar+(x<160?-1:1));
            return;
        }
    }
    if(y<LIST_TOP)return;
    if(y<listBottom()){
        int i=rowAt(y);
        if(i<0)return;
        if(rowv[i].kind==R_HOST&&x>=255){sel=i;manageEnvironment(rowv[i].t);}
        else if(rowv[i].kind==R_PROJECT&&x>=247&&x<284){sel=i;newThread(rowv[i].p);}
        else if((rowv[i].kind==R_THREAD||rowv[i].kind==R_INBOX)&&x>=278){sel=i;contextMenu();}
        else if(rowv[i].kind==R_PROJECT&&x>=208&&x<247){sel=i;contextMenu();}
        else activateRow(i);
        return;
    }
    if(usageOpen()){
        if(x<112)compose();
        else if(x<222)activateRow(sel);
        else back();
    }else if(trackerOpen()){
        if(x<107)activateRow(sel);else if(x<216)compose();else back();
    }else if(view==OVERLAY){
        if(x<150)activateRow(sel);else back();
    }else if(view==CHAT){
        if(working(state)&&x<48)stopRun();
        else if(x>=249)recordVoice();
        else if(x>=206&&pendingCount()){
            json_t *a=json_pack("{s:s,s:s}","threadId",thread,"title",title);
            threadPageOpen(APPROVALS,a);json_decref(a);
        }else if(x>=206)replyOptions();
        else if(x>=165&&chat.first<lastLine(&chat))jumpToLatest();
        else compose();
    }else{
        if(x<102)activateRow(sel);else if(x<206)compose();else contextMenu();
    }
}
static void moveFocus(int delta){
    if(!nrows)return;
    focusVisible=true;
    int i=sel+delta;
    int pos=rowTop(sel)-listY;
    if(pos<0||pos+rowH(sel)>listBottom()-LIST_TOP){
        /* Resume at a visible row after a stylus fling. */
        i=rowAt(delta>0?LIST_TOP+1:listBottom()-1);
        if(i<0)i=delta>0?0:nrows-1;
        if(delta>0&&rowTop(i)<listY)i++;
        if(delta<0&&rowTop(i)+rowH(i)-listY>listBottom()-LIST_TOP)i--;
    }
    if(i<0)i=0;
    if(i>=nrows)i=nrows-1;
    if(usageOpen())pickFilter(i);
    else{
        if(view==OVERLAY&&detail&&i!=sel)detail=false;
        if(onPage()&&i!=sel)currentPage()->scroll=0;
        sel=i;ensureVisible();
        if(onPage())pageText();
    }
}
static bool input(u32 k){
    if(cameraMode){touching=false;pressRow=-1;return viewfinderInput(k);}
    if(termPage()){
        if(term.keyboard){touching=false;pressRow=-1;return termInput(k);}
        if(termMove(k))return true;
    }
    if(preview.active&&preview.device&&preview.interactive){touching=false;pressRow=-1;return deviceInput(k);}
    if(preview.active&&!preview.device){
        touching=false;pressRow=-1;
        return browserInput(k);
    }
    bool redraw=false;
    if(stopArmed&&osGetTime()>stopArmed){stopArmed=0;redraw=true;}
    if(k&KEY_TOUCH){
        touchPosition t;hidTouchRead(&t);
        touchX0=t.px;touchY0=t.py;listY0=listY;touching=true;dragging=focusVisible=false;
        scrubbing=usageOpen()&&bar>=0&&t.py>=124&&t.py<186;
        if(scrubbing)inspectBar(((int)t.px-14)*usage.n/292);
        pressRow=!scrubbing&&touchY0>=LIST_TOP&&touchY0<listBottom()?rowAt(touchY0):-1;
        return true;
    }
    if(touching){
        if(hidKeysHeld()&KEY_TOUCH){
            touchPosition t;hidTouchRead(&t);
            if(scrubbing){inspectBar(((int)t.px-14)*usage.n/292);return true;}
            if(!dragging&&(abs(t.py-touchY0)>6||abs(t.px-touchX0)>8)){dragging=true;pressRow=-1;}
            if(!dragging||touchY0<LIST_TOP||touchY0>=listBottom())return redraw;
            int before=listY;
            listY=listY0-(t.py-touchY0);clampList();
            return redraw||listY!=before;
        }
        touching=false;pressRow=-1;
        if(!dragging&&!scrubbing)tap(touchX0,touchY0);
        return true;
    }
    if(!k||saving())return redraw;
    if(k&(KEY_A|KEY_X|KEY_SELECT|KEY_DLEFT|KEY_DRIGHT|KEY_DUP|KEY_DDOWN))status[0]=0;
    if((k&KEY_ZL)&&trackerOpen())trackerShortcut(KEY_ZL);
    else if((k&KEY_ZL)&&view!=OVERLAY&&!usageOpen())findThreads(true);
    else if((k&KEY_ZR)&&view==CHAT&&!usageOpen()&&!trackerOpen())recordVoice();
    else if(k&KEY_SELECT)toggleSettings();
    else if(k&KEY_B)back();
    else if(k&KEY_Y)refresh();
    else if(k&(KEY_L|KEY_R))chooseTab((tab+(k&KEY_L?TAB_COUNT-1:1))%TAB_COUNT);
    else if(k&KEY_X)compose();
    else if(onPage()&&(k&(KEY_CPAD_UP|KEY_CPAD_DOWN|KEY_CPAD_LEFT|KEY_CPAD_RIGHT|KEY_CSTICK_UP|KEY_CSTICK_DOWN|KEY_ZL|KEY_ZR))){
        int step=k&(KEY_CPAD_LEFT|KEY_ZL)?1-CHAT_VIS:k&(KEY_CPAD_RIGHT|KEY_ZR)?CHAT_VIS-1:
                 k&(KEY_CPAD_UP|KEY_CSTICK_UP)?-1:1;
        setFirst(&inspector,inspector.first+step);currentPage()->scroll=inspector.first;
    }else if(onPage()&&(k&(KEY_DLEFT|KEY_DRIGHT)))changeChoice(k&KEY_DLEFT?-1:1);
    else if(view==OVERLAY&&panel==HOME&&nrows&&rowv[sel].t>=START_TAB&&rowv[sel].t<=PROGRESS&&
            (k&(KEY_DLEFT|KEY_DRIGHT)))adjustPreference(rowv[sel].t,k&KEY_DLEFT?-1:1);
    else if(trackerOpen()&&(k&(KEY_DLEFT|KEY_DRIGHT|KEY_ZR)))trackerShortcut(k);
    else if(usageOpen()&&bar>=0){
        if(k&KEY_A)bar=-1;
        else if(k&(KEY_DLEFT|KEY_CPAD_LEFT|KEY_ZL))inspectBar(bar-1);
        else if(k&(KEY_DRIGHT|KEY_CPAD_RIGHT|KEY_ZR))inspectBar(bar+1);
        else if(k&(KEY_DUP|KEY_CPAD_UP))inspectBar(0);
        else if(k&(KEY_DDOWN|KEY_CPAD_DOWN))inspectBar(usage.n-1);
    }else if(k&KEY_A)activateRow(sel);
    else if(usageOpen()){
        if(k&(KEY_DLEFT|KEY_CPAD_LEFT))pickMetric((metric+2)%3);
        else if(k&(KEY_DRIGHT|KEY_CPAD_RIGHT))pickMetric((metric+1)%3);
        else if(k&(KEY_DUP|KEY_CPAD_UP|KEY_DDOWN|KEY_CPAD_DOWN))moveFocus(k&(KEY_DUP|KEY_CPAD_UP)?-1:1);
        else if(k&(KEY_ZL|KEY_ZR)){
            if(metric==LIMITS)moveFocus(k&KEY_ZL?-1:1);
            else pickRange((period+(k&KEY_ZL?3:1))%4);
        }
    }else if(k&(KEY_DUP|KEY_DDOWN))moveFocus(k&KEY_DUP?-1:1);
    else if(k&KEY_DLEFT){
        focusVisible=true;
        if(view==OVERLAY)back();else collapseOrParent();
    }else if(k&KEY_DRIGHT){
        focusVisible=true;
        if(!nrows&&view!=OVERLAY)contextMenu();
        else if(nrows){
            Row r=rowv[sel];
            if(r.kind==R_HOST)manageEnvironment(r.t);
            else if(r.kind==R_THREAD||r.kind==R_INBOX||r.kind==R_PROJECT)contextMenu();
            else if(r.kind==R_GROUP&&!folded[r.t])moveFocus(1);
            else if(r.kind!=R_TOOL||!detail)activateRow(sel);
        }
    }else if(k&(KEY_CPAD_UP|KEY_CPAD_DOWN|KEY_CSTICK_UP|KEY_CSTICK_DOWN|
                 KEY_CPAD_LEFT|KEY_CPAD_RIGHT|KEY_ZL|KEY_ZR)){
        int page=CHAT_VIS-2;
        int delta=k&(KEY_CPAD_LEFT|KEY_ZL)?-page:k&(KEY_CPAD_RIGHT|KEY_ZR)?page:
                  k&(KEY_CPAD_UP|KEY_CSTICK_UP)?-1:1;
        Log *log=detail?&inspector:&chat;
        if(detail||(view==CHAT&&!trackerOpen())){
            if(!detail&&!log->first&&delta<0&&json_is_string(historyCursor))threadHistory();
            else{
                setFirst(log,log->first+delta);
                if(log==&chat&&chat.first==lastLine(&chat))feed.unread=false;
            }
        }
        else moveFocus(delta);
    }
    return true;
}
/* Draw a loading state before a request and continue handling input while
   waiting for replies. An outstanding request never changes the active tab. */
static bool update(void){
    bool previewDirty=previewTick();
    bool redraw=pumpLive();
    if(usageOpen()||trackerOpen()||view==OVERLAY)redraw=false; /* live chat is off-screen */
    if(serviceRemote()||previewDirty)redraw=true;
    if(termService())redraw=true;
    if(activityTick())redraw=true;
    if(tickAsset()||tickThumbnail())redraw=true;
    if(speechTick()){
        if(onPage()&&reading(currentPage()->kind))renderPage();
        redraw=true;
    }
    if(serviceSidebar(touching||(hidKeysHeld()&KEY_TOUCH)))redraw=true;
    static bool stale;
    if(stale!=sidebarStale()){
        stale=sidebarStale();
        if(tab<=STATUS_TAB&&view!=OVERLAY)redraw=true;
    }
    if(terminalChanged){
        terminalChanged=false;
        if(onPage()&&currentPage()->kind==REMOTE_TERM){
            if(inspector.first==lastLine(&inspector))currentPage()->scroll=4096;
            renderPage();redraw=true;
        }
    }
    if(serviceUsage()){
        if(usageOpen()){build();ensureVisible();redraw=true;}
    }
    static u64 nextClock;
    if(usageOpen()&&metric==LIMITS&&osGetTime()>=nextClock){
        nextClock=osGetTime()+30000;redraw=true;
    }
    return redraw;
}
