#include "documents.h"
#define EACH(list,i,v) json_array_foreach((list),i,v)
#define IS(v,k) json_is_true(GET(v,k))
#define NUM(v,k) ((int)json_integer_value(GET(v,k)))
static void putString(json_t *v,const char *k,const char *s){json_object_set_new(v,k,json_string(s));}
static void putInt(json_t *v,const char *k,int n){json_object_set_new(v,k,json_integer(n));}
static bool inList(json_t *v,const char *s){
    size_t i;json_t *e;
    EACH(v,i,e)if(json_is_string(e)&&!strcmp(json_string_value(e),s))return true;
    return false;
}
static void note(const char *s,int kind){
    if(*s)addText(&inspector,s,kind);
}
static void gap(void){note("\n",PLAIN);}
static void pair(const char *name,const char *value){
    if(!value||!*value)return;
    char line[480];snprintf(line,sizeof line,"%s    %s",name,value);note(line,PLAIN);
}
static void countPair(const char *name,int v){
    char num[16];snprintf(num,sizeof num,"%d",v);pair(name,num);
}
static void namesLine(const char *key,json_t *list,const char *field){
    char names[400]={0};size_t i;json_t *v;
    EACH(list,i,v){
        const char *s=field?str(v,field):(json_is_string(v)?json_string_value(v):"");
        if(!*s)continue;
        size_t used=strlen(names);
        snprintf(names+used,sizeof names-used,"%s%s",used?", ":"",s);
    }
    pair(key,names);
}
static void codeLines(const char *s,bool diff){
    while(*s&&inspector.length<4096){
        const char *end=strchr(s,'\n');size_t n=end?(size_t)(end-s):strlen(s);
        int color=CODE_LINE;
        if(diff&&(*s=='@'||!strncmp(s,"diff --",7)))color=EMPHASIS;
        else if(diff&&*s=='+')color=ADDED;
        else if(diff&&*s=='-')color=REMOVED;
        char line[1025];size_t pos=0;
        if(!n)gap();
        while(pos<n){
            size_t len=n-pos>1024?1024:n-pos;
            memcpy(line,s+pos,len);line[len]=0;
            note(line,color);pos+=len;
        }
        if(!end)break;
        s=end+1;
    }
}
static void renderPage(void){
    if(!onPage())return;
    build();ensureVisible();pageText();
}
static json_t *pageState(Page *p){
    if(!p->local)p->local=json_object();
    return p->local;
}
static Option *selectedOption(void){return sel>=0&&sel<optionCount?&options[sel]:NULL;}
static const char *orText(const char *s,const char *fallback){return s&&*s?s:fallback;}
static void putFlag(json_t *v,const char *k,bool value){json_object_set_new(v,k,json_boolean(value));}
static Page *parentKind(int kind){
    for(int i=depth-1;i>=0;i--)if(stack[i].kind==kind)return &stack[i];
    return NULL;
}
static void popPage(void){
    if(!depth)return;
    if(currentPage()->kind==PAIR_CHECK)discardPairing();
    if(currentPage()->kind==DISPLAY_QR)wipeBytes(qrPixels,sizeof qrPixels);
    if(currentPage()->kind==REMOTE_TERM)detachTerminal();
    if(currentPage()->kind==REMOTE_VIEW)previewStop();
    if(currentPage()->kind==READ_ASSET)releaseAsset();
    Page *p=&stack[--depth];json_decref(p->args);json_decref(p->data);json_decref(p->local);memset(p,0,sizeof *p);
}
static void previousPage(void){
    if(saving())return;
    bool refreshFiles=currentPage()&&IS(currentPage()->local,"refreshFiles");
    int client=depth==1?currentPage()->kind:-1;
    bool environment=currentPage()&&(currentPage()->kind==PAIR_ADD||currentPage()->kind==CONNECTION_INFO);
    stopRemote();popPage();
    if(!depth&&(client==PREF_DEVICE||client==PREF_ACCOUNT||client==PREF_NOTICES)){
        panel=HOME;sel=(client==PREF_DEVICE?UI_MENU:client==PREF_ACCOUNT?HOST_MENU:ALERT_MENU)-MACHINES;
        listY=0;build();ensureVisible();return;
    }
    if(!depth&&environment){showEnvironments();return;}
    if(!depth){leaveOverlay();return;}
    Page *p=currentPage();sel=p->selection;listY=p->y;
    if(refreshFiles&&p->kind==FLOW_FILES)request("workflows.getDefinition",json_object(),false);
    renderPage();
}
static void showPage(int kind,json_t *args){
    if(depth>=(int)(sizeof stack/sizeof *stack)){
        json_decref(args);strcpy(status,"Press B to go back first");return;
    }
    if(view!=OVERLAY)enterOverlay();
    stopRemote();
    Page *prev=currentPage();
    if(prev){prev->selection=sel;prev->y=listY;prev->scroll=inspector.first;}
    panel=SHEET;detail=false;status[0]=0;
    Page *p=&stack[depth++];memset(p,0,sizeof *p);
    p->kind=kind;p->args=args?args:json_object();
    listY=sel=0;focusVisible=true;
    renderPage();
}
static void loadPage(const char *command,json_t *args){
    Page *p=currentPage();
    if(!p){json_decref(args);return;}
    if(p->kind==REMOTE_TERM)detachTerminal();
    p->command=command;p->error[0]=0;
    if(args&&args!=p->args){json_decref(p->args);p->args=args;}
    if(!strcmp(command,"patch")||!strcmp(command,"history")){
        json_t *r=document(command,p->args);
        if(r){json_decref(p->data);p->data=r;p->scroll=0;}
        else{COPY(p->error,status);status[0]=0;}
    }else request(command,json_incref(p->args),false);
    renderPage();
}
static void fetchPage(int kind,const char *command,json_t *args){
    int was=depth;showPage(kind,args);
    if(depth>was)loadPage(command,NULL);
}
static void reloadPage(void){
    Page *p=currentPage();if(!p)return;
    if(p->kind==CONFIRM)return;
    if(p->kind==REMOTE_VIEW){workspacePick(p,-1,0,0);return;}
    if(p->kind==OPTIONS||p->kind==QUEUE_PAGE){workspacePick(p,-2,0,0);return;}
    if(p->command)loadPage(p->command,NULL);else renderPage();
}
/* Every external action previews both target and payload. The confirm
   page opens on Cancel, and no refresh can repeat a submission. */
