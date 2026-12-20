/* Actions always target the row that opened the sheet, even when another
   conversation is live behind it. Keep identities separate from captions. */
enum {
    W_FIND=1,W_NEW,W_ORGANIZE,W_CHANGE,W_ARCHIVE,W_UNARCHIVE,W_FILES,W_ENTRY,W_CONTENT,W_READ,
    W_HISTORY,W_EARLIER,W_OPTIONS,W_MODEL,W_PLAN,W_APPROVALS,W_PR,W_ISSUES,W_SEND,W_STOP,W_FILE_SEARCH,
    W_OPEN,W_SNOOZE,W_RENAME,W_TERMINAL,W_BRANCH,W_DIFF,W_ADD,W_QUEUE,W_ASK,W_DICTATE,W_FORK,
    W_TASKS,W_WORKFLOWS,W_BROWSE,W_DEVICES,W_ENV,W_EDIT,W_PIN,W_BACK,W_MORE,W_PREV,W_AREA,W_SETTLE,W_SETTINGS,W_NEW_OPTIONS,W_PROJECT_SETTINGS,W_HISTORY_MORE,W_NEW_PR,
    W_HUB,W_CUSTOM_TIME,W_ARRANGE,W_READER
};
static void openWorkHub(json_t *a);
#include "machine-pages.h"
#include "thread-pages.h"
#include "source-pages.h"
static bool auNonblank(const char *text);
#include "composer.h"
#include "editor.h"
#include "project-pages.h"
#include "pr-create.h"
#include "thread-tools.h"
#include "reader.h"
#include "client-settings.h"
#include "account-http.h"
#include "account-pages.h"
#include "automation-pages.h"
static bool projectScreen(int kind){
    return kind==PROJECT_OPTIONS||kind==PROJECT_ADD||kind==NEW_PROJECT_PATH||kind==PROJECT_ACTIONS;
}
static bool newPrScreen(int kind){return kind>=PR_CREATE&&kind<=PR_ACTIONS;}
static bool automationScreen(int kind){
    return kind==WORKFLOWS||kind==SCHEDULES||kind==TASK_INFO||kind==WORKFLOW_INFO||kind==FLOW_QUESTION||kind==SCHEDULE_EDIT||
           (kind>=TASK_TRIGGER&&kind<=FLOW_DOCUMENT);
}
static bool threadScreen(int kind){
    return kind==APPROVALS||kind==OPTIONS||kind==MODELS||(kind>=QUEUE_PAGE&&kind<=THREAD_PICKER);
}
static bool sourceScreen(int kind){
    return kind==CHANGES||kind==BRANCHES||(kind>=LOCAL_DIFF&&kind<=LOCAL_TREE);
}
static bool machineScreen(int kind){
    return kind==REMOTE_VIEW||kind==TERMINAL||kind==DEVICES||kind==PREVIEWS||(kind>=REMOTE_TERM&&kind<=REMOTE_BROWSER);
}
static void clearWorkspace(void){resetMedia();json_decref(drafts);drafts=NULL;}
static void contextMenu(void){
    if(view==OVERLAY||trackerOpen()||usageOpen())return;
    Row r=nrows?rowv[sel]:(Row){0};
    Thr *t=nrows&&r.kind==R_THREAD?&projs[r.p].t[r.t]:r.kind==R_INBOX?&inbox[r.t].th:NULL;
    int p=r.p;
    if(r.kind==R_INBOX){p=0;while(p<nproj&&strcmp(projs[p].id,inbox[r.t].pid))p++;}
    if(!nrows||r.kind==R_GROUP||r.kind==R_PAGE||r.kind==R_PROJMORE)p=nproj;
    const char *pid=p<nproj?projs[p].id:r.kind==R_INBOX?inbox[r.t].pid:"";
    bool opened=t&&!strcmp(t->id,thread);
    json_t *args=json_pack("{s:s,s:s,s:s,s:i,s:b,s:b,s:b,s:b}",
        "projectId",pid,"threadId",t?t->id:"","title",t?t->title:p<nproj?projs[p].title:"Workspace",
        "project",p,"pinned",t&&t->pinned,"snoozed",t&&t->snoozed,"settled",t&&t->settled,"open",opened);
    if(p<nproj&&projs[p].root)json_object_set(args,"cwd",projs[p].root);
    if(t){json_object_set_new(args,"updated",json_integer(t->updated));json_object_set_new(args,"waiting",json_boolean(t->waiting));putString(args,"model",t->model);putString(args,"status",opened?state:t->status);putInt(args,"items",t->items);}
    if(opened&&*str(conversationInfo,"worktreePath"))putString(args,"cwd",str(conversationInfo,"worktreePath"));
    showPage(CONTEXT,args);
}
static void threadHistory(void){
    if(!*thread||!json_is_string(historyCursor)){strcpy(status,"Start of available history");return;}
    fetchPage(HISTORY,"history",json_pack("{s:s,s:O}","threadId",thread,"cursor",historyCursor));
}
static void showHistory(json_t *data){
    size_t i;json_t *v;bool any=false;
    EACH(GET(data,"items"),i,v){
        json_t *it=GET(v,"item");const char *type=str(it,"type");
        bool user=!strcmp(type,"user_message");
        if(user&&!strcmp(str(it,"createdBy"),"system"))continue;
        if(!user&&(strcmp(type,"assistant_message")||(showProgress!=PROGRESS_ALL&&!strcmp(str(it,"phase"),"commentary"))))continue;
        if(any)gap();
        note(user?"You":"T3 Code",EMPHASIS);richText(&inspector,str(it,"text"),NULL);any=true;
    }
    if(!any)note("No visible messages in this part of the history.",FADED);
}
static const char *lastPart(const char *s){
    const char *slash=strrchr(s,'/');return slash&&slash[1]?slash+1:s;
}
static void fileRows(Page *p){
    bool content=p->kind==FILE_SEARCH;
    json_t *data=GET(p->data,content?"matches":"entries");
    int n=(int)json_array_size(data);
    rowName(p,content?"Text matches":"Files","Find");
    if(!p->data)return;
    if(p->index>=n)p->index=0;
    if(p->index)action(W_PREV,"Previous page");
    for(int i=p->index;i<n&&i<p->index+100;i++){
        json_t *it=json_array_get(data,i);const char *path=str(it,"path");
        if(content){
            char label[32];snprintf(label,sizeof label,"Line %d",NUM(it,"lineNumber"));
            option(W_ENTRY,i,lastPart(path),label,str(it,"lineContent"));
        }else option(W_ENTRY,i,lastPart(path),!strcmp(str(it,"kind"),"directory")?"Folder":NULL,
                    GET(p->args,"query")?path:NULL);
    }
    if(n>p->index+100)action(W_MORE,"Next page");
    action(W_CONTENT,"Search file contents");
    if(!content&&!GET(p->args,"query"))action(E_NEW,"New text file");
}
static void filePick(Page *p,int code,int arg){
    const char *cwd=str(p->args,"cwd");
    if(code==E_NEW){
        if(!keyboard("New file name",""))return;
        if(!attachmentName(entry)){strcpy(status,"Use a file name without slashes");return;}
        const char *dir=str(p->args,"directoryPath");
        char path[2048];
        if(snprintf(path,sizeof path,"%s%s%s",dir,*dir?"/":"",entry)>=(int)sizeof path){strcpy(status,"Path too long");return;}
        fetchPage(FILE_TEXT,"projects.readFile",json_pack("{s:s,s:s,s:b}","cwd",cwd,"relativePath",path,"allowMissing",1));
    }else if(code==-1||code==W_CONTENT){
        if(!keyboard(code==-1?"Find file by name":"Find text in workspace",""))return;
        if(strlen(entry)>256){strcpy(status,"Search is too long");return;}
        if(code==-1)fetchPage(FILES,"projects.searchEntries",json_pack("{s:s,s:s,s:i}","cwd",cwd,"query",entry,"limit",120));
        else fetchPage(FILE_SEARCH,"projects.searchContents",json_pack("{s:s,s:s,s:i,s:b,s:b,s:b}",
             "cwd",cwd,"query",entry,"limit",80,"caseSensitive",0,"wholeWord",0,"useRegex",0));
    }else if(code==W_ENTRY){
        json_t *it=json_array_get(GET(p->data,p->kind==FILE_SEARCH?"matches":"entries"),arg);
        const char *path=str(it,"path");
        if(!strcmp(str(it,"kind"),"directory"))fetchPage(FILES,"projects.listEntries",json_pack("{s:s,s:s}","cwd",cwd,"directoryPath",path));
        else fetchPage(FILE_TEXT,"projects.readFile",json_pack("{s:s,s:s}","cwd",cwd,"relativePath",path));
    }else if(code==W_MORE||code==W_PREV){p->index+=code==W_MORE?100:-100;sel=listY=p->scroll=0;}
}
static void workspaceRows(Page *p){
    if(accountPage(p->kind)){accountRows(p);return;}
    if(clientSettings(p->kind)){clientRows(p);return;}
    if(reading(p->kind)){readerRows(p);return;}
    if(workScreen(p)){workRows(p);return;}
    if(projectScreen(p->kind)){projectPageRows(p);return;}
    if(newPrScreen(p->kind)){prCreateRows(p);return;}
    if(editorScreen(p->kind)){editorRows(p);return;}
    if(draftScreen(p->kind)){draftRows(p);return;}
    if(automationScreen(p->kind)){automationPageRows(p);return;}
    if(threadScreen(p->kind)){threadPageRows(p);return;}
    if(sourceScreen(p->kind)){sourcePageRows(p);return;}
    if(machineScreen(p->kind)){machinePageRows(p);return;}
    json_t *a=p->args,*d=p->data,*it;size_t i;bool hasThread=*str(a,"threadId")!=0;
    switch(p->kind){
    case CONTEXT:
        rowName(p,"Actions","Find");
        if(hasThread){
            int pending=IS(a,"open")?pendingCount():IS(a,"waiting");
            option(W_APPROVALS,0,"Questions & approvals",pending?"Needs you":NULL,NULL);
            action(W_SETTINGS,"Thread settings");
            action(W_QUEUE,"Queued messages");
            action(W_AREA,"Files, Git & terminal");
            action(W_SEND,"Reply options");
            action(W_BROWSE,"Browser previews");
            action(W_ORGANIZE,"Organize thread");
            action(W_HUB,"Goals, agents & handoff");
            if(IS(a,"open")){
                action(W_READER,"Messages, apps & files");
                if(json_is_string(historyCursor))action(W_HISTORY,"Earlier messages");
                if(runPlan)action(W_PLAN,"Plan");
                if(working(state))action(W_STOP,"Stop run");
            }
        }else if(*str(a,"cwd")){
            action(W_NEW_OPTIONS,"New thread with options");action(W_NEW,"Quick start");action(W_FILES,"Files");action(W_DIFF,"Local changes");action(W_BRANCH,"Branches & worktrees");
        }
        if(*str(a,"projectId")){
            if(!hasThread)action(W_PROJECT_SETTINGS,"Project settings");
            action(W_NEW_PR,"New pull request");
            action(W_PR,"Project pull requests");action(W_ISSUES,"Project issues");
        }
        if(!hasThread)action(W_ADD,"Add project");
        action(W_FIND,"Find project or thread");action(W_ARCHIVE,"Archived threads");
        action(W_WORKFLOWS,"Workflows");action(W_TASKS,"Scheduled tasks");
        break;
    case WORK_AREA:
        rowName(p,"Workspace","");
        action(W_FILES,"Files");action(W_DIFF,"Local changes");action(W_BRANCH,"Branches & worktrees");
        action(W_TERMINAL,"Terminal");action(W_BROWSE,"Browser previews");action(W_DEVICES,"Devices");
        break;
    case ORGANIZE:
        rowName(p,"Organize","");
        action(W_RENAME,"Rename thread");action(W_FORK,"Fork thread");
        action(W_PIN,IS(a,"pinned")?"Unpin":"Pin");
        if(IS(a,"snoozed"))action(W_SNOOZE,"Unsnooze");
        else{option(W_SNOOZE,1,"Snooze","1 hour",NULL);option(W_SNOOZE,24,"Snooze","1 day",NULL);}
        action(W_CHANGE,IS(a,"settled")?"Mark active":"Settle");
        action(W_ASK,"Mark unread");action(W_ARCHIVE,"Archive thread");
        action(W_CUSTOM_TIME,"Snooze until…");action(W_ARRANGE,"Arrange & group");break;
    case ARCHIVE:
        rowName(p,"Archived threads","");
        EACH(GET(d,"threads"),i,it)option(W_UNARCHIVE,i,str(it,"title"),"Restore",projectName(str(it,"projectId")));
        break;
    case FILES:case FILE_SEARCH:fileRows(p);break;
    case FILE_TEXT:
        rowName(p,"File",editableFile(d)?"Edit":"");
        if(d){
            if(editableFile(d))action(E_OPEN,json_is_false(GET(d,"exists"))?"Write new text":"Edit lines");
            action(W_READ,"Page down");action(W_PREV,"Page up");action(W_BACK,"Back to files");
        }
        break;
    case HISTORY:
        rowName(p,"Earlier messages","");
        if(*str(d,"nextCursor"))action(W_EARLIER,"Load earlier messages");
        action(W_BACK,"Back");break;
    case PLAN_VIEW:rowName(p,"Plan","");action(W_BACK,"Back");break;
    }
}
static void workspaceText(Page *p){
    if(accountPage(p->kind)){accountText(p);return;}
    if(clientSettings(p->kind)){clientText(p);return;}
    if(reading(p->kind)){readerText(p);return;}
    if(workScreen(p)){workText(p);return;}
    if(projectScreen(p->kind)){projectPageText(p);return;}
    if(newPrScreen(p->kind)){prCreateText(p);return;}
    if(editorScreen(p->kind)){editorText(p);return;}
    if(draftScreen(p->kind)){draftText(p);return;}
    if(automationScreen(p->kind)){automationPageText(p);return;}
    if(threadScreen(p->kind)){threadPageText(p);return;}
    if(sourceScreen(p->kind)){sourcePageText(p);return;}
    if(machineScreen(p->kind)){machinePageText(p);return;}
    json_t *d=p->data,*a=p->args,*it;size_t i;
    Option *o=&options[sel];
    switch(p->kind){
    case FILES:case FILE_SEARCH:
        note(*str(a,"directoryPath")?str(a,"directoryPath"):str(a,"cwd"),EMPHASIS);gap();
        if(optionCount&&o->code==W_ENTRY){
            it=json_array_get(GET(d,p->kind==FILE_SEARCH?"matches":"entries"),o->arg);
            note(str(it,"path"),PLAIN);note(str(it,"lineContent"),FADED);
        }else if(optionCount)note(o->label,PLAIN);
        if(IS(d,"truncated"))note("Partial results",FADED);
        break;
    case FILE_TEXT:
        note(str(d,"relativePath"),EMPHASIS);
        if(json_is_false(GET(d,"exists")))note("New file. Press X to write the first line.",FADED);
        else if(IS(a,"allowMissing"))note("A file with this name already exists.",REMOVED);
        if(d&&!editableFile(d))note(IS(d,"truncated")?"Partial file from T3":"Read only",REMOVED);
        codeLines(str(d,"contents"),false);break;
    case ARCHIVE:
        if(!optionCount){note("No archived threads",FADED);break;}
        note(o->sub,EMPHASIS);note(o->label,PLAIN);gap();note("Press A to review restoring this thread.",FADED);break;
    case HISTORY:showHistory(d);break;
    case PLAN_VIEW:
        EACH(GET(d,"steps"),i,it){
            note(str(it,"status"),EMPHASIS);note(*str(it,"step")?str(it,"step"):str(it,"text"),PLAIN);gap();
        }
        break;
    case CONTEXT:case ORGANIZE:case WORK_AREA:
        note(projectName(str(a,"projectId")),EMPHASIS);note(str(a,"title"),PLAIN);gap();
        if(optionCount)note(o->label,PLAIN);
        if(p->kind==CONTEXT){
            gap();note("A selects. B goes back.",FADED);note("L and R switch tabs.",FADED);
        }
        break;
    }
}
static void organizeThread(Page *p,int code,int arg){
    json_t *a=p->args;
    const char *cmd=code==W_PIN?(IS(a,"pinned")?"unpin":"pin"):code==W_CHANGE?(IS(a,"settled")?"unsettle":"settle"):
        code==W_SNOOZE?(arg?"snooze":"unsnooze"):code==W_ARCHIVE?"archive":code==W_UNARCHIVE?"unarchive":"mark_unread";
    json_t *archived=code==W_UNARCHIVE?json_array_get(GET(p->data,"threads"),arg):NULL;
    const char *id=archived?str(archived,"id"):str(a,"threadId");
    json_t *args=json_pack("{s:s,s:s}","action",cmd,"threadId",id);
    if(code==W_SNOOZE&&arg){
        char date[48];dateLabel(date,sizeof date,time(NULL)+arg*3600,"%Y-%m-%dT%H:%M:%S.000Z");
        putString(args,"snoozedUntil",date);
    }
    confirmWrite("t3_thread_organize",args,archived?"Restore thread":options[sel].label,
         archived?str(archived,"title"):str(a,"title"),options[sel].value,true);
}
static void workspacePick(Page *p,int code,int arg,int delta){
    if(accountPage(p->kind)){accountPick(p,code,arg);return;}
    if(clientSettings(p->kind)){clientPick(p,code,arg,delta);return;}
    if(reading(p->kind)){readerPick(p,code,arg,delta);return;}
    if(code==W_READER){openReader();return;}
    if(workScreen(p)){workPick(p,code,arg,delta);return;}
    if(projectScreen(p->kind)){projectPagePick(p,code,arg,delta);return;}
    if(newPrScreen(p->kind)){prCreatePick(p,code,arg,delta);return;}
    if(editorScreen(p->kind)){editorPick(p,code,arg);return;}
    if(draftScreen(p->kind)){draftPick(p,code,arg,delta);return;}
    if(automationScreen(p->kind)){automationPagePick(p,code,arg,delta);return;}
    if(code==-2&&(p->kind==QUEUE_PAGE||p->kind==OPTIONS)){tpRead(p);return;}
    if(threadScreen(p->kind)){threadPagePick(p,code,arg,delta);return;}
    if(sourceScreen(p->kind)){sourcePagePick(p,code,arg,delta);return;}
    if(machineScreen(p->kind)){machinePagePick(p,code,arg,delta);return;}
    (void)delta;
    json_t *a=p->args;
    if(code==W_BACK){previousPage();return;}
    if(code==W_HUB){openWorkHub(a);return;}
    if(code==W_CUSTOM_TIME){openSnooze(a);return;}
    if(code==W_ARRANGE){openArrangement(a);return;}
    if(code==W_ADD||code==W_PROJECT_SETTINGS||code==W_RENAME||code==W_FORK){projectAction(p,code);return;}
    if(code==W_NEW_PR){prCreateOpen(a);return;}
    if(p->kind==ORGANIZE||p->kind==ARCHIVE){organizeThread(p,code,arg);return;}
    if(p->kind==FILES||p->kind==FILE_SEARCH){filePick(p,code,arg);return;}
    if(p->kind==FILE_TEXT){
        if(code==-1||code==E_OPEN){editorOpen(p);return;}
        setFirst(&inspector,inspector.first+(code==W_PREV?1-CHAT_VIS:CHAT_VIS-1));p->scroll=inspector.first;return;
    }
    switch(code){
    case -1:case W_FIND:
        if(!keyboard("Find project or thread",searchTerm))break;
        if(strlen(entry)<2){strcpy(status,"Enter at least two characters");break;}
        COPY(searchTerm,entry);leaveOverlay();findThreads(false);break;
    case W_WORKFLOWS:automationPageOpen(WORKFLOWS,a);break;
    case W_TASKS:automationPageOpen(SCHEDULES,a);break;
    case W_APPROVALS:threadPageOpen(APPROVALS,a);break;
    case W_SETTINGS:threadPageOpen(OPTIONS,a);break;
    case W_QUEUE:threadPageOpen(QUEUE_PAGE,a);break;
    case W_AREA:
        if(!GET(a,"sourceTree")&&!resolveCheckout(a))json_object_del(a,"cwd");
        showPage(WORK_AREA,json_incref(a));break;
    case W_TERMINAL:machinePageOpen(TERMINAL,a);break;
    case W_DEVICES:machinePageOpen(DEVICES,a);break;
    case W_BROWSE:machinePageOpen(PREVIEWS,a);break;
    case W_DIFF:sourcePageOpen(CHANGES,a);break;
    case W_BRANCH:sourcePageOpen(BRANCHES,a);break;
    case W_SEND:
        if(!GET(a,"sourceTree")&&!resolveCheckout(a))json_object_del(a,"cwd");
        startComposer(a,false);break;
    case W_NEW_OPTIONS:startComposer(a,true);break;
    case W_DICTATE:leaveOverlay();recordVoice();break;
    case W_STOP:confirmWrite("t3_thread_interrupt",json_pack("{s:s}","threadId",thread),"Stop run",title,"",true);break;
    case W_NEW:{
        int j=NUM(a,"project");
        if(j>=nproj){strcpy(status,"Load the project first");return;}
        leaveOverlay();chooseTab(PROJECT_TAB);newThread(j);break;
    }
    case W_ARCHIVE:fetchPage(ARCHIVE,"orchestration.getArchivedShellSnapshot",json_object());break;
    case W_ORGANIZE:showPage(ORGANIZE,json_incref(a));break;
    case W_FILES:
        if(resolveCheckout(a))fetchPage(FILES,"projects.listEntries",json_pack("{s:s}","cwd",str(a,"cwd")));
        break;
    case W_PR:case W_ISSUES:{
        json_t *filter=json_pack("{s:s,s:s,s:s,s:i}","state","open","involvement","all","projectId",str(a,"projectId"),"limit",12);
        leaveOverlay();chooseTab(code==W_PR?PR_TAB:ISSUE_TAB);applyFilter(filter);json_decref(filter);break;
    }
    case W_HISTORY:threadHistory();break;
    case W_EARLIER:fetchPage(HISTORY,"history",json_pack("{s:s,s:s}","threadId",thread,"cursor",str(p->data,"nextCursor")));break;
    case W_PLAN:showPage(PLAN_VIEW,NULL);currentPage()->data=json_incref(runPlan);renderPage();break;
    }
}
static void workspaceSaved(const Remote *r){
    int parent=depth>1?stack[depth-2].kind:-1;
    if(accountPage(parent)){accountSaved(r);return;}
    if(reading(parent)){readerSaved(r);return;}
    if(depth>1&&workScreen(&stack[depth-2])){workSaved(r);return;}
    if(newPrScreen(parent)){prCreateSaved(r);return;}
    if(projectScreen(parent)){projectPageSaved(r);return;}
    if(editorScreen(parent)&&!parentKind(FLOW_DOCUMENT)){editorSaved();return;}
    if(draftScreen(parent)){draftSaved(r);return;}
    if(automationScreen(parent)||parentKind(FLOW_DOCUMENT)){automationPageSaved(r);return;}
    if(machineScreen(parent)){machinePageSaved(r);return;}
    if(threadScreen(parent)){threadPageSaved(r);return;}
    if(sourceScreen(parent)){sourcePageSaved(r);return;}
    bool interrupt=!strcmp(r->tag,"t3_thread_interrupt");
    leaveOverlay();inboxFetched=0;
    if(interrupt)latest();else refresh();
    strcpy(status,"Saved");
}
