static bool providerPage(int kind){
    return kind==HOST_PROVIDERS||kind==HOST_INSTANCE||kind==HOST_AUTH||
           kind==HOST_PROVIDER_ADD||kind==HOST_PROVIDER_EDIT;
}
static bool providerActive(json_t *d){
    const char *phase=str(d,"phase");
    return !strcmp(phase,"waiting")||!strcmp(phase,"starting")||!strcmp(phase,"verifying");
}
static bool providerSlug(const char *id){
    return *id&&strlen(id)<=64&&strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ",*id)&&
        !id[strspn(id,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")];
}
static json_t *providerConfig(Page *p){return GET(GET(p->data,"providerInstances"),str(currentProvider(),"instanceId"));}
static bool providerEditable(json_t *cfg){
    size_t i;json_t *e;
    EACH(GET(cfg,"environment"),i,e)if(IS(e,"valueRedacted")||IS(e,"sensitive"))return false;
    return !cfg||json_is_object(cfg);
}
static void providerRows(Page *p){
    json_t *a=p->args,*d=p->data,*it,*provider=currentProvider();size_t i;
    if(p->kind==HOST_PROVIDERS){
        rowName(p,"Provider accounts","");
        EACH(GET(d,"providers"),i,it){
            if(!*str(it,"instanceId"))continue;
            const char *label=orText(str(GET(it,"auth"),"status"),str(it,"status"));
            option(AC_INSTANCE,i,providerTitle(it),json_is_false(GET(it,"enabled"))?"Disabled":label,str(it,"instanceId"));
        }
        if(hostRight("providers:manage")&&d)action(AC_PROVIDER_ADD,"Add provider instance");
        if(d)action(AC_REFRESH,"Refresh providers");
    }else if(p->kind==HOST_INSTANCE){
        rowName(p,providerTitle(a),"");
        if(hostRight("providers:manage")){
            if(IS(GET(a,"setup"),"canAuthenticate")||IS(GET(a,"auth"),"canLogout"))action(AC_AUTH,"Sign-in & accounts");
            action(AC_PROVIDER_EDIT,"Provider settings");
        }
        action(AC_REFRESH,"Refresh provider");
        action(AC_BACK,"Back");
    }else if(p->kind==HOST_PROVIDER_ADD){
        rowName(p,"Choose a driver","");
        EACH(GET(a,"providers"),i,it){
            const char *driver=str(it,"driver");bool seen=false;
            for(int j=0;j<optionCount;j++)if(!strcmp(options[j].label,driver))seen=true;
            if(!seen&&providerSlug(driver))option(AC_PROVIDER_NEW,i,driver,"",providerTitle(it));
        }
    }else if(p->kind==HOST_PROVIDER_EDIT){
        rowName(p,"Provider settings","");if(!d)return;
        json_t *cfg=providerConfig(p);
        if(providerEditable(cfg)){
            action(AC_PROVIDER_NAME,"Change display name");
            action(AC_PROVIDER_ENABLE,IS(provider,"enabled")?"Disable provider":"Enable provider");
            option(AC_PROVIDER_USAGE,0,"Usage access",orText(str(cfg,"usageAccess"),"Unset"),"Allow or deny local usage reads");
        }else action(AC_BACK,"Edit protected values on host");
        if(cfg&&strcmp(str(provider,"driver"),str(provider,"instanceId")))action(AC_PROVIDER_REMOVE,"Remove instance");
    }else{
        rowName(p,"Provider sign-in","");
        if(!d)return;
        if(!*str(d,"instanceId")||strcmp(str(d,"instanceId"),str(a,"instanceId"))){action(AC_BACK,"Unexpected sign-in state");return;}
        if(providerActive(d)){
            json_t *interaction=GET(d,"interaction");const char *type=str(interaction,"type");
            bool consent=!strcmp(type,"browser")&&IS(interaction,"requiresConsent");
            if(consent)action(AC_CONSENT,"Approve browser sign-in");
            if(*signInUrl(d)&&!consent)action(AC_QR,"Show sign-in QR");
            if(IS(interaction,"acceptsCallback")&&!consent)action(AC_CALLBACK,"Enter return URL");
            if(!strcmp(type,"credentials"))action(AC_RESPONSE,"Enter credentials privately");
            if(!strcmp(type,"terminal"))action(AC_RESPONSE,"Respond to prompt");
            action(AC_REFRESH,"Check sign-in");
            if(*str(d,"flowId"))action(AC_CANCEL,"Cancel sign-in");
        }else{
            EACH(GET(d,"methods"),i,it){
                option(AC_METHOD,i,str(it,"name"),str(it,"type"),str(it,"accountEmail"));
                if(IS(it,"canRemove"))option(AC_FORGET,i,"Remove account","",str(it,"accountEmail"));
            }
            if(!json_array_size(GET(d,"methods")))action(AC_LOGIN,"Start sign-in");
            if(IS(GET(provider,"auth"),"canLogout")||!strcmp(str(d,"phase"),"succeeded")||
               !strcmp(str(GET(provider,"auth"),"status"),"authenticated"))action(AC_LOGOUT,"Sign out");
        }
    }
}
static void providerSummary(json_t *v){
    if(!v)return;
    note(providerTitle(v),EMPHASIS);pair("Driver",str(v,"driver"));pair("Status",str(v,"status"));
    pair("Version",str(v,"version"));pair("Account",str(GET(v,"auth"),"status"));
    if(!strcmp(str(GET(v,"auth"),"status"),"authenticated"))pair("Email",str(GET(v,"auth"),"email"));
    countPair("Models",(int)json_array_size(GET(v,"models")));
    countPair("Skills",(int)json_array_size(GET(v,"skills")));
    if(!hostRight("providers:manage")){gap();note("Pair with Settings access for provider control.",FADED);}
}
static void providerText(Page *p){
    Option *o=selectedOption();json_t *d=p->data;
    if(p->kind==HOST_PROVIDERS){
        if(!o)return;
        if(o->code==AC_INSTANCE)providerSummary(json_array_get(GET(d,"providers"),o->arg));
        else if(o->code==AC_PROVIDER_ADD)note("Give an existing driver a separate name and sign-in.",PLAIN);
        else note("Ask the host to check providers and their available models.",PLAIN);
    }else if(p->kind==HOST_INSTANCE)providerSummary(p->args);
    else if(p->kind==HOST_PROVIDER_ADD){
        note("Add an account",EMPHASIS);gap();
        note("Choose an installed driver. Assign a unique ID using letters, numbers, underscores or dashes. Sign in after creation.",PLAIN);
    }else if(p->kind==HOST_PROVIDER_EDIT){
        note(providerTitle(currentProvider()),EMPHASIS);
        pair("Instance",str(currentProvider(),"instanceId"));
        gap();
        if(!providerEditable(providerConfig(p)))note("This instance has protected configuration. Make changes on the host.",FADED);
        else note("Only the selected provider changes. Other clients on this host share these settings.",PLAIN);
        if(o&&o->code==AC_PROVIDER_USAGE)note("Allowing access lets T3 read the provider's local usage and sign-in.",FADED);
    }else{
        note(providerTitle(currentProvider()),EMPHASIS);
        pair("Sign-in",str(d,"phase"));pair("Expires",str(d,"expiresAt"));gap();
        json_t *interaction=GET(d,"interaction");
        if(!strcmp(str(interaction,"type"),"terminal"))machineHistory(str(interaction,"output"));
        else if(providerActive(d)){
            note("Use the provider's sign-in page and come back here. Y checks progress.",PLAIN);
            if(*str(interaction,"userCode")){gap();note("Device code",FADED);note(str(interaction,"userCode"),EMPHASIS);}
        }else if(o&&o->code==AC_METHOD)note(str(json_array_get(GET(d,"methods"),o->arg),"description"),PLAIN);
        else if(!strcmp(str(d,"phase"),"failed"))note("Sign-in failed. Check this account on the host.",REMOVED);
        else note("Credentials go to the selected host over Tailscale. No copy is saved to SD.",FADED);
    }
}
static void changeInstance(Page *p,int code,int arg){
    if(!hostRight("providers:manage"))return;
    json_t *provider=currentProvider(),*cfg=providerConfig(p),*next=NULL;
    const char *id=str(provider,"instanceId"),*driver=str(provider,"driver"),*operation="upsert",*name="";
    char summary[250]={0},newId[65];
    if(code==AC_PROVIDER_NEW){
        provider=json_array_get(GET(p->args,"providers"),arg);driver=str(provider,"driver");
        if(!singleEntry("Unique provider ID","",64))return;
        if(!providerSlug(entry)){strcpy(status,"Start with a letter. Use letters, digits, - or _");return;}
        COPY(newId,entry);id=newId;
        size_t i;json_t *v;
        EACH(GET(p->args,"providers"),i,v)if(!strcmp(str(v,"instanceId"),id)){strcpy(status,"ID in use");return;}
        /* The new id is also the initial label. Rename it in settings. */
        operation="create";name="Add provider";
        next=json_pack("{s:s,s:s,s:b}","driver",driver,"displayName",id,"enabled",1);
        snprintf(summary,sizeof summary,"%.80s\nDriver   %.64s",id,driver);
    }else if(code==AC_PROVIDER_REMOVE){
        if(!cfg||!strcmp(driver,id))return;
        operation="remove";name="Remove instance";COPY(summary,"Remove this instance from the host. Threads may lose their selected provider.");
    }else{
        if(!providerEditable(cfg)||!*driver||!*id)return;
        if(code==AC_PROVIDER_NAME&&!singleEntry("Provider display name",providerTitle(provider),80))return;
        next=cfg?json_deep_copy(cfg):json_pack("{s:s}","driver",driver);
        if(code==AC_PROVIDER_NAME){name="Rename provider";putString(next,"displayName",entry);COPY(summary,entry);}
        else if(code==AC_PROVIDER_ENABLE){
            name=IS(provider,"enabled")?"Disable provider":"Enable provider";putFlag(next,"enabled",!IS(provider,"enabled"));
            COPY(summary,"Applies to all projects using this instance.");
        }else{
            bool enable=strcmp(str(cfg,"usageAccess"),"allowed")!=0;
            name=enable?"Allow usage access":"Deny usage access";
            putString(next,"usageAccess",enable?"allowed":"denied");
            COPY(summary,"Changes access to this provider's local usage data and sign-in.");
        }
    }
    json_t *mutation=json_pack("{s:s,s:s}","operation",operation,"instanceId",id);
    if(next)json_object_set_new(mutation,"instance",next);
    confirmWrite("server.updateSettings",json_pack("{s:{},s:o}","patch","providerInstanceMutation",mutation),
                 name,id,summary,false);
}
/* Settings are shared with the desktop. Compare just the affected fields
   so an unrelated change on the host does not block the user's edit. */
static void checkHostSettings(Page *p,const Remote *r){
    json_t *mutation=GET(p->args,"providerInstanceMutation"),*patch=GET(p->args,"patch");
    bool match=!r->error[0]&&json_is_object(r->value);
    if(mutation){
        Page *edit=parentKind(HOST_PROVIDER_EDIT);
        const char *id=str(mutation,"instanceId");
        bool creating=!strcmp(str(mutation,"operation"),"create");
        json_t *cfgs=GET(r->value,"providerInstances"),*now=GET(cfgs,id);
        if(!json_is_object(cfgs)||!*id)match=false;
        if(creating)match=match&&!now;
        else if(!edit||!edit->data||strcmp(id,str(currentProvider(),"instanceId"))||
                (now!=providerConfig(edit)&&!json_equal(now,providerConfig(edit))))match=false;
    }else{
        const char *key;json_t *ignored;
        if(!hostData()||!json_object_size(patch))match=false;
        json_object_foreach(patch,key,ignored)
            if(GET(hostData(),key)!=GET(r->value,key)&&!json_equal(GET(hostData(),key),GET(r->value,key)))match=false;
    }
    if(!match){
        p->mode=1;sel=0;
        COPY(p->error,r->error[0]?"Could not verify settings. Nothing saved.":"Settings changed on the host. Refresh before editing.");
    }else{
        p->mode=3;request(p->command,json_incref(p->args),true);
    }
    renderPage();
}
static json_t *authResponse(json_t *interaction){
    const char *type=str(interaction,"type");
    if(!strcmp(type,"browser"))return json_pack("{s:s,s:s}","type","browser","action","accept");
    if(!strcmp(type,"terminal")){
        if(!privateInput("Response for this sign-in prompt"))return NULL;
        size_t n=strlen(entry);
        if(n+1>=sizeof entry){wipeBytes(entry,sizeof entry);return NULL;}
        entry[n]='\r';entry[n+1]=0;
        json_t *q=json_pack("{s:s,s:s}","type","terminal","data",entry);
        wipeBytes(entry,sizeof entry);return q;
    }
    if(strcmp(type,"credentials")||!json_array_size(GET(interaction,"fields")))return NULL;
    json_t *values=json_object(),*v;size_t i;
    EACH(GET(interaction,"fields"),i,v){
        const char *label=orText(str(v,"label"),"Provider credential");
        if(!*str(v,"name")||!privateInput(label)){json_decref(values);return NULL;}
        putString(values,str(v,"name"),entry);wipeBytes(entry,sizeof entry);
    }
    return json_pack("{s:s,s:o}","type","credentials","values",values);
}
static void providerPick(Page *p,int code,int arg){
    json_t *d=p->data,*q,*v;
    if(code==AC_INSTANCE){
        v=json_array_get(GET(d,"providers"),arg);
        if(v)showPage(HOST_INSTANCE,json_incref(v));
        return;
    }
    if(code==AC_REFRESH){
        if(p->kind==HOST_AUTH){reloadPage();return;}
        q=p->kind==HOST_INSTANCE?providerArgs():json_object();putFlag(q,"fresh",true);putFlag(q,"refreshModels",true);
        confirmWrite("server.refreshProviders",q,"Refresh providers",hosts[current].name,"Check providers and rediscover models. This can start provider sessions.",false);
        return;
    }
    if(!hostRight("providers:manage")){strcpy(status,"Requires providers:manage");return;}
    if(code==AC_PROVIDER_ADD){showPage(HOST_PROVIDER_ADD,json_incref(d));return;}
    if(code==AC_PROVIDER_EDIT){fetchPage(HOST_PROVIDER_EDIT,"server.getSettings",json_object());return;}
    if(p->kind==HOST_PROVIDER_ADD||p->kind==HOST_PROVIDER_EDIT){changeInstance(p,code,arg);return;}
    if(code==AC_AUTH){fetchPage(HOST_AUTH,"provider.auth.subscribe",providerArgs());return;}
    if(p->kind!=HOST_AUTH||strcmp(str(d,"instanceId"),str(p->args,"instanceId")))return;
    json_t *interaction=GET(d,"interaction");
    if(code==AC_QR){showCode(signInUrl(d),"Provider sign-in",str(interaction,"userCode"));return;}
    const char *tag=NULL,*name="",*text="",*flow=str(d,"flowId");q=providerArgs();
    if(code==AC_LOGOUT){
        tag="provider.auth.logout";name="Sign out";text="Other clients on this host may need to sign in again.";
    }else if(code==AC_METHOD||code==AC_LOGIN||code==AC_FORGET){
        v=json_array_get(GET(d,"methods"),arg);
        if(code!=AC_LOGIN)putString(q,"methodId",str(v,"id"));
        tag=code==AC_FORGET?"provider.auth.removeMethod":"provider.auth.start";
        name=code==AC_FORGET?"Remove account":"Start provider sign-in";
        text=code==AC_FORGET?str(v,"accountEmail"):orText(str(v,"name"),"Use the default sign-in method.");
    }else if(*flow){
        putString(q,"flowId",flow);
        if(code==AC_CANCEL){tag="provider.auth.cancel";name="Cancel sign-in";text="End this pending sign-in.";}
        else if(code==AC_CALLBACK){
            if(privateInput("Return URL from the provider")){
                if(browserURL(entry)){putString(q,"callbackUrl",entry);tag="provider.auth.complete";}
                else strcpy(status,"Use an HTTP or HTTPS callback");
                wipeBytes(entry,sizeof entry);
            }
            name="Complete sign-in";text="Send the private return URL to this provider.";
        }else if(*str(interaction,"id")){
            v=authResponse(interaction);
            if(v){
                putString(q,"interactionId",str(interaction,"id"));json_object_set_new(q,"response",v);
                name=code==AC_CONSENT?"Allow sign-in":"Submit response";
                tag="provider.auth.respond";text="Continue this sign-in on your selected host.";
            }
        }
    }
    if(tag)confirmWrite(tag,q,name,providerTitle(currentProvider()),text,false);
    else json_decref(q);
}
static void providerSaved(Page *p,const Remote *r){
    if(p->kind==HOST_AUTH){
        if(strcmp(str(r->value,"instanceId"),str(p->args,"instanceId"))){reloadPage();return;}
        json_decref(p->data);p->data=json_incref(r->value);sel=listY=p->scroll=0;renderPage();
        if(!providerActive(p->data)){
            json_t *info=GET(currentProvider(),"auth");
            if(!strcmp(r->tag,"provider.auth.logout"))putString(info,"status","unauthenticated");
            else if(!strcmp(str(p->data,"phase"),"succeeded"))putString(info,"status","authenticated");
        }
        return;
    }
    while(currentPage()&&currentPage()->kind!=HOST_PROVIDERS)previousPage();
    if(currentPage())reloadPage();
}
