/* Selecting a hosted voice does not send the passage. READ_SEND presents
   the actual text and requires a separate confirmation for each playback. */
enum { RD_PROVIDER=2200,RD_PROVIDER_USE,RD_CATALOG,RD_MODEL,RD_USE,RD_INSTALL,RD_REMOVE,RD_ABORT,RD_CODE,RD_APPROVE };
static bool voicePage(int kind){return kind>=READ_CATALOG&&kind<=READ_PROVIDER;}
static void voiceRows(Page *p){
    size_t i;json_t *it;
    if(p->kind==READ_SEND){
        rowName(p,"Cloud speech","");
        action(W_BACK,"Cancel");action(RD_APPROVE,"Send text & play");
    }else if(p->kind==READ_PROVIDER){
        rowName(p,"Speech provider","");
        for(int j=0;j<4;j++)option(RD_PROVIDER_USE,j,speechProviders[j],speechProvider==j?"Selected":"",j?"Cloud":"On your host");
    }else if(p->kind==READ_CATALOG){
        rowName(p,"Speech models","");
        EACH(GET(p->data,"models"),i,it){
            const char *state=str(GET(it,"install"),"state");
            option(RD_MODEL,i,orText(str(it,"name"),str(it,"id")),
                !strcmp(str(it,"id"),speechModel)?"Selected":orText(state,IS(it,"recommended")?"Suggested":""),
                str(it,"description"));
        }
    }else{
        json_t *m=p->args;const char *state=str(GET(m,"install"),"state");
        rowName(p,"Select voice","");
        if(speechProvider==0&&*state&&strcmp(state,"installed")){
            if(!strcmp(state,"downloadable"))action(RD_INSTALL,"Download on host");
            else if(!strcmp(state,"downloading"))action(RD_ABORT,"Cancel download");
            else action(W_BACK,"Back to models");
        }else{
            option(RD_USE,-1,"Default voice","",str(m,"name"));
            EACH(GET(m,"voices"),i,it)if(json_is_string(it)){
                const char *id=json_string_value(it);
                option(RD_USE,i,orText(str(GET(m,"voiceNames"),id),id),!strcmp(id,speechVoice)?"Selected":"",NULL);
            }
            if(!speechProvider&&!strcmp(state,"installed"))action(RD_REMOVE,"Remove model from host");
        }
    }
}
static void voiceText(Page *p){
    Option *o=selectedOption();
    if(p->kind==READ_SEND){
        note(speechProviders[speechProvider],EMPHASIS);
        note("The provider receives this passage through your host. Charges may apply.",FADED);
        gap();note(str(p->args,"text"),PLAIN);return;
    }
    if(p->kind==READ_PROVIDER){
        if(!o)return;
        note(o->label,EMPHASIS);gap();
        note(o->arg?"Uses the provider account on the selected machine. You review each passage before sending it.":
            "Uses a local model installed on the selected machine. Download a model from Speech models if needed.",PLAIN);return;
    }
    if(!o){if(p->data)note("No models available. Check the host's speech settings.",FADED);return;}
    json_t *m=p->kind==READ_CATALOG?json_array_get(GET(p->data,"models"),o->arg):p->args,*install=GET(m,"install");
    note(orText(str(m,"name"),str(m,"id")),EMPHASIS);pair("Provider",speechProviders[speechProvider]);
    if(install){
        char size[72];double total=json_number_value(GET(install,"size"))/1048576;
        if(GET(install,"downloaded"))snprintf(size,sizeof size,"%.1f / %.1f MiB",json_number_value(GET(install,"downloaded"))/1048576,total);
        else snprintf(size,sizeof size,"%.1f MiB",total);
        pair(str(install,"state"),size);
        if(!strcmp(str(install,"state"),"downloading"))note("Return to the list and press Y for progress.",FADED);
    }
    if(p->kind==READ_VOICES)pair("Voice",o->label);
    note(str(m,"description"),PLAIN);gap();namesLine("Languages",GET(m,"languages"),NULL);
}
static void voicePick(Page *p,int code,int arg){
    json_t *m=p->args;
    switch(code){
    case W_BACK:previousPage();break;
    case RD_PROVIDER:showPage(READ_PROVIDER,NULL);break;
    case RD_PROVIDER_USE:
        if(speechProvider!=arg){speechModel[0]=speechVoice[0]=0;speechLocalSpeed=false;}
        speechProvider=arg;savePreferences();previousPage();break;
    case RD_CODE:speechIncludeCode=!speechIncludeCode;savePreferences();break;
    case RD_CATALOG:fetchPage(READ_CATALOG,voiceCatalogs[speechProvider],json_object());break;
    case RD_MODEL:
        m=json_array_get(GET(p->data,"models"),arg);
        if(m&&*str(m,"id"))showPage(READ_VOICES,json_incref(m));
        break;
    case RD_USE:{
        Page *list=parentKind(READ_CATALOG);if(!list)return;
        const char *id=arg<0?"":json_string_value(json_array_get(GET(m,"voices"),arg));
        if(!id||strlen(id)>=sizeof speechVoice||strlen(str(m,"id"))>=sizeof speechModel){strcpy(status,"Invalid model or voice");return;}
        COPY(speechVoice,id);COPY(speechModel,str(m,"id"));
        speechLocalSpeed=json_is_false(GET(GET(m,"speedAppliedByProvider")?m:list->data,"speedAppliedByProvider"));
        savePreferences();previousPage();previousPage();strcpy(status,"Voice selected");break;
    }
    case RD_INSTALL:case RD_ABORT:case RD_REMOVE:{
        if(speechProvider||!*str(m,"id"))return;
        const char *url=code==RD_INSTALL?"/api/voice/synthesis/local/models/download":
            code==RD_ABORT?"/api/voice/synthesis/local/models/cancel":"/api/voice/synthesis/local/models/remove";
        char detail[384];snprintf(detail,sizeof detail,"%.160s\n%.1f MiB on %.90s\n\nThis changes speech resources for this machine.",
            str(m,"name"),json_number_value(GET(GET(m,"install"),"size"))/1048576,hosts[current].name);
        confirmWrite(url,json_pack("{s:s}","modelId",str(m,"id")),code==RD_INSTALL?"Download model":
            code==RD_ABORT?"Cancel download":"Remove model",hosts[current].name,detail,false);break;
    }
    case RD_APPROVE:
        if(p->kind==READ_SEND&&speechProvider&&NUM(m,"provider")==speechProvider){
            json_incref(m);previousPage();speakMessage(str(m,"text"),str(m,"label"));json_decref(m);renderPage();
        }
        break;
    }
}
static void voiceSaved(const Remote *r){
    Page *list=parentKind(READ_CATALOG);if(!list)return;
    if(strstr(r->tag,"/remove")&&!strcmp(speechModel,str(r->args,"modelId"))){
        speechModel[0]=speechVoice[0]=0;speechLocalSpeed=false;savePreferences();
    }
    while(currentPage()!=list)popPage();
    json_decref(list->data);list->data=json_incref(r->value);
    sel=list->selection;listY=list->y;renderPage();
}
