/* Usage lives on the existing Effect RPC connection. Keep only the data that
   is drawn. In particular, never persist a config snapshot or account details. */
#include <time.h>
enum { COST, TOKENS, LIMITS };
enum { INPUT, OUTPUT, READ_CACHE, WRITE_CACHE, CATEGORIES };
enum { MAX_MODELS=64, MAX_PERIODS=90, MAX_PROVIDERS=48, MAX_WINDOWS=24 };
static const int ranges[]={1,7,30,90};
static const char *rangeName[]={"24h","7d","30d","90d"};
static const char *metricName[]={"Cost","Tokens","Limits"};
static int metric,period=1,selectedModel,provider,limitPage,bar=-1,usageReturn;
static bool usedMode,resetTime;
typedef struct {
    double cost,tokens,parts[2][CATEGORIES];
    bool noMix,unpriced;
} Amount;
typedef struct {
    char name[68];
    Amount total,series[MAX_PERIODS];
} Model;
typedef struct {
    Model models[MAX_MODELS+1]; /* 0 is all models. */
    int count,n,period,order[MAX_MODELS+1];
    bool ready,partial,refreshing;
    time_t start;
    u64 fetched;
} Usage;
static Usage usage;
typedef struct { char label[80]; double used; time_t resets; } Window;
typedef struct {
    char name[68];
    int count;
    Window windows[MAX_WINDOWS];
    bool needsAccess,failed,zeroCap,partial;
} Provider;
typedef struct {
    Provider accounts[MAX_PROVIDERS];
    int count;
    bool ready,partial;
    u64 fetched;
} Quotas;
static Quotas quotas;
static char reportError[80],limitsError[80];
static bool reportDirty;
static int modelPosition(void){
    for(int i=1;i<=usage.count;i++)if(usage.order[i]==selectedModel)return i;
    return 0;
}
static double valueOf(const Amount *a){return metric==COST?a->cost:a->tokens;}
static void rankModels(void){
    for(int i=1;i<=usage.count;i++){
        int j=i;
        while(j>1&&valueOf(&usage.models[usage.order[j-1]].total)<valueOf(&usage.models[i].total)){
            usage.order[j]=usage.order[j-1];j--;
        }
        usage.order[j]=i;
    }
}
static void addAmount(Amount *a,const Amount *b){
    a->cost+=b->cost;a->tokens+=b->tokens;
    a->unpriced|=b->unpriced;a->noMix|=b->noMix;
    for(int i=0;i<CATEGORIES;i++){
        a->parts[COST][i]+=b->parts[COST][i];
        a->parts[TOKENS][i]+=b->parts[TOKENS][i];
    }
}
static Amount bucketAmount(json_t *b){
    json_t *t=GET(b,"totals"),*c=GET(b,"categoryCostUsd");
    Amount a={.cost=json_number_value(GET(b,"costUsd")),
              .unpriced=json_number_value(GET(b,"unpricedRecords"))>0,
              .noMix=!json_is_object(c)&&json_number_value(GET(b,"costUsd"))>0};
    static const char *tk[]={"uncachedInputTokens","outputTokens","cachedInputTokens","cacheCreationTokens"};
    static const char *ck[]={"input","output","cacheRead","cacheWrite"};
    for(int i=0;i<CATEGORIES;i++){
        a.parts[COST][i]=json_number_value(GET(c,ck[i]));
        a.parts[TOKENS][i]=json_number_value(GET(t,tk[i]));
        a.tokens+=a.parts[TOKENS][i]; /* reasoning is already part of output */
    }
    return a;
}
/* T3 timestamps and chart boundaries are UTC. Compute calendar days without
   timegm (absent on older devkitARM) or the simulator's local DST offset. */
