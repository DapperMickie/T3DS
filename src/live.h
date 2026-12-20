static bool receiveSidebar(json_t *root);
static bool sidebarActive(void);
static bool sidebarRetained(void);
static void sidebarClosed(void);
static void sidebarRetry(void);
static json_t *messages;
static bool changed,broken;
static u64 pingAt,heartbeatDeadline;
static void receiveMessage(json_t *root);
static void subscribeThread(bool first);
#ifdef T3DS_SIM
#include "sim/server.h"
#else
#include "socket.h"
#endif
#include "usage.h"
#include "remote.h"
#include "preview-stream.h"
enum { PROGRESS_HIDDEN,PROGRESS_ALL,PROGRESS_LIVE };
static int showProgress=PROGRESS_LIVE;
static json_t *conversationInfo,*requirements,*runPlan,*historyCursor;
static int pendingCount(void){
    int n=0;size_t i;json_t *req;
    json_array_foreach(requirements,i,req){
        const char *kind=str(req,"kind");
        if(!strcmp(str(req,"status"),"pending")&&strcmp(kind,"auth_refresh")&&strcmp(kind,"dynamic_tool_call"))n++;
    }
    return n;
}
static void updateRequirement(json_t *v){
    const char *id=str(v,"id");if(!*id)return;
    if(!json_is_array(requirements)){json_decref(requirements);requirements=json_array();}
    size_t i;json_t *row;
    json_array_foreach(requirements,i,row)if(!strcmp(str(row,"id"),id)){
        json_array_remove(requirements,i);break;
    }
    if(!strcmp(str(v,"status"),"pending"))json_array_append(requirements,v);
    changed=true;
}
static json_t *messageApps;
static void clearConversationInfo(void){
    json_decref(messageApps);messageApps=NULL;
    json_decref(conversationInfo);conversationInfo=NULL;
    json_decref(requirements);requirements=NULL;
    json_decref(runPlan);runPlan=NULL;
    json_decref(historyCursor);historyCursor=NULL;
}
#include "message-media.h"
#include "activity.h"
#include "conversation.h"
static void detachConversation(void){
    clearActivity();
    if(ws&&*feed.request){
        char b[80];snprintf(b,sizeof b,"{\"_tag\":\"Interrupt\",\"requestId\":\"%s\"}",feed.request);
        enqueue(b);
    }
    memset(&feed,0,sizeof feed);
    clearConversationInfo();changed=false;
    if(messages)json_object_clear(messages);
}
static void disconnectLive(void){
    clearActivity();
    heartbeatDeadline=0;
    sidebarClosed();
    memset(&feed,0,sizeof feed);
    if(waiting())remoteError(saving()?"Save not confirmed. Check before retrying":"Connection lost. Press Y to retry");
    detachTerminal();stopQuery();closeSocket();clearConversationInfo();
    changed=false;
    json_decref(messages);messages=NULL;
}
static bool visibleMessage(json_t *m,json_t *last){
    if(!json_is_true(GET(m,"progress")))return true;
    if(showProgress==PROGRESS_ALL)return true;
    return showProgress==PROGRESS_LIVE&&m==last&&working(state)&&
           (json_is_true(GET(m,"streaming"))||*str(m,"runId"));
}
static void formatMessage(json_t *m){
    int files=(int)json_integer_value(GET(m,"files"));
    const char *body=str(m,"text");
    bool user=json_is_true(GET(m,"user"));
    bool progress=json_is_true(GET(m,"progress"));
    bool stream=json_is_true(GET(m,"streaming"))&&!user;
    if(feed.tail==m)memset(feed.wrap,0,sizeof feed.wrap);
    if(!*body&&!files&&!stream)return;
    if(chat.length)addText(&chat,"\n",PLAIN);
    addText(&chat,user?"You":progress?"Progress":"T3 Code",user?USER_NAME:AGENT_NAME);
    if(*body&&!user&&!stream&&richSource(body))richText(&chat,body,NULL);
    else if(*body&&!user&&!files&&m==feed.tail)wrapFrom(&chat,body,PLAIN,CHAT_W,0,feed.wrap);
    else if(*body)addText(&chat,body,user?USER_LINE:PLAIN);
    else if(stream)addText(&chat,"...",FADED);
    if(files&&json_array_size(GET(m,"attachments"))){
        size_t k;json_t *it;json_array_foreach(GET(m,"attachments"),k,it)attachLabel(&chat,it,user);
    }else if(files){
        char b[40];snprintf(b,sizeof b,"%d attachment%s",files,files==1?"":"s");addText(&chat,b,FADED);
    }
}
static void layoutMessages(void){
    int first=chat.first,oldEnd=lastLine(&chat);
    bool follow=first==oldEnd;
    const char *id;json_t *m,*last=NULL;
    json_object_foreach(messages,id,m){(void)id;last=m;}
    logDropped=0;
    feed.writing=feed.haveSnapshot&&last&&visibleMessage(last,last)&&json_is_true(GET(last,"streaming"));
    if(last&&!json_is_true(GET(last,"streaming"))&&richSource(str(last,"text")))memset(feed.wrap,0,sizeof feed.wrap);
    if(last&&feed.tail==last&&feed.wrap[0].line>0&&feed.wrap[1].line<chat.length&&visibleMessage(last,last)){
        /* Reflow the last two lines. A new character can extend the final
           word, complete an emoji sequence or move a break back a line. */
        chat.length=feed.wrap[0].line;
        wrapFrom(&chat,str(last,"text"),PLAIN,CHAT_W,feed.wrap[0].offset,feed.wrap);
    }else if(last&&feed.tail==last&&feed.tailLine<=chat.length){
        /* Only the newest reply changed. Keep the rest of the wrapped log. */
        chat.length=feed.tailLine;
        if(visibleMessage(last,last))formatMessage(last);
    }else{
        chat.length=0;
        memset(feed.wrap,0,sizeof feed.wrap);
        json_object_foreach(messages,id,m){
            if(m==last){feed.tail=m;feed.tailLine=chat.length;}
            if(visibleMessage(m,last))formatMessage(m);
        }
    }
    if(workCount&&working(state)&&!feed.writing)addText(&chat," ",ACTIVITY);
    if(logDropped)feed.tail=NULL;
    feed.unread=!follow&&(feed.unread||oldEnd!=lastLine(&chat)||feed.writing);
    setFirst(&chat,follow?lastLine(&chat):first);
}
static void jumpToLatest(void){
    setFirst(&chat,lastLine(&chat));feed.unread=false;
}
static bool reconnectThread(void){
    if(!feed.retryAt||osGetTime()<feed.retryAt||!thread[0]||waiting()||busy()||view==PROJECTS||preview.active)return false;
    feed.retryAt=0;
    if(openSocket(true)){
        if(!strncmp(status,"Stream lost",11))status[0]=0;
    }else{
        closeSocket();
        if(++feed.retries<3)feed.retryAt=osGetTime()+5000;
        else strcpy(status,"Stream lost. Y reconnects");
    }
    return true;
}
static bool pumpLive(void){
    if(!ws)return reconnectThread();
    if(!*thread&&!busy()&&!waiting()&&!*terminalSubscription&&!sidebarRetained()){disconnectLive();return false;}
    u64 now=osGetTime();
    if(now>=pingAt){
        /* A Wi-Fi handover can leave a half-open connection with no close
           frame. Give two intervals for a Pong or other application data. */
        if(!heartbeatDeadline)heartbeatDeadline=now+30000;
        enqueue("{\"_tag\":\"Ping\"}");pingAt=now+15000;
    }
    if(!serviceSocket()||(heartbeatDeadline&&osGetTime()>=heartbeatDeadline)){
        bool retry=*thread&&liveKeys[current][0]&&!saving()&&feed.haveSnapshot;
        if(busy())failQuery("Connection lost. Y retries");
        bool shell=sidebarActive();
        disconnectLive();
        if(shell)sidebarRetry();
        if(retry){feed.retryAt=osGetTime()+1800;strcpy(status,"Stream lost. Reconnecting...");}
        else if(*thread)strcpy(status,"Stream lost. Y reconnects");
        return true;
    }
    if(*feed.request&&((!feed.haveSnapshot&&osGetTime()>=feed.deadline)||(feed.needSnapshot&&feed.fullUpdates))){
        char cancel[80];
        snprintf(cancel,sizeof cancel,"{\"_tag\":\"Interrupt\",\"requestId\":\"%s\"}",feed.request);
        enqueue(cancel);threadUnavailable();
    }else if(feed.needSnapshot){
        subscribeThread(false);
    }
    if(!changed)return false;
    changed=false;layoutMessages();return true;
}
