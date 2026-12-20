/* The lower screen owns selection. The upper screen has its own scroll
   position. Keep a short stack of screens, with only one set of rows. */
#define MAX_OPTIONS 250
enum {
    FILTERS, SCOPE, ITEM, DISCUSSION, CHECKS, PATCH, EDIT_ITEM, REACTIONS, CHOICES,
    NEW_ISSUE, REVIEW, LINKED, CONFIRM, RESULT, CONTEXT, ORGANIZE, OPTIONS, MODELS,
    ARCHIVE, FILES, FILE_TEXT, FILE_SEARCH, HISTORY, APPROVALS, PLAN_VIEW, TERMINAL,
    WORKFLOWS, SCHEDULES, DEVICES, PREVIEWS, BRANCHES, CHANGES, ACCOUNTS, PROJECT_ACTIONS,
    HELP_PAGE, QUEUE_PAGE,THREAD_QUESTIONS,THREAD_OPTIONS,THREAD_PICKER,
    LOCAL_DIFF,LOCAL_COMMIT,LOCAL_REFS,LOCAL_TREE, REMOTE_TERM,REMOTE_DEVICE,REMOTE_BROWSER,
    WORK_AREA,PROJECT_OPTIONS,PROJECT_ADD,NEW_DRAFT,SEND_DRAFT,NEW_MODELS,NEW_PROVIDER,TASK_INFO,WORKFLOW_INFO,FILE_EDITOR,
    FLOW_QUESTION,SCHEDULE_EDIT,ATTACHMENTS,ATTACH_FILE,NEW_OPTION,NEW_CHOICE,CONNECTION_INFO,NEW_PROJECT_PATH,REMOTE_VIEW,FILE_LINE,PR_CREATE,PR_PROJECT,PR_BASE,PR_ACTIONS,PAIR_ADD,PAIR_CHECK,PAIR_DROP,
    WORK_HUB,WORK_GOAL,WORK_HANDOFF,WORK_DESTINATION,WORK_AGENT,WORK_CHILD,WORK_GUEST,
    WORK_GUEST_MESSAGE,WORK_ARRANGE,WORK_SNOOZE,WORK_SEND,WORK_GROUP,WORK_SHARE_LINK,
    INSERT_MENU,INSERT_LIST,INSERT_IMPORT,
    READER,READ_ARTICLE,READ_ASSET,READ_APP,READ_ACTION,READ_SOURCE,READ_OPTIONS,READ_APP_INFO,READ_APP_RESULT,
    READ_CATALOG,READ_VOICES,READ_SEND,READ_PROVIDER,
    PREF_DEVICE,PREF_NOTICES,PREF_FEED,PREF_STORAGE,PREF_ACCOUNT,HOST_PROVIDERS,HOST_INSTANCE,HOST_AUTH,HOST_ACCESS,HOST_CLIENT,
    HOST_GENERAL,HOST_CATEGORY,HOST_SETTING,HOST_GATEWAY,HOST_SERVICE,HOST_RESOURCES,HOST_PERMISSIONS,
    HOST_PROVIDER_ADD,HOST_PROVIDER_EDIT,HOST_PROVIDER_REMOVE,HOST_MCP_LOGIN,DISPLAY_QR,
    TASK_TRIGGER,TASK_TARGET,TASK_PROJECT,TASK_THREADS,TASK_HOOK,TASK_FILTERS,TASK_FILTER,
    TASK_DELIVERIES,TASK_DELIVERY,FLOW_FILES,FLOW_DOCUMENT
};
typedef struct {
    int code,arg;
    char label[144],value[72],sub[104];
} Option;
static Option options[MAX_OPTIONS];
static int optionCount;
typedef struct {
    int kind,index,selection,y,scroll,mode;
    json_t *args,*data,*local; /* local stays on this page, separate from the wire request */
    const char *command;
    bool viaMcp;
    char error[96],name[80],shortcut[40];
} Page;
static Page stack[18];
static int depth;
static Page *currentPage(void){return depth?&stack[depth-1]:NULL;}
static bool onPage(void){return view==OVERLAY&&panel==SHEET&&depth>0;}
static bool canAdd(void){return optionCount<MAX_OPTIONS;}
static void option(int code,int arg,const char *label,const char *value,const char *sub){
    if(!canAdd())return;
    Option *o=&options[optionCount++];
    o->code=code;o->arg=arg;
    COPY(o->label,label?label:"");COPY(o->value,value?value:"");COPY(o->sub,sub?sub:"");
}
static void action(int code,const char *label){option(code,0,label,NULL,NULL);}
static void rowName(Page *p,const char *name,const char *shortcut){
    COPY(p->name,name);COPY(p->shortcut,shortcut?shortcut:"");
}
#include "third_party/qrcodegen/qrcodegen.h"
static uint8_t qrPixels[qrcodegen_BUFFER_LEN_MAX];
static void releaseAsset(void);
static void clearPages(void){
    if(cameraMode)closeViewfinder();
    wipeBytes(qrPixels,sizeof qrPixels);
    releaseAsset();
    discardPairing();
    if(preview.active)previewStop();
    while(depth){
        Page *p=&stack[--depth];json_decref(p->args);json_decref(p->data);json_decref(p->local);
        memset(p,0,sizeof *p);
    }
}
static void buildPage(void);
static void buildTickets(void);
static void fetchTickets(bool more);
static void enterTickets(void);
static void resetNavigation(void);
static void openTicket(int i);
static void trackerShortcut(int key);
static void prCreateOpen(json_t *optionalContext);
static void pickOption(int i);
static void previousPage(void);
static void reloadPage(void);
static void pageShortcut(void);
static void changeChoice(int delta);
static void contextMenu(void);
static void pageText(void);
static void recordVoice(void);
static void threadHistory(void);
static void ticketRows(Page *p);
static void ticketText(Page *p);
static void ticketPick(Page *p,int code,int arg,int delta);
static void workspaceRows(Page *p);
static void workspaceText(Page *p);
static void workspacePick(Page *p,int code,int arg,int delta);
static void workspaceSaved(const Remote *result);
static void trackerSaved(const Remote *result);
static void receiveTickets(const Remote *r);
static void releaseTickets(void);
static void showPage(int kind,json_t *args);
static void loadPage(const char *command,json_t *args);
static void clearWorkspace(void);
#include "preferences.h"
static void readPreferences(void){
#ifndef T3DS_SIM
    FILE *f=fopen(DIR3 "preferences.cfg","r");
    if(!f)return;
    int a,b,c,d;
    if(fscanf(f,"T3DS1 %d %d %d %d",&a,&b,&c,&d)==4&&a>=0&&a<TAB_COUNT&&b>=0&&b<4){
        firstTab=a;period=b;usedMode=c==1;
        if(d>=PROGRESS_HIDDEN&&d<=PROGRESS_LIVE)showProgress=d;
        char ip[16];unsigned port;int paired;
        if(fscanf(f,"%15s %u %d",ip,&port,&paired)==3)
            for(int i=0;i<count;i++)if(hosts[i].port==port&&!strcmp(hosts[i].ip,ip)&&hosts[i].paired==paired)current=i;
        char line[3072];
        if(fgets(line,sizeof line,f)&&fgets(line,sizeof line,f)){
            json_t *v=json_loads(line,0,NULL);applyPreferences(v);json_decref(v);
        }
    }
    fclose(f);
#endif
}
static void savePreferences(void){
#ifndef T3DS_SIM
    FILE *f=fopen(DIR3 "preferences.cfg","w");
    const Host *h=&hosts[current];
    bool ok=f&&fprintf(f,"T3DS1 %d %d %d %d %s %u %d\n",firstTab,period,usedMode,showProgress,h->ip,h->port,h->paired)>0;
    json_t *v=preferenceData();
    if(ok&&(!v||json_dumpf(v,f,JSON_COMPACT)||fputc('\n',f)==EOF))ok=false;
    json_decref(v);if(f&&fclose(f))ok=false;
    if(!ok)strcpy(status,"SD write failed. Changed for this session");
#endif
}
static void adjustPreference(int id,int delta){
    if(id==START_TAB)firstTab=(firstTab+TAB_COUNT+delta)%TAB_COUNT;
    else if(id==RANGE){period=(period+4+delta)%4;bar=-1;if(tab==USAGE_TAB)requestUsage(false);}
    else if(id==SHOW_LIMITS)usedMode=!usedMode;
    else if(id==PROGRESS){showProgress=(showProgress+3+delta)%3;redrawMessages();}
    else return;
    savePreferences();
}
static const char *prefValue(int id){
    if(id==MACHINES)return hosts[current].name;
    if(id==UI_MENU)return skins[prefs.theme];
    if(id==ALERT_MENU){
        static char countText[24];int n=activityUnread();
        if(n){snprintf(countText,sizeof countText,"%d unread",n);return countText;}
        return !(prefs.alerts&SETTING_ALERTS)?"Off":prefs.alerts&SETTING_HOME?"HOME + app":"In app";
    }
    if(id==HOST_MENU)return hosts[current].name;
    if(id==START_TAB)return tabName[firstTab];
    if(id==RANGE)return rangeName[period];
    if(id==SHOW_LIMITS)return usedMode?"Used":"Remaining";
    if(id==PROGRESS)return showProgress==PROGRESS_LIVE?"Live only":showProgress==PROGRESS_ALL?"All":"Hide";
    return "";
}
