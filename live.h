static char liveKeys[8][1025];
static json_t *messages;
static bool changed,broken;
static u64 pingAt;
static void receiveMessage(json_t *root);
#ifdef T3DS_SIM
#include "sim/server.h"
#else
#include "socket.h"
#endif
#include "usage.h"
#include "remote.h"
#include "preview-stream.h"
static bool showProgress;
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
static void clearConversationInfo(void){
    json_decref(conversationInfo);conversationInfo=NULL;
    json_decref(requirements);requirements=NULL;
    json_decref(runPlan);runPlan=NULL;
    json_decref(historyCursor);historyCursor=NULL;
}
static void disconnectLive(void){
    if(preview.active)previewStop();
    if(waiting())remoteError(saving()?"Save not confirmed. Check before retrying":"Connection lost. Press Y to retry");
    detachTerminal();stopQuery();closeSocket();clearConversationInfo();
    changed=false;
    json_decref(messages);messages=NULL;
}
static void updateMessage(json_t *item){
    const char *type=str(item,"type"),*id=str(item,"id");
    bool user=!strcmp(type,"user_message");
    if(!*id || (!user && (strcmp(type,"assistant_message"))))return;
    if(user && !strcmp(str(item,"createdBy"),"system"))return;
    json_object_set_new(messages,id,json_pack("{s:b,s:s,s:b}","user",user,"text",str(item,"text"),"progress",!strcmp(str(item,"phase"),"commentary")));
    if(json_object_size(messages)>64)json_object_del(messages,json_object_iter_key(json_object_iter(messages)));
    changed=true;
}
static void receiveMessage(json_t *root){
    if(strcmp(str(root,"requestId"),"1")){receiveUsage(root);receiveRemote(root);return;}
    if(!strcmp(str(root,"_tag"),"Exit"))broken=true;
    size_t i,j;json_t *part,*item;
    json_array_foreach(GET(root,"values"),i,part){
        json_t *projection=GET(part,"projection"),*event=GET(part,"event");
        if(projection){
            json_object_clear(messages);received=true;
            clearConversationInfo();
            conversationInfo=json_incref(GET(projection,"thread"));
            requirements=json_incref(GET(projection,"runtimeRequests"));
            historyCursor=json_incref(GET(part,"historyCursor"));
            json_t *runs=GET(projection,"runs"),*plans=GET(projection,"plans");
            if(json_array_size(plans))runPlan=json_incref(json_array_get(plans,json_array_size(plans)-1));
            const char *runState=str(conversationInfo,"status");
            if(!*runState&&json_array_size(runs))runState=str(json_array_get(runs,json_array_size(runs)-1),"status");
            if(*runState)COPY(state,runState);
            /* A bounded snapshot may consist entirely of work items. Pull
               earlier user messages and the last reply of each completed
               run from its message table, excluding already mapped rows. */
            json_t *visible=GET(projection,"turnItems"),*prior=GET(projection,"messages");
            json_t *mapped=json_object(),*last=json_object();
            json_array_foreach(visible,j,item)if(*str(item,"messageId"))
                json_object_set_new(mapped,str(item,"messageId"),json_true());
            json_array_foreach(prior,j,item)if(!strcmp(str(item,"role"),"assistant"))
                json_object_set(last,str(item,"runId"),item);
            json_array_foreach(prior,j,item){
                if(GET(mapped,str(item,"id"))||!strcmp(str(item,"createdBy"),"system"))continue;
                bool user=!strcmp(str(item,"role"),"user");
                if(!user){
                    if(GET(last,str(item,"runId"))!=item)continue;
                    bool finished=false;size_t k;json_t *run;
                    json_array_foreach(runs,k,run)if(!strcmp(str(run,"id"),str(item,"runId"))&&
                       !strcmp(str(run,"status"),"completed"))finished=true;
                    if(!finished)continue;
                }
                json_t *m=json_pack("{s:s,s:s,s:s}","type",user?"user_message":"assistant_message",
                                    "id",str(item,"id"),"text",str(item,"text"));
                updateMessage(m);json_decref(m);
            }
            json_decref(mapped);json_decref(last);
            json_array_foreach(GET(projection,"turnItems"),j,item)updateMessage(item);
            changed=true;
        }else if(!strcmp(str(event,"type"),"turn-item.updated"))updateMessage(GET(event,"payload"));
        else if(!strcmp(str(event,"type"),"runtime-request.updated"))updateRequirement(GET(event,"payload"));
        else if(!strcmp(str(event,"type"),"plan.updated")){
            json_decref(runPlan);runPlan=json_incref(GET(event,"payload"));changed=true;
        }else if(!strcmp(str(event,"type"),"run.updated")){
            COPY(state,str(GET(event,"payload"),"status"));changed=true;
        }
    }
    if(!strcmp(str(root,"_tag"),"Chunk"))enqueue("{\"_tag\":\"Ack\",\"requestId\":\"1\"}");
}
static bool pumpLive(void){
    if(!ws)return false;
    if(!*thread&&!busy()&&!waiting()&&!*terminalSubscription){disconnectLive();return false;}
    if(osGetTime()>pingAt){enqueue("{\"_tag\":\"Ping\"}");pingAt=osGetTime()+15000;}
    if(!serviceSocket()){
        if(busy())failQuery("Connection lost. Y retries");
        disconnectLive();if(*thread)strcpy(status,"Stream lost. Y reconnects");return true;
    }
    if(!changed)return false;
    changed=false;
    bool follow=chat.first==lastLine(&chat);
    chat.length=0;
    const char *id;json_t *m;
    json_object_foreach(messages,id,m){
        (void)id;if(!showProgress&&json_is_true(GET(m,"progress")))continue;
        addMessage(json_is_true(GET(m,"user")),str(m,"text"));
    }
    setFirst(&chat,follow?lastLine(&chat):chat.first);
    return true;
}