static void confirmWrite(const char *tag,json_t *args,const char *name,const char *target,
                         const char *preview,bool viaMcp){
    int was=depth;
    json_t *description=json_pack("{s:s,s:s,s:s}","name",name,"target",target,"preview",preview?preview:"");
    showPage(CONFIRM,args);
    if(depth==was){json_decref(description);return;}
    Page *p=currentPage();p->data=description;p->command=tag;p->viaMcp=viaMcp;
    renderPage();
}
static void confirmFile(Page *p);
static void checkFile(Page *p,const Remote *r);
static void checkHostSettings(Page *p,const Remote *r);
static void checkAutomation(Page *p,const Remote *r);
static const char *auPreflight(Page *p);
static void startAsset(Page *p,const Remote *r);
static void remoteResult(const Remote *r){
    if(!strcmp(r->tag,"pullRequests.list")||!strcmp(r->tag,"issues.list")){receiveTickets(r);return;}
    Page *p=currentPage();if(!p)return;
    if(p->kind==REMOTE_TERM&&r->write&&!strcmp(r->tag,"terminal.write")){
        if(r->error[0]){termEndInput();COPY(p->error,r->error);COPY(status,r->error);renderPage();}
        return;
    }
    if(p->kind==CONFIRM&&p->mode==2&&!strcmp(r->tag,"projects.readFile")){checkFile(p,r);return;}
    if(p->kind==CONFIRM&&p->mode==2&&!strcmp(r->tag,"server.getSettings")){checkHostSettings(p,r);return;}
    if(p->kind==CONFIRM&&p->mode==2&&auPreflight(p)&&!strcmp(r->tag,auPreflight(p))){checkAutomation(p,r);return;}
    if(r->error[0]){
        COPY(p->error,r->error);
        if(r->write){sel=0;p->mode=1;}
        renderPage();return;
    }
    if(r->write){
        if(!strncmp(r->tag,"pullRequests.",13)||!strncmp(r->tag,"issues.",7))trackerSaved(r);
        else workspaceSaved(r);
        return;
    }
    if(p->kind==APPROVALS&&!strcmp(str(p->args,"threadId"),thread)&&json_is_array(GET(r->value,"runtimeRequests"))){
        json_decref(requirements);requirements=json_incref(GET(r->value,"runtimeRequests"));
    }
    json_decref(p->data);p->data=json_incref(r->value);
    p->error[0]=0;p->scroll=p->kind==REMOTE_TERM?4096:0;
    if(p->kind==READ_ASSET)startAsset(p,r);
    renderPage();
}
#include "attachments.h"
static void submitWrite(Page *p){
    if(p->mode||waiting()||!p->command)return;
    if(!strcmp(p->command,"projects.writeFile")){confirmFile(p);return;}
    if(!strcmp(p->command,"server.updateSettings")){
        p->mode=2;request("server.getSettings",json_object(),false);renderPage();return;
    }
    const char *check=auPreflight(p);
    if(check){p->mode=2;request(check,json_object(),false);renderPage();return;}
    if(!p->viaMcp){request(p->command,json_incref(p->args),true);renderPage();return;}
    json_t *payload=json_copy(p->args);
    if(!payload){strcpy(status,"Out of memory");return;}
    if((!strcmp(p->command,"t3_thread_launch")||!strcmp(p->command,"t3_thread_send_attachments"))
        &&GET(payload,"attachments")){
        json_t *refs=attachmentPayload(payload);
        if(!refs||json_object_set_new(payload,"attachments",refs)){
            json_decref(payload);p->mode=1;sel=0;
            COPY(p->error,"Attachment upload failed. No message sent.");renderPage();return;
        }
    }
    json_t *v=rpc(p->command,payload);
    Remote result={.tag=p->command,.args=json_incref(p->args),.value=v,.write=true};
    if(!v){COPY(result.error,"Not confirmed. Check before retrying");status[0]=0;}
    remoteResult(&result);json_decref(result.args);json_decref(v);
}
#include "pairing.h"
#include "sidebar-cache.h"
#include "mobile.h"
#include "sidebar.h"
static void buildPage(void){
    Page *p=currentPage();optionCount=0;if(!p)return;
    if(p->kind==CONFIRM){
        rowName(p,"Confirm","");
        if(saving())return;
        action(0,"Cancel");
        if(!p->mode)action(1,str(p->data,"name"));
    }else if(p->kind==RESULT){
        rowName(p,str(p->args,"title"),"");action(0,"Back");
    }else if(environmentPage(p))environmentRows(p);
    else if(p->kind<=LINKED)ticketRows(p);
    else workspaceRows(p);
}
static void pageText(void){
    Page *p=currentPage();if(!p)return;
    inspector.length=0;
    if(p->kind==CONFIRM){
        note(str(p->data,"name"),EMPHASIS);note(str(p->data,"target"),FADED);
        gap();
        if(p->command&&(!strcmp(p->command,"projects.writeFile")||!strcmp(p->command,"workflows.saveDefinition")))codeLines(str(p->data,"preview"),true);
        else note(str(p->data,"preview"),PLAIN);
        if(p->mode==2)note("Checking for newer edits...",FADED);
        if(saving()){gap();note("Waiting for confirmation...",EMPHASIS);}
    }else if(p->kind==RESULT)note(str(p->args,"body"),PLAIN);
    else if(waiting()&&!p->data){gap();note("Loading...",FADED);}
    else if(environmentPage(p))environmentText(p);
    else if(p->kind<=LINKED)ticketText(p);
    else workspaceText(p);
    if(*p->error){
        gap();note(p->error,REMOVED);
        if(p->kind!=CONFIRM&&!environmentPage(p))note("Y refreshes this view",FADED);
    }
    setFirst(&inspector,p->scroll);
}
static void useChoice(int code,int arg,int delta){
    Page *p=currentPage();if(!p||waiting())return;
    if(p->kind==CONFIRM){if(code==1)submitWrite(p);else previousPage();return;}
    if(p->kind==RESULT){previousPage();return;}
    status[0]=0;
    if(environmentPage(p))environmentPick(p,code,delta);
    else if(p->kind<=LINKED)ticketPick(p,code,arg,delta);
    else workspacePick(p,code,arg,delta);
    if(p==currentPage()&&onPage())renderPage();
}
static void pickOption(int i){
    if(i<optionCount)useChoice(options[i].code,options[i].arg,0);
}
static void pageShortcut(void){
    if(currentPage()->shortcut[0])useChoice(-1,0,0);
}
static void resetNavigation(void){
    forgetMobileShell();resetInbox();detachTerminal();stopRemote();clearPages();releaseTickets();clearWorkspace();
}
#include "tracker.h"
#include "workspace.h"

