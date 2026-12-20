/* Message detail is independent of tool activity. Capture the message
   being read so an incoming delta cannot move a link under the stylus. */
#include "media.h"
enum { RD_PICK=1300,RD_FILE,RD_LINK,RD_APP,RD_SPEAK,RD_PAUSE,RD_STOP,RD_OPTIONS,RD_RATE,
       RD_LANGUAGE,RD_VOICE,RD_SOURCE,RD_VIEW,RD_OPEN,RD_INFO,RD_TOOL,RD_CALL,RD_ARG,
       RD_APP_RESOURCE,RD_REFRESH,RD_REPLY,RD_COPY,RD_LIST,RD_ARTICLE,RD_REPLAY };
#include "voice-picker.h"
static bool reading(int kind){return kind>=READER&&kind<=READ_PROVIDER;}
static json_t *readerItem(Page *p,int n){return json_array_get(GET(p->args,"entries"),n);}
static const char *appTitle(json_t *item){
    json_t *app=GET(item,"app");return orText(str(app,"title"),orText(str(app,"tool"),"App"));
}
static void openReader(void){
    if(!messages||!*thread){strcpy(status,"Open a live thread first");return;}
    json_t *entries=json_array(),*m,*apps=json_array();const char *id;
    json_object_foreach(messages,id,m){
        if(!IS(m,"progress")||showProgress==PROGRESS_ALL){
            json_t *entry=json_pack("{s:s,s:b,s:s}","id",id,"user",IS(m,"user"),"text",str(m,"text"));
            if(GET(m,"attachments"))json_object_set(entry,"attachments",GET(m,"attachments"));
            json_array_insert_new(entries,0,entry);
        }
    }
    if(messageApps)json_object_foreach(messageApps,id,m)json_array_insert(apps,0,m);
    if(!json_array_size(entries)&&!json_array_size(apps)){
        json_decref(entries);json_decref(apps);strcpy(status,"No messages yet");return;
    }
    showPage(READER,json_pack("{s:s,s:s,s:o,s:o}","threadId",thread,"title",title,"entries",entries,"apps",apps));
}
static void readerAudioControls(void){
    if(speech.phase){
        if(speech.phase==AUDIO_PLAYING)action(RD_PAUSE,speech.paused?"Resume audio":"Pause audio");
        action(RD_STOP,"Stop audio");
    }
}
static void readerRows(Page *p){
    if(voicePage(p->kind)){voiceRows(p);return;}
    json_t *a=p->args,*d=p->data,*it;size_t i;char label[120];
    switch(p->kind){
    case READER:
        rowName(p,"Conversation","Latest");
        EACH(GET(a,"apps"),i,it)option(RD_APP,i,appTitle(it),IS(it,"html")?"Interactive":"App",NULL);
        EACH(GET(a,"entries"),i,it){
            const char *s=str(it,"text");unsigned n=(unsigned)json_array_size(GET(it,"attachments"));
            if(n)snprintf(label,sizeof label,"%u file%s",n,n==1?"":"s");else label[0]=0;
            option(RD_PICK,i,IS(it,"user")?"You":"T3 Code",label,orText(s,"Attachments"));
        }
        break;
    case READ_ARTICLE:
        rowName(p,IS(a,"user")?"Your message":"T3 Code","Listen");
        EACH(GET(a,"attachments"),i,it)option(RD_FILE,i,str(it,"name"),imageAttachment(it)?"Image":"File",NULL);
        EACH(GET(a,"links"),i,it){
            const char *dest=str(it,"url");
            bool web=browserURL(dest);
            option(RD_LINK,i,web?dest:lastPart(dest),IS(it,"image")?"Image":web?"Web":"Link",NULL);
        }
        readerAudioControls();
        if(*str(a,"text")){
            action(RD_SPEAK,"Read aloud");action(RD_OPTIONS,"Voice & speed");
            action(RD_REPLY,"Quote in reply");action(RD_SOURCE,"Show source");
        }
        break;
    case READ_OPTIONS:
        rowName(p,"Read aloud","");
        option(RD_PROVIDER,0,"Provider",speechProviders[speechProvider],NULL);
        option(RD_CATALOG,0,"Speech models","Browse",orText(speechModel,"Host default"));
        snprintf(label,sizeof label,"%d%%",speechRate);option(RD_RATE,0,"Speed",label,NULL);
        option(RD_LANGUAGE,0,"Language",speechLanguage,NULL);option(RD_VOICE,0,"Voice",orText(speechVoice,"Default"),NULL);
        option(RD_CODE,0,"Read code blocks",speechIncludeCode?"On":"Off",NULL);
        readerAudioControls();break;
    case READ_SOURCE:rowName(p,"Message source","");action(W_BACK,"Back to message");break;
    case READ_ASSET:
        rowName(p,orText(picture.name,"Attachment"),"");
        if(picture.busy){action(W_BACK,"Cancel download");break;}
        readerAudioControls();
        if(picture.ready)action(W_BACK,"Back to message");
        if(GET(p->local,"text"))action(RD_SPEAK,"Read aloud");
        if(*str(d,"relativeUrl"))action(RD_VIEW,p->mode?"Open interactive view":"View in browser");
        if(!picture.ready)action(W_BACK,"Back");
        break;
    case READ_APP:
        rowName(p,"Embedded app","");action(RD_OPEN,"Open interactive view");
        if(!IS(a,"html")){action(RD_APP_RESOURCE,"Read app resource");action(RD_INFO,"App actions");}
        break;
    case READ_ACTION:
        rowName(p,"App resource","");action(W_BACK,"Back to app");break;
    case READ_APP_INFO:
        rowName(p,"App action","");
        action(RD_TOOL,"Look up another action");
        if(IS(d,"callable")){
            action(RD_ARG,"Edit arguments");action(RD_CALL,"Review action");
        }
        break;
    case READ_APP_RESULT:
        rowName(p,"App response","");action(W_BACK,"Back to action");break;
    }
}
static void readerText(Page *p){
    if(voicePage(p->kind)){voiceText(p);return;}
    json_t *a=p->args,*it,*d=p->data;Option *o=selectedOption();size_t i;
    switch(p->kind){
    case READER:
        if(!o)return;
        if(o->code==RD_APP){
            it=json_array_get(GET(a,"apps"),o->arg);note(appTitle(it),EMPHASIS);gap();
            note("Open the published view using this thread's server browser.",PLAIN);pair("Source",str(GET(it,"app"),"server"));
        }else{
            it=readerItem(p,o->arg);
            note(IS(it,"user")?"You":"T3 Code",EMPHASIS);richText(&inspector,str(it,"text"),NULL);gap();
            json_t *file;EACH(GET(it,"attachments"),i,file)attachLabel(&inspector,file,IS(it,"user"));
        }
        break;
    case READ_ARTICLE:{
        if(o&&(o->code==RD_LINK||o->code==RD_FILE)){
            it=json_array_get(GET(a,o->code==RD_LINK?"links":"attachments"),o->arg);
            note(o->code==RD_FILE?str(it,"name"):str(it,"url"),EMPHASIS);
            if(o->code==RD_FILE)attachLabel(&inspector,it,IS(a,"user"));
            gap();
        }
        richText(&inspector,str(a,"text"),NULL);break;
    }
    case READ_SOURCE:codeLines(str(a,"text"),false);break;
    case READ_OPTIONS:
        note(speechProviders[speechProvider],EMPHASIS);gap();
        note(speechProvider?"Each passage needs your confirmation before the selected provider receives it.":
            "Choose a voice installed on this machine, or download one under Speech models. Set a language such as en or nl.",PLAIN);
        gap();note("Changes apply on the next play. Audio stops when you switch machines.",FADED);break;
    case READ_ASSET:
        if(picture.busy)note("Receiving attachment…",FADED);
        else if(GET(p->local,"text"))richText(&inspector,str(p->local,"text"),NULL);
        else if(IS(p->local,"audio"))note("Audio attachment",EMPHASIS);
        else if(p->mode)note("An interactive view opens a new tab in the selected machine's browser.",PLAIN);
        break;
    case READ_APP:
        it=GET(a,"app");note(appTitle(a),EMPHASIS);pair("Server",str(it,"server"));pair("Resource",str(it,"resourceUri"));gap();
        note("The host browser runs the sandboxed document. For actions that need T3, use App actions here.",PLAIN);break;
    case READ_ACTION:
        EACH(GET(d,"contents"),i,it){
            note(str(it,"mimeType"),EMPHASIS);
            if(!strncmp(str(it,"mimeType"),"text/html",9))note("Use the interactive view to see this document.",FADED);
            else richText(&inspector,str(it,"text"),NULL);
        }
        break;
    case READ_APP_INFO:
        note(orText(str(d,"title"),str(a,"name")),EMPHASIS);
        note(IS(d,"callable")?IS(d,"readOnly")?"Read only":"Can change data":"This action is unavailable to the app.",IS(d,"readOnly")?FADED:REMOVED);
        note(str(GET(d,"tool"),"description"),PLAIN);
        gap();note("Arguments",EMPHASIS);codeLines(orText(str(p->local,"body"),"{}"),false);
        if(GET(GET(d,"tool"),"inputSchema")){
            char *schema=json_dumps(GET(GET(d,"tool"),"inputSchema"),JSON_INDENT(2));
            if(schema){gap();note("Expected fields",EMPHASIS);codeLines(schema,false);free(schema);}
        }
        break;
    case READ_APP_RESULT:
        if(IS(a,"isError"))note("Action failed",REMOVED);
        EACH(GET(a,"content"),i,it)richText(&inspector,str(it,"text"),NULL);
        if(GET(a,"structuredContent")){
            char *json=json_dumps(GET(a,"structuredContent"),JSON_INDENT(2)|JSON_ENCODE_ANY);
            if(json){gap();codeLines(json,false);free(json);}
        }
        break;
    }
}
static void readerSpeak(const char *s,const char *label){
    if(!*s){strcpy(status,"No text to read");return;}
    /* Keep prose and headings, skip verbatim code blocks. */
    inspector.length=0;richText(&inspector,s,NULL);char *text=malloc(65537);
    if(!text){strcpy(status,"Low memory");return;}
    size_t n=0;bool tooLong=false;
    for(int i=0;i<inspector.length;i++){
        if(!speechIncludeCode&&inspector.kind[i]==RICH&&(inspector.ink[i][0]&MK_BLOCK))continue;
        size_t len=strlen(inspector.text[i]);
        if(n+len+2>65536){tooLong=true;break;}
        memcpy(text+n,inspector.text[i],len);n+=len;text[n++]=len?' ':'\n';
    }
    text[n]=0;
    if(tooLong||inspector.length==4096)strcpy(status,"Choose a shorter message");
    else if(!auNonblank(text))strcpy(status,"No text to read");
    else if(speechProvider)showPage(READ_SEND,json_pack("{s:s,s:s,s:i}","text",text,"label",label,"provider",speechProvider));
    else speakMessage(text,label);
    free(text);
}
static void readerAsset(json_t *q,bool remote){
    int was=depth;fetchPage(READ_ASSET,"assets.createUrl",q);
    if(depth>was)currentPage()->mode=remote;
}
static void readerLink(json_t *it){
    const char *url=str(it,"url");
    if(browserURL(url)){openBrowserURL(thread,url);return;}
    if(!strncmp(url,"t3-thread://v2/",15)){
        const char *slash=strchr(url+15,'/');
        if(!slash||!slash[1]){strcpy(status,"Invalid thread link");return;}
        char id[THREAD_CAP];if(!decodePart(id,sizeof id,slash+1,strcspn(slash+1,"?#"),false)||!json_is_object(GET(mobileById,id))){
            strcpy(status,"Switch to the linked host first");return;
        }
        openRelated(id,"Linked thread","");return;
    }
    char path[2049];
    if(!*url||strstr(url,"://")||strpbrk(url,"?#")||!decodePart(path,sizeof path,url,strlen(url),false)||
       strstr(path,"://")||!strncasecmp(path,"javascript:",11)||!strncasecmp(path,"data:",5)||strpbrk(path,"\r\n")){
        strcpy(status,"Unsupported link");return;
    }
    readerAsset(json_pack("{s:{s:s,s:s,s:s}}","resource","_tag","workspace-file","threadId",thread,"path",path),false);
}
static void readerBrowser(Page *p){
    const char *path=str(p->data,"relativeUrl");
    if(!assetPathAllowed(path))return;
    char url[2049];Host *h=&hosts[current];
    if(snprintf(url,sizeof url,"http://%s:%u%s",h->ip,h->port,path)>=(int)sizeof url||!browserURL(url)){
        strcpy(status,"This URL is too long for the browser");return;
    }
    json_t *q=json_pack("{s:s,s:s,s:s,s:o,s:b}","threadId",thread,"url",url,"runtime","server","viewport",browserSize(400,240),"reveal",0);
    confirmWrite("preview.open",q,"Use host browser",picture.name,
           "Open a server tab with a temporary link to this asset. The tab may remain in the thread until you close it.",false);
}
static void readerPick(Page *p,int code,int arg,int delta){
    if(voicePage(p->kind)||code>=RD_PROVIDER){voicePick(p,code,arg);return;}
    json_t *a=p->args,*it,*v;const char *name;
    switch(code){
    case W_BACK:previousPage();break;
    case RD_PICK:case -1:
        if(p->kind==READ_ARTICLE){readerSpeak(str(a,"text"),"Message");break;}
        it=readerItem(p,code==-1?0:arg);if(!it)break;
        v=json_array();richText(NULL,str(it,"text"),v);json_object_set_new(it,"links",v);
        showPage(READ_ARTICLE,json_incref(it));break;
    case RD_FILE:
        it=json_array_get(GET(a,"attachments"),arg);name=str(it,"name");
        if(!*str(it,"id")){strcpy(status,"Missing attachment reference");return;}
        readerAsset(assetArguments(str(it,"id"),name,str(it,"mimeType"),false),
                !strncmp(str(it,"mimeType"),"video/",6)||!strcmp(str(it,"mimeType"),"application/pdf"));break;
    case RD_LINK:readerLink(json_array_get(GET(a,"links"),arg));break;
    case RD_SPEAK:readerSpeak(str(p->kind==READ_ASSET?p->local:a,"text"),p->kind==READ_ASSET?picture.name:"Message");break;
    case RD_STOP:speechStop();sel=0;break;
    case RD_PAUSE:speechPause();break;
    case RD_OPTIONS:showPage(READ_OPTIONS,NULL);break;
    case RD_RATE:speechRate+=delta<0?-25:25;if(speechRate>150)speechRate=75;if(speechRate<75)speechRate=150;savePreferences();break;
    case RD_LANGUAGE:
        if(singleEntry("Language code, e.g. en, nl or auto",speechLanguage,15)){
            if(strlen(entry)<2||entry[strspn(entry,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_")])strcpy(status,"Use a language code");
            else{COPY(speechLanguage,entry);savePreferences();}
        }
        break;
    case RD_VOICE:if(singleEntry("Host voice name or default",speechVoice,160)){COPY(speechVoice,!strcasecmp(entry,"default")?"":entry);savePreferences();}break;
    case RD_SOURCE:showPage(READ_SOURCE,json_incref(a));break;
    case RD_REPLY:{
        const char *s=str(a,"text");if(strlen(s)>4000){strcpy(status,"Message too long to quote");break;}
        char *quote=malloc(3*strlen(s)+8);if(!quote)break;
        char *out=quote;*out++='>';*out++=' ';
        while(*s){*out++=*s;if(*s++=='\n'){*out++='>';*out++=' ';}}
        strcpy(out,"\n\n");replyOptions();
        if(currentPage()->kind==SEND_DRAFT){json_t *draft=activeDraft();insertInto(draft,0,*str(draft,"message")?"\n":"",quote,"");renderPage();}
        free(quote);break;
    }
    case RD_APP:showPage(READ_APP,json_incref(json_array_get(GET(a,"apps"),arg)));break;
    case RD_OPEN:
        it=GET(a,"app");readerAsset(assetArguments(str(it,"attachmentId"),"view.html","text/html",!IS(a,"html")),true);break;
    case RD_VIEW:readerBrowser(p);break;
    case RD_APP_RESOURCE:case RD_INFO:case RD_TOOL:
        it=GET(parentKind(READ_APP)->args,"app");name=str(it,"tool");
        if(code==RD_TOOL){if(!singleEntry("App tool name",str(a,"name"),256))return;name=entry;}
        v=json_pack("{s:s,s:s,s:s}","threadId",thread,"itemId",str(a,"itemId"),
                     code==RD_APP_RESOURCE?"uri":"name",code==RD_APP_RESOURCE?str(it,"resourceUri"):name);
        if(code==RD_TOOL){json_decref(p->local);p->local=NULL;json_decref(p->data);p->data=NULL;loadPage("mcpApps.toolInfo",v);}
        else fetchPage(code==RD_INFO?READ_APP_INFO:READ_ACTION,code==RD_INFO?"mcpApps.toolInfo":"mcpApps.readResource",v);
        break;
    case RD_ARG:
        if(keyboard("JSON object",orText(str(p->local,"body"),"{}"))){
            v=json_loads(entry,JSON_REJECT_DUPLICATES,NULL);
            if(json_is_object(v))putString(pageState(p),"body",entry);else strcpy(status,"Enter a JSON object");
            json_decref(v);
        }
        break;
    case RD_CALL:
        if(!IS(p->data,"callable"))break;
        name=orText(str(p->local,"body"),"{}");it=json_loads(name,JSON_REJECT_DUPLICATES,NULL);
        if(!json_is_object(it)){json_decref(it);break;}
        v=json_copy(a);json_object_set_new(v,"arguments",it);
        confirmWrite("mcpApps.callTool",v,"Run app action",str(a,"name"),name,false);break;
    }
}
static void readerSaved(const Remote *r){
    if(parentKind(READ_CATALOG)){voiceSaved(r);return;}
    previousPage();
    if(!strcmp(r->tag,"preview.open")){
        if(!strcmp(str(r->value,"runtime"),"server")&&!strcmp(str(r->value,"threadId"),thread)&&*str(r->value,"tabId")){
            int was=depth;showPage(REMOTE_BROWSER,json_incref(r->value));
            if(depth>was)machinePagePick(currentPage(),M_CONTROL,0,0);
        }else strcpy(status,"Check the thread's browser tabs");
    }else if(!strcmp(r->tag,"mcpApps.callTool"))showPage(READ_APP_RESULT,json_incref(r->value));
}
