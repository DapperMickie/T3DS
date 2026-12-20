/* Notifications come from the same authorized shell stream as the sidebar.
   The SD cursor is a timestamp per profile. No titles or message text are
   written to it or handed to the console's shared notification applet. */
enum { ALERT_ACTION, ALERT_FAILED, ALERT_DONE, ALERT_GUEST, ALERT_PLAN };
static const char *const alertHead[]={"Needs input","Run failed","Run finished","Guest message","Plan ready"};
typedef struct {
    char id[THREAD_CAP],title[128],when[40];
    int type,serial;bool unread;
} ClientAlert;
static struct {
    ClientAlert list[32];
    int n,nextId,waiting,lastType,popup,homeSent;
    bool dirty,homeFailed;
    u64 until,nextHome,saveAt;
} alerts;
static int activityUnread(void){
    int n=0;
    for(int i=0;i<alerts.n;i++)n+=alerts.list[i].unread;
    return n;
}
static void activityReset(void){memset(&alerts,0,sizeof alerts);}
static ClientAlert *findAlert(int id){
    for(int i=0;i<alerts.n;i++)if(alerts.list[i].serial==id)return &alerts.list[i];
    return NULL;
}
static bool homePost(const char *msg){
#ifdef __3DS__
    if(R_FAILED(newsInit()))return false;
    u16 title[32]={'T','3','D','S',0},message[156];
    size_t i=0;
    for(;i<155&&msg[i];i++)message[i]=(u8)msg[i];
    message[i]=0;
    Result r=NEWS_AddNotification(title,4,message,i,NULL,0,false);
    newsExit();return R_SUCCEEDED(r);
#else
    (void)msg;alerts.homeSent++;return true;
#endif
}
static const char *activityAt(json_t *t){
    const char *best=str(t,"updatedAt");
    const char *fields[]={"latestRunCompletedAt","requestAt","latestRunRequestedAt","createdAt"};
    for(int i=0;i<4;i++)if(strcmp(str(t,fields[i]),best)>0)best=str(t,fields[i]);
    return best;
}
static void activitySeen(const char *when){
    if(!*when||strlen(when)>=40||!stamp(when))return;
    if(!activityTimes)activityTimes=json_object();
    char key[48];activityKey(key);
    if(strcmp(when,str(activityTimes,key))<=0)return;
    if(json_object_size(activityTimes)>=24&&!GET(activityTimes,key)){
        void *first=json_object_iter(activityTimes);
        if(first)json_object_del(activityTimes,json_object_iter_key(first));
    }
    putString(activityTimes,key,when);
    if(!alerts.saveAt)alerts.saveAt=osGetTime()+60000;
}
static void activityAdd(json_t *t,int type,const char *when,bool catchup){
    if(!(prefs.alerts&SETTING_ALERTS)||IS(t,"snoozed"))return;
    int mask=type==ALERT_DONE?SETTING_FINISHED:type==ALERT_GUEST?SETTING_GUEST:SETTING_ACTION;
    if(!(prefs.alerts&mask))return;
    const char *id=str(t,"threadId");
    if(!*id||strlen(id)>=THREAD_CAP)return;
    for(int i=0;i<alerts.n;i++){
        ClientAlert *a=&alerts.list[i];
        if(!strcmp(a->id,id)&&a->type==type&&!strcmp(a->when,when))return;
    }
    if(alerts.n==32)alerts.n--;
    memmove(alerts.list+1,alerts.list,alerts.n*sizeof(ClientAlert));alerts.n++;
    ClientAlert *a=&alerts.list[0];memset(a,0,sizeof *a);
    COPY(a->id,id);COPY(a->title,orText(str(t,"title"),"Untitled thread"));COPY(a->when,when);
    a->type=type;a->serial=++alerts.nextId;
    bool here=view==CHAT&&!trackerOpen()&&!usageOpen()&&!strcmp(thread,id)&&chat.first==lastLine(&chat);
    a->unread=!here;alerts.dirty=true;
    if(catchup||here)return;
    if(prefs.alerts&SETTING_TOAST){alerts.until=osGetTime()+3900;alerts.popup=a->serial;}
    if(prefs.alerts&SETTING_HOME){
        if(!alerts.nextHome)alerts.nextHome=osGetTime()+1500;
        alerts.waiting++;alerts.lastType=type;
    }
}
static void activityChange(json_t *old,json_t *t){
    const char *when=activityAt(t);
    activitySeen(when);
    if(IS(t,"wantsInput")&&(!IS(old,"wantsInput")||strcmp(str(old,"requestAt"),str(t,"requestAt"))))
        activityAdd(t,ALERT_ACTION,orText(str(t,"requestAt"),when),false);
    else if(NUM(t,"pendingGuestMessageCount")>NUM(old,"pendingGuestMessageCount"))
        activityAdd(t,ALERT_GUEST,when,false);
    else if(IS(t,"hasActionableProposedPlan")&&!IS(old,"hasActionableProposedPlan"))
        activityAdd(t,ALERT_PLAN,when,false);
    else if(old&&!IS(t,"wantsInput")){
        const char *s=str(t,"status"),*prev=str(old,"status");
        bool ended=working(prev)||strcmp(str(t,"latestRunCompletedAt"),str(old,"latestRunCompletedAt"))>0;
        if(!strcmp(s,"failed")&&strcmp(s,prev))activityAdd(t,ALERT_FAILED,when,false);
        else if(ended&&(!strcmp(s,"completed")||!strcmp(s,"idle")))
            activityAdd(t,ALERT_DONE,orText(str(t,"latestRunCompletedAt"),when),false);
    }
}
static void activitySnapshot(json_t *rows){
    char key[48],since[40];activityKey(key);COPY(since,str(activityTimes,key));
    const char *latest=since;
    for(size_t n=json_array_size(rows);n>0;n--){
        json_t *t=json_array_get(rows,n-1);
        const char *at=activityAt(t),*end=str(t,"latestRunCompletedAt");
        if(strcmp(at,latest)>0)latest=at;
        if(!*since||strcmp(at,since)<=0)continue;
        if(IS(t,"wantsInput"))activityAdd(t,ALERT_ACTION,orText(str(t,"requestAt"),at),true);
        else if(NUM(t,"pendingGuestMessageCount"))activityAdd(t,ALERT_GUEST,at,true);
        else if(IS(t,"hasActionableProposedPlan"))activityAdd(t,ALERT_PLAN,at,true);
        else if(strcmp(end,since)>0&&!working(str(t,"status")))
            activityAdd(t,!strcmp(str(t,"status"),"failed")?ALERT_FAILED:ALERT_DONE,end,true);
    }
    activitySeen(latest);
}
static bool activityTick(void){
    bool repaint=alerts.dirty;alerts.dirty=false;
    u64 now=osGetTime();
    if(alerts.saveAt&&now>=alerts.saveAt){alerts.saveAt=0;savePreferences();}
    if(alerts.popup&&now>=alerts.until){alerts.popup=0;repaint=true;}
    if(alerts.waiting&&now>=alerts.nextHome){
        if((prefs.alerts&SETTING_HOME)&&(prefs.alerts&SETTING_ALERTS)&&!alerts.homeFailed){
            const char *msg=alerts.waiting>1?"Several threads have updates. Open T3DS to review them.":
                  alerts.lastType==ALERT_DONE?"A run finished. Open T3DS to see the result.":
                  "A thread needs your attention. Open T3DS to review it.";
            if(!homePost(msg)){alerts.homeFailed=true;repaint=true;}
        }
        alerts.waiting=0;alerts.nextHome=now+60000;
    }
    if(view==CHAT&&!usageOpen()&&!trackerOpen()&&chat.first==lastLine(&chat)){
        for(int i=0;i<alerts.n;i++)if(alerts.list[i].unread&&!strcmp(thread,alerts.list[i].id)){
            alerts.list[i].unread=false;repaint=true;
            if(alerts.popup==alerts.list[i].serial)alerts.popup=0;
        }
    }
    return repaint;
}