/* Left always goes back unless the focused control has a value that the
   D-pad can actually cycle. Confirmation rows only respond to A or touch. */
static void changeChoice(int delta){
    if(waiting()||!optionCount){if(delta<0)previousPage();return;}
    Page *p=currentPage();Option *o=&options[sel];
    int c=o->code;
    bool cycle=(p->kind==PREF_DEVICE&&(c==CS_THEME||c==CS_DELIVERY))||(p->kind==READ_OPTIONS&&c==RD_RATE)||(p->kind==WORK_SNOOZE&&c==WK_ADJUST)||(p->kind==FILTERS&&(c==Q_STATE||c==Q_INVOLVE||c==Q_SORT||c==Q_DRAFT||c==Q_CHECK))||
               ((p->kind==SEND_DRAFT||p->kind==NEW_DRAFT)&&
                (c==D_MODE||c==D_FRESH||c==D_RUNTIME||c==D_INTERACTION||c==D_WORKSPACE||c==D_ORIGIN))||
               taskCanCycle(p->kind,c);
    if(cycle)useChoice(c,o->arg,delta);
    else if(delta<0)previousPage();
    else if(!environmentPage(p)&&p->kind!=CONFIRM&&p->kind!=RESULT&&p->kind!=NEW_CHOICE)
        useChoice(c,o->arg,0);
}
