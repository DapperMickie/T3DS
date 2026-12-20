/* Offline transport for the desktop shell. Feed the same JSON parser, never
   open a socket, read an SD profile or execute a tool on a real machine. */
#include <assert.h>
#include <time.h>
static time_t stamp(const char *s);
static void *ws;
static json_t *pending, *sampleThreads, *sampleProjects;
static int simAcks;
static char transcript[2049]="Kun je dit voor mij testen?";
static bool dictate(void){return true;}
static int simSent,simStops,simCreated,simRan,simSummaries;
static bool simOffline,simSlow,simEmpty,simBad,simNoPrice;
static void simData(void){
    const char *names[]={"Atlas","T3DS","Field Notes","Weather Station","Dotfiles","Photo Library","Garden"};
    const char *titles[]={"Polish the mobile sidebar","Chart hourly temperatures","Switch to native audio",
        "Add keyboard shortcuts","Review the release notes","Fix the reconnect delay","Explore a new color palette",
        "Cache the forecast","Render a map offline","Sync bookmarks","Sort the gallery by date","Retry the upload"};
    const int projects[]={0,3,1,0,0,1,0,3,0,2,5,0};
    const char *states[]={"running","running","waiting","completed","completed","failed",
                          "idle","completed","completed","completed","idle","completed"};
    sampleProjects=json_array();sampleThreads=json_array();
    for(unsigned i=0;i<sizeof names/sizeof *names;i++){
        char id[16];snprintf(id,sizeof id,"p%u",i);
        json_array_append_new(sampleProjects,json_pack("{s:s,s:s,s:s}","id",id,"title",names[i],"workspaceRoot","/sample/atlas"));
    }
    for(unsigned i=0;i<sizeof titles/sizeof *titles;i++){
        char id[16],pid[16];snprintf(id,sizeof id,"t%u",i);snprintf(pid,sizeof pid,"p%d",projects[i]);
        json_array_append_new(sampleThreads,json_pack("{s:s,s:s,s:s,s:s,s:b,s:b,s:b,s:s,s:i}",
            "threadId",id,"projectId",pid,"title",titles[i],"status",states[i],
            "waitingForInput",i==2,"settled",i==4||i>=7,"snoozed",i==6,
            "model",i%2?"claude-sonnet":"gpt-5.5","itemCount",6+(int)i));
    }
}
static json_t *simThread(const char *id){
    size_t i;json_t *it;
    json_array_foreach(sampleThreads,i,it)if(!strcmp(str(it,"threadId"),id))return it;
    return NULL;
}
static void simReplyEvent(const char *id,const char *body,int index);
static void simAppend(const char *id,const char *body){
    json_t *it=simThread(id);
    if(!it)return;
    if(!GET(it,"replies"))json_object_set_new(it,"replies",json_array());
    json_array_append_new(GET(it,"replies"),json_string(body));
    simReplyEvent(id,body,(int)json_array_size(GET(it,"replies"))-1);
}
#include "work-fixtures.h"
#include "project-fixtures.h"
#include "thread-fixtures.h"
#include "source-fixtures.h"
static json_t *rpc(const char *tool,json_t *args){
    status[0]=0;
    json_t *r=NULL;
    if(simOffline)strcpy(status,"Connection failed. Y retries");
    else if(!tool){
        json_t *tools=json_array();
        const char *names[]={"t3_thread_read","t3_thread_launch","t3_thread_list","t3_thread_send",
                             "t3_thread_interrupt","t3_project_list","t3_thread_organize"};
        for(unsigned i=0;i<sizeof names/sizeof *names;i++)
            json_array_append_new(tools,json_pack("{s:s,s:s,s:{s:s,s:{s:{s:s}}}}","name",names[i],
                "description",i?"Work with the selected environment.":"Read recent messages in a thread.",
                "inputSchema","type","object","properties","threadId","type","string"));
        r=json_pack("{s:o}","tools",tools);
    }else if((r=simWorkReply(tool,args))||(r=simProjectReply(tool,args))||(r=simThreadReply(tool,args))||(r=simSourceReply(tool,args))){
        /* Routed to the same simulated services as the WebSocket. */
    }else if(!strcmp(tool,"t3_project_list")){
        r=json_pack("{s:O}","projects",sampleProjects);
    }else if(!strcmp(tool,"t3_thread_search")){
        json_t *v=json_array(),*it;size_t i;
        json_array_foreach(sampleThreads,i,it)
            if(strcasestr(str(it,"title"),str(args,"query")))json_array_append(v,it);
        r=json_pack("{s:o}","matches",v);
    }else if(!strcmp(tool,"t3_thread_list")){
        int n=(int)json_integer_value(GET(args,"limit")),off=(int)json_integer_value(GET(args,"cursor"));
        const char *pid=str(args,"projectId");size_t i;json_t *it,*v=json_array();
        r=json_pack("{s:o}","threads",v);
        json_array_foreach(sampleThreads,i,it){
            if(*pid&&strcmp(pid,str(it,"projectId")))continue;
            if(off-->0)continue;
            if((int)json_array_size(v)>=n){
                json_object_set_new(r,"nextCursor",json_integer(json_integer_value(GET(args,"cursor"))+n));break;
            }
            json_array_append(v,it);
        }
    }else if(!strcmp(tool,"t3_thread_launch")){
        char id[24];snprintf(id,sizeof id,"new-%d",++simCreated);
        json_array_insert_new(sampleThreads,0,json_pack("{s:s,s:s,s:s,s:s}","threadId",id,
            "projectId",str(args,"projectId"),"title",str(args,"title"),"status","queued"));
        simAppend(id,str(args,"message"));
        r=json_pack("{s:s}","threadId",id);
    }else{
        if(!strcmp(tool,"t3_thread_send")||!strcmp(tool,"t3_thread_send_attachments")){
            simSent++;simAppend(str(args,"threadId"),str(args,"message"));
        }else if(!strcmp(tool,"t3_thread_interrupt")){
            simStops++;json_t *it=simThread(str(args,"threadId"));
            if(it)json_object_set_new(it,"status",json_string("interrupted"));
            simReplyEvent(str(args,"threadId"),NULL,0);
        }
        else simRan++;
        r=json_pack("{s:b}","ok",1);
    }
    json_decref(args);return r;
}
static json_t *simProjection(void){
    json_t *v=json_array();
    const char *sample[]={"Can we make the sidebar easier to use with a controller?",
        "Yes. L and R can switch tabs, leaving the D-pad free to move through threads.",
        "Keep my place when I come back, too.",
        "I’ll keep each list’s selection and scroll position. Your conversation will stay open while you check usage."};
    json_t *it=simThread(thread);
    int n=4;
    if(strncmp(thread,"t0",3)){
        n=!strncmp(thread,"new-",4)?0:2;
        sample[0]=*title?title:"Open the project";
        if(!strcmp(thread,"t1"))sample[1]="The forecast is grouped by hour. Next, I’ll check how the chart handles missing readings.";
        else if(!strcmp(thread,"t2"))sample[1]="The native audio controls are ready. Can I run the layout tests? I also need your choice of default layout.";
        else if(!strcmp(thread,"t3"))sample[1]="Press ZL to search and ZR for dictation. The same actions are available from the touchscreen.";
        else sample[1]="This is an offline sample conversation. Try a reply, or open Usage with the shoulder buttons.";
    }
    for(int i=0;i<n;i++){
        char id[24];snprintf(id,sizeof id,"item-%d",i);
        json_array_append_new(v,json_pack("{s:s,s:s,s:s}","type",i%2?"assistant_message":"user_message","id",id,"text",sample[i]));
    }
    size_t j;json_t *reply;
    json_array_foreach(GET(it,"replies"),j,reply){
        char id[32];snprintf(id,sizeof id,"reply-%u",(unsigned)j);
        json_array_append_new(v,json_pack("{s:s,s:s,s:s}","type","user_message","id",id,"text",json_string_value(reply)));
    }
    json_array_append_new(v,json_pack("{s:s,s:s,s:s,s:s}","type","assistant_message","id","quiet",
                                        "phase","commentary","text","Hidden progress"));
    if(json_is_true(GET(it,"sampleTool")))
        json_array_append_new(v,json_pack("{s:s,s:s,s:s,s:s}","id","demo-tool","type","command_execution",
                                          "status","running","input","Get-Content bindings.ts"));
    if(*str(it,"sampleAnswer"))
        json_array_append_new(v,json_pack("{s:s,s:s,s:s,s:b}","type","assistant_message","id","pc-answer",
                                          "text",str(it,"sampleAnswer"),"streaming",json_is_true(GET(it,"sampleWriting"))));
    json_t *out=json_pack("{s:{s:{s:s,s:n},s:o}}","projection","thread","status",*str(it,"status")?str(it,"status"):"running","worktreePath","turnItems",v);
    if(!strcmp(thread,"t2")){
        json_t *args=json_pack("{s:s}","threadId",thread);
        json_t *projection=simThreadReply("orchestration.getThreadProjection",args);
        json_object_set(GET(out,"projection"),"runtimeRequests",GET(projection,"runtimeRequests"));
        json_decref(projection);json_decref(args);
    }
    return out;
}
static void closeSocket(void){
    ws=NULL;json_decref(pending);pending=NULL;
}
static bool openSocket(bool subscribe){
    if(simOffline)return false;
    broken=false;messages=json_object();pingAt=osGetTime()+15000;
    pending=json_array();ws=pending;
    if(subscribe)subscribeThread(true);
    return true;
}
static void enqueue(const char *text){
    json_t *req=json_loads(text,0,NULL);assert(req);
    if(!strcmp(str(req,"_tag"),"Request"))json_array_append(pending,req);
    if(!strcmp(str(req,"_tag"),"Ack"))simAcks++;
    if(!strcmp(str(req,"_tag"),"Ping")&&!simSlow&&!simOffline){
        json_t *pong=json_pack("{s:s}","_tag","Pong");
        receiveMessage(pong);json_decref(pong);
    }
    json_decref(req);
}
static json_t *simUsage(json_t *args){
    simSummaries++;
    bool hourly=!strcmp(str(args,"resolution"),"hour");
    const char *models[]={"GPT-5.5","Claude Sonnet","GPT-5 mini","Claude Opus"};
    json_t *b=json_array();
    time_t start=stamp(str(args,hourly?"sinceTime":"sinceDay"));
    assert(start);
    for(int i=0;!simEmpty && i<(hourly?24:90);i++){
        time_t t=start+i*(hourly?3600:86400);char day[24],hour[40];
        strftime(day,sizeof day,"%Y-%m-%d",gmtime(&t));
        strftime(hour,sizeof hour,"%Y-%m-%dT%H:%M:00.000Z",gmtime(&t));
        if(strcmp(day,str(args,"untilDay"))>0)break;
        for(int j=0;j<4;j++){
            int q=((i*43+i*i*17+12+j*23)%97+12)*(4-j);
            int x=q*173,y=q*(27+(i+j)%3*15),read=q*(412+(i+j)%5*90),write=q*21;
            double mult=(j+1)*0.000002;
            json_t *v=json_pack("{s:s,s:s,s:{s:i,s:i,s:i,s:i,s:i},s:f,s:i,s:i}",
                "day",day,"model",models[j],"totals","uncachedInputTokens",x,"cachedInputTokens",read,
                "cacheCreationTokens",write,"outputTokens",y,"reasoningTokens",q*7,
                "costUsd",simNoPrice?0.0:(x+read*.1+write*1.25+y*5)*mult,"unpricedRecords",simNoPrice?1:0,"records",1);
            if(!simNoPrice)json_object_set_new(v,"categoryCostUsd",json_pack("{s:f,s:f,s:f,s:f}",
                "input",x*mult,"cacheRead",read*.1*mult,"cacheWrite",write*1.25*mult,"output",y*5*mult));
            if(hourly)json_object_set_new(v,"hourStart",json_string(hour));
            json_array_append_new(b,v);
        }
    }
    return json_pack("{s:o,s:i}","buckets",b,"contractVersion",6);
}
static json_t *simConfig(void){
    json_t *ps=json_array();
    const char *names[]={"Codex","Claude Code","Antigravity","Remote agent"};
    const char *labels[]={"Session","Weekly","Weekly (fast models)","Monthly credits"};
    for(int i=0;!simEmpty && i<4;i++){
        json_t *windows=json_array();
        int n=(int[]){2,3,4,0}[i];
        for(int j=0;j<n;j++){
            time_t reset=time(NULL)+((int[]){8830,322401,151222,1111555})[j];
            char date[40];strftime(date,sizeof date,"%Y-%m-%dT%H:%M:%S.000Z",gmtime(&reset));
            json_array_append_new(windows,json_pack("{s:s,s:f,s:s}","label",labels[j],
                "usedPercent",((int[]){27,61,94,100})[j]+i*0.0,"resetsAt",date));
        }
        json_array_append_new(ps,json_pack("{s:s,s:b,s:{s:o,s:b}}","displayName",names[i],"enabled",1,
                                         "usageLimits","windows",windows,"needsUsageAccess",!n));
    }
    return json_pack("{s:s,s:{s:o}}","type","compactSnapshot","config","providers",ps);
}
#include "fixtures.h"
static char simTermSub[16];
static bool serviceSocket(void){
    if(simOffline||broken)return false;
    if(simSlow||!json_array_size(pending))return true;
    json_t *req=json_incref(json_array_get(pending,0));json_array_remove(pending,0);
    const char *id=str(req,"id"),*tag=str(req,"tag");json_t *r;
    if(simBad)r=json_pack("{s:s,s:s,s:{s:s}}","_tag","Exit","requestId",id,"exit","_tag","Failure");
    else if(!strcmp(tag,"orchestration.subscribeShell"))
        r=json_pack("{s:s,s:s,s:[{s:s,s:O}]}","_tag","Chunk","requestId",id,"values",
                    "kind","synchronized","throughSequence",GET(GET(req,"payload"),"afterSequence"));
    else if(!strcmp(tag,"provider.auth.subscribe")||!strcmp(tag,"subscribeAuthAccess")||
            !strcmp(tag,"terminal.observe")||!strcmp(tag,"subscribeTerminalMetadata")||
            !strcmp(tag,"workflows.subscribe")||!strcmp(tag,"scheduledTasks.subscribe"))
        r=json_pack("{s:s,s:s,s:[o]}","_tag","Chunk","requestId",id,"values",simResponse(tag,GET(req,"payload")));
    else if(!strcmp(tag,"git.runStackedAction"))
        r=json_pack("{s:s,s:s,s:[o]}","_tag","Chunk","requestId",id,"values",simSourceReply(tag,GET(req,"payload")));
    else if(!strcmp(tag,"subscribeServerConfig")||!strcmp(tag,"orchestration.subscribeThread"))
        r=json_pack("{s:s,s:s,s:[o]}","_tag","Chunk","requestId",id,"values",
                    !strcmp(tag,"subscribeServerConfig")?simConfig():simProjection());
    else r=json_pack("{s:s,s:s,s:{s:s,s:o}}","_tag","Exit","requestId",id,"exit","_tag","Success","value",
                     !strcmp(tag,"server.getUsageSummary")?simUsage(GET(req,"payload")):simResponse(tag,GET(req,"payload")));
    if(!simBad&&!strcmp(tag,"terminal.observe"))COPY(simTermSub,id);
    if(!simBad&&!strcmp(tag,"terminal.write")&&*simTermSub&&!json_is_true(GET(GET(req,"payload"),"reply"))){
        json_t *a=GET(req,"payload");
        const char *s=str(a,"data");
        if(*s==127)s="\b \b";
        else if(*s==3)s="^C\r\n$ ";
        else if(strchr(s,'\r'))s="\r\n\033[90mOffline demo. No command executed.\033[0m\r\n$ ";
        json_t *echo=json_pack("{s:s,s:s,s:[{s:s,s:s,s:s,s:s}]}","_tag","Chunk","requestId",simTermSub,"values",
                        "threadId",str(a,"threadId"),"terminalId",str(a,"terminalId"),"type","output","data",s);
        receiveMessage(echo);json_decref(echo);
    }
    assert(r);receiveMessage(r);
    json_decref(r);json_decref(req);return true;
}
