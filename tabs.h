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
static Inbox inbox[100];
static struct { Inbox item; char snippet[248]; } matches[40];
static int matchCount;
static char searchTerm[128];
static int total,cursor,nextPage=-1;

static void fetchInbox(int start){
    json_t *r=rpc("t3_thread_list",json_pack("{s:b,s:i,s:i}","allProjects",1,"limit",100,"cursor",start));
    if(!r)return;
    total=0;cursor=start;inboxFetched=osGetTime();
    nextPage=json_is_integer(GET(r,"nextCursor"))?json_integer_value(GET(r,"nextCursor")):-1;
    size_t i;json_t *item;
    json_array_foreach(GET(r,"threads"),i,item){
        if(total==100)break;
        Inbox *a=&inbox[total++];
        COPY(a->pid,str(item,"projectId"));
        readThread(&a->th,item);
        a->group=json_is_true(GET(item,"snoozed"))?2:a->th.settled?3:
          working(a->th.status)&&!a->th.waiting&&!json_is_true(GET(item,"pinned"))?1:0;
    }
    json_decref(r);
}
static const char *projectName(const char *id){
    for(int p=0;p<nproj;p++)if(!strcmp(projs[p].id,id))return projs[p].title;
    return "Other project";
}