static time_t stamp(const char *s){
    int y=0,m=0,d=0,h=0,minute=0,sec=0;
    int fields=sscanf(s,"%4d-%2d-%2dT%2d:%2d:%2d",&y,&m,&d,&h,&minute,&sec);
    if((fields!=3&&fields!=6)||y<1970||y>2200||m<1||m>12||d<1||d>31)return 0;
    static const int before[]={0,31,59,90,120,151,181,212,243,273,304,334};
    int a=y-1;
    int leapDays=(a/4-a/100+a/400)-(1969/4-1969/100+1969/400);
    int day=(y-1970)*365+leapDays+before[m-1]+d-1+(m>2&&y%4==0&&(y%100!=0||y%400==0));
    return (time_t)day*86400+h*3600+minute*60+sec;
}
static void dateLabel(char *out,size_t cap,time_t t,const char *pattern){
    struct tm *u=gmtime(&t);
    if(!u||!strftime(out,cap,pattern,u))copy(out,cap,"-");
}
static time_t barTime(int i){return usage.start+(time_t)i*(usage.period?86400:3600);}
static bool readUsage(json_t *v,int range,time_t start){
    if(!json_is_array(GET(v,"buckets")))return false;
    char previous[sizeof usage.models[0].name];COPY(previous,usage.models[selectedModel].name);
    memset(&usage,0,sizeof usage);
    usage.n=range?ranges[range]:24;usage.start=start;usage.period=range;
    COPY(usage.models[0].name,"All models");
    usage.partial=json_array_size(GET(v,"accessRequests"))>0;
    size_t i;json_t *b;
    json_array_foreach(GET(v,"sources"),i,b){
        usage.refreshing|=json_is_true(GET(b,"refreshing"));
        usage.partial|=!strcmp(str(b,"status"),"failed")||!strcmp(str(b,"status"),"partial");
    }
    json_array_foreach(GET(v,"buckets"),i,b){
        time_t t=stamp(str(b,range?"day":"hourStart"));
        int step=range?86400:3600;
        if(t<start||t>=start+usage.n*step){usage.partial=true;continue;}
        int slot=(int)((t-start)/step);
        Amount a=bucketAmount(b);
        addAmount(&usage.models[0].total,&a);
        addAmount(&usage.models[0].series[slot],&a);
        char name[68];COPY(name,*str(b,"model")?str(b,"model"):"Unknown model");
        int j=1;while(j<=usage.count&&strcmp(name,usage.models[j].name))j++;
        if(j>MAX_MODELS)continue; /* always counted in the total */
        if(j>usage.count){usage.count++;COPY(usage.models[j].name,name);}
        addAmount(&usage.models[j].total,&a);addAmount(&usage.models[j].series[slot],&a);
    }
    selectedModel=0;
    for(int j=1;j<=usage.count;j++)if(!strcmp(usage.models[j].name,previous))selectedModel=j;
    rankModels();
    usage.ready=true;usage.fetched=osGetTime();
    return true;
}
static void addProvider(const char *name,json_t *limits){
    if(!limits)return;
    json_t *windows=GET(limits,"windows");
    bool access=json_is_true(GET(limits,"needsUsageAccess"));
    bool failed=!strcmp(str(GET(limits,"unavailable"),"reason"),"probeFailed");
    bool zero=json_is_true(GET(limits,"zeroSpendCap"));
    if(!json_array_size(windows)&&!access&&!failed&&!zero)return;
    if(quotas.count==MAX_PROVIDERS){quotas.partial=true;return;}
    Provider *p=&quotas.accounts[quotas.count++];
    COPY(p->name,*name?name:"Provider");p->failed=failed;p->needsAccess=access;p->zeroCap=zero;
    int duplicate=1;
    for(int i=0;i<quotas.count-1;i++){
        if(!strcmp(quotas.accounts[i].name,p->name)){
            duplicate++;snprintf(p->name,sizeof p->name,"%.50s (%d)",name,duplicate);
        }
    }
    size_t i;json_t *w;
    json_array_foreach(windows,i,w){
        if(p->count==MAX_WINDOWS){p->partial=true;break;}
        if(!json_is_number(GET(w,"usedPercent")))continue;
        Window *a=&p->windows[p->count++];
        COPY(a->label,*str(w,"label")?str(w,"label"):str(w,"kind"));
        a->used=fmin(100,fmax(0,json_number_value(GET(w,"usedPercent"))));
        a->resets=stamp(str(w,"resetsAt"));
    }
}
static bool readLimits(json_t *config){
    if(!json_is_array(GET(config,"providers"))&&!json_is_array(GET(config,"usageLimitSources")))return false;
    char previous[68];COPY(previous,quotas.accounts[provider].name);
    memset(&quotas,0,sizeof quotas);
    size_t i,j;json_t *p,*a;
    json_array_foreach(GET(config,"providers"),i,p){
        if(json_is_false(GET(p,"enabled")))continue;
        addProvider(*str(p,"displayName")?str(p,"displayName"):str(p,"driver"),GET(p,"usageLimits"));
    }
    json_array_foreach(GET(config,"usageLimitSources"),i,p){
        quotas.partial|=*str(p,"error")||json_array_size(GET(p,"unreadProviders"));
        json_array_foreach(GET(p,"accounts"),j,a){
            char label[96];snprintf(label,sizeof label,"%.42s / %.40s",str(p,"label"),str(a,"driver"));
            addProvider(label,GET(a,"usageLimits"));
        }
        json_array_foreach(GET(p,"quotaAccounts"),j,a)addProvider(str(a,"label"),a);
    }
    provider=0;
    for(int k=0;k<quotas.count;k++)if(!strcmp(quotas.accounts[k].name,previous))provider=k;
    if(limitPage*3>=quotas.accounts[provider].count)limitPage=0;
    quotas.ready=true;quotas.fetched=osGetTime();
    return true;
}

