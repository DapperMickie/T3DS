#include <time.h>
enum {PROJECT_TAB,STATUS_TAB,USAGE_TAB};
static int tab,tabSel[3],tabY[3],period=1;
static const int days[]={1,7,30,90};
static const char *sections[]={"Active","Working","Snoozed","Settled"};
static bool folded[]={false,false,true,true};
typedef struct { Thr th; char pid[96]; int group; } Inbox;
static Inbox inbox[100];
static int total,cursor,nextPage=-1;
static char stats[100][88];
static int statCount;
static void fetchInbox(int start){
    json_t *r=rpc("t3_thread_list",json_pack("{s:b,s:i,s:i}","allProjects",1,"limit",100,"cursor",start));
    if(!r)return;
    total=0;cursor=start;
    nextPage=json_is_integer(GET(r,"nextCursor"))?json_integer_value(GET(r,"nextCursor")):-1;
    size_t i;json_t *item;
    json_array_foreach(GET(r,"threads"),i,item){
        if(total==100)break;
        Inbox *a=&inbox[total++];
        COPY(a->pid,str(item,"projectId"));
        COPY(a->th.id,str(item,"threadId"));COPY(a->th.title,str(item,"title"));
        COPY(a->th.status,str(item,"status"));
        a->th.waiting=json_is_true(GET(item,"waitingForInput"));
        a->th.settled=json_is_true(GET(item,"settled"));
        a->group=json_is_true(GET(item,"snoozed"))?2:a->th.settled?3:
          working(a->th.status)&&!a->th.waiting&&!json_is_true(GET(item,"pinned"))?1:0;
    }
    json_decref(r);
}
static const char *projectName(const char *id){
    for(int p=0;p<nproj;p++)if(!strcmp(projs[p].id,id))return projs[p].title;
    return "Other project";
}
static void fetchUsage(void){
    statCount=0;status[0]=0;
    if(!liveKeys[current][0]){strcpy(status,"Usage needs live.cfg");return;}
    time_t now=time(NULL),start=now-(days[period]-1)*86400;
    char from[16],to[16],req[384];
    strftime(from,sizeof from,"%Y-%m-%d",gmtime(&start));
    strftime(to,sizeof to,"%Y-%m-%d",gmtime(&now));
    bool temp=!ws;
    if(temp&&!openSocket(false)){disconnectLive();strcpy(status,"Usage connection failed");return;}
    snprintf(req,sizeof req,"{\"_tag\":\"Request\",\"id\":\"2\",\"tag\":\"server.getUsageSummary\",\"headers\":[],\"payload\":{\"sinceDay\":\"%s\",\"untilDay\":\"%s\",\"timeZone\":\"UTC\",\"maxStaleMs\":60000}}",from,to);
    enqueue(req);
    u64 deadline=osGetTime()+20000;
    while(!usageExit && !broken && osGetTime()<deadline){
        ts3ds_poll(node);
        if(wslay_event_send(ws)||wslay_event_recv(ws))break;
        svcSleepThread(3000000);
    }
    if(temp)disconnectLive();
    json_t *v=GET(usageExit,"value");
    if(!v)strcpy(status,usageExit?"Usage needs diagnostics:read":"Usage timed out. Retry with Y");
    else{
        double input=0,output=0,cache=0,cost=0,missing=0;
        struct {char name[56];double tokens,cost;} models[80]={0};
        int n=0; size_t i;json_t *b;
        json_array_foreach(GET(v,"buckets"),i,b){
            json_t *t=GET(b,"totals");
            double x=json_number_value(GET(t,"uncachedInputTokens"))+json_number_value(GET(t,"cacheCreationTokens"));
            double y=json_number_value(GET(t,"outputTokens")),z=json_number_value(GET(t,"cachedInputTokens"));
            double price=json_number_value(GET(b,"costUsd"));
            input+=x;output+=y;cache+=z;cost+=price;missing+=json_number_value(GET(b,"unpricedRecords"));
            char name[56];COPY(name,str(b,"model"));int j=0;
            while(j<n&&strcmp(name,models[j].name))j++;
            if(j==80)continue;
            if(j==n){COPY(models[j].name,name);n++;}
            models[j].tokens+=x+y+z;models[j].cost+=price;
        }
        snprintf(stats[statCount++],88,"%.0f tokens    ~ $%.2f",input+output+cache,cost);
        snprintf(stats[statCount++],88,"Input %.0f   Output %.0f",input,output);
        snprintf(stats[statCount++],88,"Cache reads %.0f   /   UTC",cache);
        if(missing)snprintf(stats[statCount++],88,"%.0f records without pricing",missing);
        for(int j=0;j<n;j++)snprintf(stats[statCount++],88,"%.22s   %.2fM   $%.2f",models[j].name,models[j].tokens/1e6,models[j].cost);
    }
    json_decref(usageExit);usageExit=NULL;
}
