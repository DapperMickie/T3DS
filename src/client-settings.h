/* Client settings are local to the console. Host settings use their own
   pages and explicit write confirmations. */
enum { CS_THEME=1400, CS_PREDICT, CS_LINES, CS_REVIEW, CS_DELIVERY, CS_SPEECH, CS_INBOX,
       CS_TOGGLE, CS_CLEAR, CS_NOTICE, CS_ALL, CS_TEST, CS_DATASHEET, CS_CLEAR_LOCAL,
       CS_CONFIRM_CLEAR, CS_BACK, CS_ABOUT };
static bool clientSettings(int kind){return kind>=PREF_DEVICE&&kind<=PREF_STORAGE;}
static const char *onOff(bool yes){return yes?"On":"Off";}
static void settingsOpen(int id){
    if(id==HOST_MENU)fetchPage(PREF_ACCOUNT,"/api/auth/session",json_object());
    else showPage(id==ALERT_MENU?PREF_NOTICES:PREF_DEVICE,NULL);
}
static void clientRows(Page *p){
    if(p->kind==PREF_DEVICE){
        rowName(p,"Display & input","");
        option(CS_THEME,0,"Theme",skins[prefs.theme],NULL);
        option(CS_REVIEW,0,"Review quick messages",onOff(prefs.review),NULL);
        option(CS_DELIVERY,0,"Follow-up",deliveryLabel[prefs.delivery],NULL);
        option(CS_LINES,0,"Multiline typing",onOff(prefs.multiline),NULL);
        option(CS_PREDICT,0,"Keyboard predictions",onOff(prefs.predictive),NULL);
        action(CS_SPEECH,"Read-aloud voice & speed");
        action(CS_DATASHEET,"Local data");action(CS_ABOUT,"About & controls");
    }else if(p->kind==PREF_NOTICES){
        rowName(p,"Notifications","");
        char n[32];snprintf(n,sizeof n,"%d unread",activityUnread());
        option(CS_INBOX,0,"Activity",n,NULL);
        option(CS_TOGGLE,SETTING_ALERTS,"Receive updates",onOff(prefs.alerts&SETTING_ALERTS),NULL);
        if(prefs.alerts&SETTING_ALERTS){
            const int flags[]={SETTING_ACTION,SETTING_FINISHED,SETTING_GUEST,SETTING_TOAST,SETTING_HOME};
            const char *names[]={"Needs input or failed","Run finished","Guest messages","In-app banners","HOME Menu alerts"};
            for(int i=0;i<5;i++)option(CS_TOGGLE,flags[i],names[i],onOff(prefs.alerts&flags[i]),NULL);
            if(prefs.alerts&SETTING_HOME)action(CS_TEST,"Send a test notification");
        }
    }else if(p->kind==PREF_FEED){
        rowName(p,"Activity",activityUnread()?"Read all":"");
        for(int i=0;i<alerts.n;i++){
            ClientAlert *a=&alerts.list[i];char when[36];time_t tm=stamp(a->when);
            if(tm)dateLabel(when,sizeof when,tm,"%b %d   %H:%M");else COPY(when,"Now");
            option(CS_NOTICE,a->serial,a->title,a->unread?"New":when,alertHead[a->type]);
        }
        if(alerts.n)action(CS_CLEAR,"Clear activity");
        else action(CS_BACK,"No updates yet");
    }else{
        rowName(p,"Local data","");
        action(CS_BACK,p->mode?"Keep local data":"Back");
        if(p->mode)action(CS_CONFIRM_CLEAR,"Discard drafts and activity");
        else action(CS_CLEAR_LOCAL,"Clear drafts and activity…");
    }
}
static void clientText(Page *p){
    Option *o=selectedOption();if(!o)return;
    const char *description="";
    if(p->kind==PREF_STORAGE){
        countPair("Unsent drafts",(int)json_array_size(drafts));countPair("Activity",alerts.n);
        gap();note("These are held in memory. Clearing them also removes any unsent camera photos.",PLAIN);
        gap();note("Settings, paired hosts, SD files and conversations on your computer are kept.",FADED);return;
    }
    if(o->code==CS_NOTICE){
        ClientAlert *a=findAlert(o->arg);if(!a)return;
        note(alertHead[a->type],a->type==ALERT_FAILED?REMOVED:EMPHASIS);note(a->title,PLAIN);
        pair("Project",projectName(str(GET(mobileById,a->id),"projectId")));
        pair("When",a->when);gap();note("A opens the thread. Y checks this list.",FADED);return;
    }
    note(o->label,EMPHASIS);if(*o->value)note(o->value,PLAIN);gap();
    switch(o->code){
    case CS_THEME:description="Choose a color palette with Left and Right. Both screens change immediately.";break;
    case CS_REVIEW:description="Open the full draft before sending a quick reply, a voice message or the first message of a new thread.";break;
    case CS_DELIVERY:description="Queue waits for the current run. Auto follows the host. Steer and Restart always open a draft for review.";break;
    case CS_LINES:description="Allow line breaks on the console keyboard when writing messages.";break;
    case CS_PREDICT:description="Use system keyboard suggestions in messages. Applies to supported console languages.";break;
    case CS_SPEECH:description="Choose the host voice, language and playback speed for Read aloud.";break;
    case CS_DATASHEET:description="Review the drafts and notifications held on this console.";break;
    case CS_ABOUT:description="T3DS 0.6.1 runs on your 3DS. Your work runs on the selected T3 Code host.";break;
    case CS_CLEAR:description="Remove this list from memory. It won't affect the threads.";break;
    default:description="The selected host sends updates while T3DS is connected. Activity includes recent changes since your last visit.";break;
    }
    if(o->code==CS_TEST||o->arg==SETTING_HOME){
        description="Send generic alerts to the console's Notifications applet while T3DS is running. Titles, prompts and host names stay private.";
        if(alerts.homeFailed)note("HOME notifications unavailable. Activity still works.",REMOVED);
#ifdef T3DS_SIM
        note("The demo simulates HOME alerts.",FADED);
#endif
    }
    note(description,PLAIN);
    if(p->kind==PREF_NOTICES){gap();note("Open T3DS to catch up after sleep or closing the app.",FADED);}
}
static void openAlert(ClientAlert *a){
    if(!a)return;
    json_t *row=GET(mobileById,a->id);
    if(!json_is_object(row)){strcpy(status,"Thread unavailable. Refresh the sidebar");return;}
    Inbox target={0};readThread(&target.th,row);target.group=NUM(row,"group");COPY(target.pid,str(row,"projectId"));
    a->unread=false;alerts.popup=0;
    leaveOverlay();chooseTab(STATUS_TAB);
    folded[target.group]=false;liveInbox(target.th.id);build();
    for(int i=0;i<total;i++)if(!strcmp(target.th.id,inbox[i].th.id)){selectRow(R_INBOX,0,i);break;}
    openInbox(&target);
}
static void clientPick(Page *p,int code,int arg,int delta){
    int step=delta<0?-1:1;
    switch(code){
    case CS_THEME:prefs.theme=(prefs.theme+4+step)%4;break;
    case CS_LINES:prefs.multiline=!prefs.multiline;break;
    case CS_PREDICT:prefs.predictive=!prefs.predictive;break;
    case CS_REVIEW:prefs.review=!prefs.review;break;
    case CS_DELIVERY:prefs.delivery=(prefs.delivery+4+step)%4;break;
    case CS_SPEECH:showPage(READ_OPTIONS,NULL);return;
    case CS_INBOX:showPage(PREF_FEED,NULL);return;
    case CS_NOTICE:openAlert(findAlert(arg));return;
    case CS_CLEAR:activityReset();sel=0;return;
    case CS_BACK:previousPage();return;
    case CS_DATASHEET:showPage(PREF_STORAGE,NULL);return;
    case CS_CLEAR_LOCAL:p->mode=1;sel=0;return;
    case CS_CONFIRM_CLEAR:
        json_decref(drafts);drafts=NULL;activityReset();p->mode=sel=0;
        strcpy(status,"Local drafts and activity cleared");return;
    case CS_ABOUT:showPage(RESULT,json_pack("{s:s,s:s}","title","About T3DS","body",
        "T3DS 0.6.1   •   Nintendo 3DS\n\nL / R   Switch tabs\nRight   Open thread actions\nCircle Pad   Scroll the conversation\nZL   Search   •   ZR   Dictate\nY   Refresh   •   SELECT   Settings\nSTART   Close T3DS\n\nYour work runs on the chosen host."));return;
    case CS_TEST:
        alerts.homeFailed=!homePost("T3DS can send alerts while connected to a host.");
        COPY(status,alerts.homeFailed?"HOME alerts unavailable":"Test notification sent");return;
    case -1:
        if(p->kind==PREF_FEED)for(int i=0;i<alerts.n;i++)alerts.list[i].unread=false;
        return;
    case CS_TOGGLE:
        prefs.alerts^=arg;
        if(arg==SETTING_ALERTS||arg==SETTING_HOME){alerts.waiting=0;alerts.homeFailed=false;}
        if(arg==SETTING_ALERTS||arg==SETTING_TOAST)alerts.popup=0;
        break;
    default:return;
    }
    savePreferences();
}