/* Each in-flight request has its own id. Never apply a late response to the
   newly chosen range, nor treat its Exit as the end of the chat stream. */
enum { IDLE, SUMMARY, SNAPSHOT, REFRESH_LIMITS };
static struct {
    int kind,range,next;
    char id[16];
    time_t start;
    u64 deadline,due;
    bool force,refreshAfter;
} query;
static unsigned serial=1;
static bool busy(void){return query.kind||query.next;}
static bool hasReport(void){return metric==LIMITS?quotas.ready:usage.ready&&usage.period==period;}
static const char *usageError(void){return metric==LIMITS?limitsError:reportError;}
static void stopQuery(void){
    if(ws&&query.kind){
        char b[96];snprintf(b,sizeof b,"{\"_tag\":\"Interrupt\",\"requestId\":\"%s\"}",query.id);
        enqueue(b);
    }
    memset(&query,0,sizeof query);
}
static void failQuery(const char *error){
    if(query.kind==SUMMARY||query.next==SUMMARY)COPY(reportError,error);
    else COPY(limitsError,error);
    stopQuery();reportDirty=true;
}
static void resetUsage(void){
    stopQuery();reportError[0]=limitsError[0]=0;
    memset(&usage,0,sizeof usage);memset(&quotas,0,sizeof quotas);
    provider=limitPage=selectedModel=metric=usageReturn=0;bar=-1;usedMode=resetTime=false;
}
static void requestUsage(bool force){
    if(!force&&busy()&&query.range==period&&
        ((metric==LIMITS)==(query.kind!=SUMMARY&&query.next!=SUMMARY)))return;
    stopQuery();
    u64 now=osGetTime(),fetched=metric==LIMITS?quotas.fetched:usage.fetched;
    if(!force&&hasReport()&&now<fetched+(metric==LIMITS?180000:60000))return;
    if(metric==LIMITS)limitsError[0]=0;else reportError[0]=0;
    query.next=metric!=LIMITS?SUMMARY:quotas.ready?REFRESH_LIMITS:SNAPSHOT;
    query.force=force;query.refreshAfter=metric==LIMITS&&!quotas.ready;
    query.range=period;query.due=now+100;
    if(!liveKeys[current][0])failQuery("Add live.cfg to use this view");
}
static void sendQuery(void){
    query.kind=query.next;query.next=IDLE;
    snprintf(query.id,sizeof query.id,"%u",++serial);
    query.deadline=osGetTime()+30000;
    char payload[512],req[768];const char *tag;
    if(query.kind==SUMMARY){
        time_t until=time(NULL);
        until-=until%60;
        int range=query.range;
        query.start=range?until-until%86400-(ranges[range]-1)*86400:until-86400;
        char from[32],to[32],hours[144]="";
        dateLabel(from,sizeof from,query.start,"%Y-%m-%dT%H:%M:00.000Z");
        dateLabel(to,sizeof to,until,"%Y-%m-%dT%H:%M:00.000Z");
        if(!range)snprintf(hours,sizeof hours,",\"sinceTime\":\"%s\",\"untilTime\":\"%s\"",from,to);
        snprintf(payload,sizeof payload,"{\"sinceDay\":\"%.10s\",\"untilDay\":\"%.10s\",\"resolution\":\"%s\","
            "\"timeZone\":\"UTC\",\"maxStaleMs\":%d,\"awaitRefresh\":true%s}",from,to,range?"day":"hour",
            query.force?0:60000,hours);
        tag="server.getUsageSummary";
    }else if(query.kind==REFRESH_LIMITS){
        snprintf(payload,sizeof payload,"{\"limitsOnly\":true,\"fresh\":%s}",query.force?"true":"false");
        tag="server.refreshProviders";
    }else{
        strcpy(payload,"{\"omitKeybindings\":true,\"usageLimitSources\":true,\"workspaceSnapshotsOnDemand\":true,"
                       "\"providerCatalogsOnDemand\":true,\"providerCatalogDigests\":true,\"modelCapabilityProfiles\":true}");
        tag="subscribeServerConfig";
    }
    snprintf(req,sizeof req,"{\"_tag\":\"Request\",\"id\":\"%s\",\"tag\":\"%s\",\"payload\":%s,\"headers\":[]}",query.id,tag,payload);
    enqueue(req);
}
static void receiveUsage(json_t *root){
    if(!query.kind||strcmp(query.id,str(root,"requestId")))return;
    if(query.kind==SNAPSHOT&&!strcmp(str(root,"_tag"),"Chunk")){
        char msg[96];
        snprintf(msg,sizeof msg,"{\"_tag\":\"Ack\",\"requestId\":\"%s\"}",query.id);enqueue(msg);
        size_t i;json_t *part;
        json_array_foreach(GET(root,"values"),i,part){
            if(!readLimits(GET(part,"config")))continue;
            snprintf(msg,sizeof msg,"{\"_tag\":\"Interrupt\",\"requestId\":\"%s\"}",query.id);enqueue(msg);
            query.kind=IDLE;
            if(query.refreshAfter){query.next=REFRESH_LIMITS;query.refreshAfter=false;}
            reportDirty=true;return;
        }
    }else if(!strcmp(str(root,"_tag"),"Exit")){
        json_t *exit=GET(root,"exit");
        if(strcmp(str(exit,"_tag"),"Success")){
            failQuery(query.kind==SUMMARY?"Usage unavailable. Check diagnostics:read":"Limits unavailable. Y retries");
        }else if(query.kind==REFRESH_LIMITS){
            query.kind=IDLE;query.next=SNAPSHOT;
        }else if(query.kind==SUMMARY&&readUsage(GET(exit,"value"),query.range,query.start)){
            query.kind=IDLE;reportDirty=true;
        }else failQuery("Unexpected response. Y retries");
    }
}
static bool serviceUsage(void){
    if(query.next&&osGetTime()>=query.due){
        if(!ws&&!openSocket(*thread!=0)){
            closeSocket();failQuery("Can't reach T3. Y retries");
        }else sendQuery();
    }
    if(query.kind&&osGetTime()>query.deadline)failQuery("Request timed out. Y retries");
    bool dirty=reportDirty;reportDirty=false;
    return dirty;
}
