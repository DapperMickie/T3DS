/* A short-lived foreground request on the same connection as the thread
   and usage subscriptions. Parse results after wslay returns: a handler
   may navigate or swap hosts, which can close the socket. */
typedef struct {
    char id[16],error[96];
    const char *tag;
    json_t *args,*value;
    u64 deadline;
    bool write,done;
} Remote;
static Remote foreground;
#ifndef T3DS_SIM
static void accountHttpStep(void);
static void accountHttpClear(void);
#endif
#include "terminal-engine.h"
static char terminalSubscription[16];
static bool terminalChanged;
static void terminalEvent(json_t *v);
static void detachTerminal(void){
    if(ws&&*terminalSubscription){
        char b[96];snprintf(b,sizeof b,"{\"_tag\":\"Interrupt\",\"requestId\":\"%s\"}",terminalSubscription);
        enqueue(b);
    }
    terminalSubscription[0]=0;terminalChanged=false;termRelease();
}
static bool waiting(void){return foreground.tag!=NULL;}
static bool saving(void){return waiting()&&foreground.write;}
static void stopRemote(void){
#ifndef T3DS_SIM
    if(waiting()&&foreground.tag[0]=='/')accountHttpClear();
#endif
    if(ws&&waiting()&&!foreground.done&&!foreground.write&&foreground.id[0]){
        char msg[100];
        snprintf(msg,sizeof msg,"{\"_tag\":\"Interrupt\",\"requestId\":\"%s\"}",foreground.id);
        enqueue(msg);
    }
    json_decref(foreground.args);json_decref(foreground.value);
    memset(&foreground,0,sizeof foreground);
}
static void remoteError(const char *error){
    if(!waiting()||foreground.done)return;
    COPY(foreground.error,error);foreground.done=true;
}
static void request(const char *tag,json_t *args,bool write){
    if(saving()){json_decref(args);return;}
    stopRemote();
    foreground.tag=tag;foreground.args=args;foreground.write=write;status[0]=0;
    if(!liveKeys[current][0])remoteError("Add live.cfg to connect this view");
    else if(!args)remoteError("Request could not be prepared");
}
static void sendRemote(void){
    if(!ws&&!openSocket(*thread!=0)){
        closeSocket();remoteError("Connection failed. Press Y to retry");return;
    }
    snprintf(foreground.id,sizeof foreground.id,"%u",++serial);
    json_t *req=json_pack("{s:s,s:s,s:s,s:O,s:[]}","_tag","Request","id",foreground.id,
                          "tag",foreground.tag,"payload",foreground.args,"headers");
    char *s=json_dumps(req,JSON_COMPACT);json_decref(req);
    if(!s){remoteError("Request is too large");return;}
    enqueue(s);memset(s,0,strlen(s));free(s);
    foreground.deadline=osGetTime()+45000;
}
static const char *reasonForFailure(json_t *exit){
    /* Server errors may include a subprocess command or local path. Never
       forward their raw text to the screens or logs. */
    char *s=json_dumps(exit,JSON_COMPACT);
    const char *why=NULL;
    if(s){
        if(strcasestr(s,"scope")||strcasestr(s,"permission")||strcasestr(s,"forbidden"))
            why="Check this device's T3 permissions";
        else if(strcasestr(s,"unauthorized")||strcasestr(s,"authrequired"))
            why="Sign in on the connected machine";
        else if(strcasestr(s,"headSha")||strcasestr(s,"stale"))
            why="This changed on the host. Refresh first";
        else if(strcasestr(s,"not found")||strcasestr(s,"notfound"))
            why="No longer available. Try refreshing";
        else if(strcasestr(s,"rate limit"))why="Rate limited. Try again later";
        free(s);
    }
    return why?why:"The server declined this request";
}
static void receiveRemote(json_t *root){
    if(*terminalSubscription&&!strcmp(terminalSubscription,str(root,"requestId"))){
        if(!strcmp(str(root,"_tag"),"Chunk")){
            char msg[100];snprintf(msg,sizeof msg,"{\"_tag\":\"Ack\",\"requestId\":\"%s\"}",terminalSubscription);enqueue(msg);
            json_t *value;size_t i;json_array_foreach(GET(root,"values"),i,value)terminalEvent(value);
        }else if(!strcmp(str(root,"_tag"),"Exit")){
            terminalSubscription[0]=0;termEndInput();terminalChanged=true;
        }
        return;
    }
    if(!waiting()||foreground.done||strcmp(foreground.id,str(root,"requestId")))return;
    if(!strcmp(str(root,"_tag"),"Chunk")){
        char msg[96];
        snprintf(msg,sizeof msg,"{\"_tag\":\"Ack\",\"requestId\":\"%s\"}",foreground.id);enqueue(msg);
        /* A git write is a progress stream. Interrupting after the first
           chunk could abort a commit or push that is already in progress. */
        if(!strcmp(foreground.tag,"git.runStackedAction")){
            size_t i;json_t *event;
            foreground.deadline=osGetTime()+180000;
            json_array_foreach(GET(root,"values"),i,event){
                if(!strcmp(str(event,"kind"),"action_failed")){
                    remoteError("Git action failed. Check the branch status");return;
                }
                if(!strcmp(str(event,"kind"),"action_finished")){
                    foreground.value=json_incref(event);foreground.done=true;return;
                }
            }
            return;
        }
        if(!strcmp(foreground.tag,"terminal.observe")){
            json_t *value;size_t i;
            json_array_foreach(GET(root,"values"),i,value){
                if(GET(value,"snapshot")){
                    json_t *v=GET(value,"snapshot");
                    if(strcmp(str(v,"threadId"),str(foreground.args,"threadId"))||
                       strcmp(str(v,"terminalId"),str(foreground.args,"terminalId"))){
                        snprintf(msg,sizeof msg,"{\"_tag\":\"Interrupt\",\"requestId\":\"%s\"}",foreground.id);enqueue(msg);
                        remoteError("Unexpected shell. Refresh to reconnect");return;
                    }
                    termBegin(v);
                    json_decref(foreground.value);foreground.value=json_incref(value);
                    COPY(terminalSubscription,foreground.id);
                    foreground.done=true;
                }else if(foreground.done)terminalEvent(value);
            }
            return;
        }
        /* Snapshot subscriptions are consumed once. */
        json_t *v=json_array_get(GET(root,"values"),0);
        if(!v)return;
        foreground.value=json_incref(v);
        snprintf(msg,sizeof msg,"{\"_tag\":\"Interrupt\",\"requestId\":\"%s\"}",foreground.id);enqueue(msg);
    }else if(!strcmp(str(root,"_tag"),"Exit")){
        json_t *exit=GET(root,"exit");
        if(strcmp(str(exit,"_tag"),"Success")){remoteError(reasonForFailure(exit));return;}
        if(!strcmp(foreground.tag,"terminal.observe")){remoteError("Shell unavailable. Y to retry");return;}
        if(!strcmp(foreground.tag,"git.runStackedAction")){
            remoteError("Git result not confirmed. Refresh before retrying");return;
        }
        foreground.value=json_incref(GET(exit,"value"));
        if(!foreground.value)foreground.value=json_null();
    }else return;
    foreground.done=true;
}
static void remoteResult(const Remote *result);
static bool serviceRemote(void){
    if(!waiting())return false;
    if(!foreground.done){
#ifndef T3DS_SIM
        if(foreground.tag[0]=='/')accountHttpStep();
        else
#endif
        if(!foreground.id[0])sendRemote();
        else if(osGetTime()>foreground.deadline){
            if(!saving()&&ws){
                char msg[96];
                snprintf(msg,sizeof msg,"{\"_tag\":\"Interrupt\",\"requestId\":\"%s\"}",foreground.id);enqueue(msg);
            }
            remoteError(saving()?"Save not confirmed. Refresh before retrying":"Request timed out. Press Y to retry");
        }
    }
    if(!foreground.done)return false;
    Remote completed=foreground;
    memset(&foreground,0,sizeof foreground);
    remoteResult(&completed);
    json_decref(completed.args);json_decref(completed.value);
    return true;
}
