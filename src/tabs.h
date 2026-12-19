#include <time.h>
enum {PROJECT_TAB,STATUS_TAB,USAGE_TAB,PR_TAB,ISSUE_TAB,TAB_COUNT};
static const char *tabName[]={"Projects","Threads","Usage","PRs","Issues"};
static const int tabX[]={3,62,121,168,204,251};
static int tab,tabSel[TAB_COUNT],tabY[TAB_COUNT],firstTab,homeTab;
static bool trackerOpen(void){return tab>=PR_TAB&&view!=OVERLAY;}
static u64 inboxFetched;
static bool usageOpen(void){return tab==USAGE_TAB&&view!=OVERLAY;}
static int listStart(void){
    if(usageOpen())return metric==LIMITS?84:124;
    if(view==OVERLAY)return panel==HOME?75:78;
    if(trackerOpen())return 79;
    return 42;
}
static const char *sections[]={"Active","Working","Snoozed","Settled"};
static bool folded[]={false,false,true,true};
typedef struct { Thr th; char pid[96]; int group; } Inbox;
/* The live shell covers every section. Only materialize the rows the
   reader has revealed. Legacy hosts still serve a page of 100 at a time. */
enum { INITIAL_GROUP=6, INBOX_PAGE=100 };
static Inbox firstInbox[INBOX_PAGE],*inbox=firstInbox;
static int inboxSize=INBOX_PAGE,groupCount[4],groupLimit[4]={INITIAL_GROUP,INITIAL_GROUP,INITIAL_GROUP,INITIAL_GROUP};
static bool sectionPages;
static bool liveInbox(const char *focus);
static void resetInbox(void){
    if(inbox!=firstInbox)free(inbox);
    inbox=firstInbox;inboxSize=INBOX_PAGE;sectionPages=false;
    for(int i=0;i<4;i++){groupCount[i]=0;groupLimit[i]=INITIAL_GROUP;}
}
static struct { Inbox item; char snippet[248]; } matches[40];
static int matchCount;
static char searchTerm[128];
static int total,cursor,nextPage=-1;

static int threadGroup(const Thr *t){
    return t->snoozed?2:t->settled?3:working(t->status)&&!t->waiting&&!t->pinned?1:0;
}
static void inboxItem(json_t *item){
    Inbox *a=&inbox[total++];
    COPY(a->pid,str(item,"projectId"));readThread(&a->th,item);
    a->group=threadGroup(&a->th);
}
static void fetchInbox(int start){
    json_t *r=rpc("t3_thread_list",json_pack("{s:b,s:i,s:i}","allProjects",1,"limit",100,"cursor",start));
    if(!r)return;
    if(liveInbox(NULL)){json_decref(r);return;}
    sectionPages=false;memset(groupCount,0,sizeof groupCount);
    total=0;cursor=start;inboxFetched=osGetTime();
    nextPage=json_is_integer(GET(r,"nextCursor"))?json_integer_value(GET(r,"nextCursor")):-1;
    size_t i;json_t *item;
    json_array_foreach(GET(r,"threads"),i,item){
        if(total==100)break;
        inboxItem(item);
        groupCount[inbox[total-1].group]++;
    }
    json_decref(r);
}
static const char *projectName(const char *id){
    for(int p=0;p<nproj;p++)if(!strcmp(projs[p].id,id))return projs[p].title;
    return "Other project";
}
