/* Scope-aware host administration. Provider ids come from the selected
   host. Session identifiers, private callback URLs and passwords are never
   displayed in a generic JSON inspector or placed in persistent settings. */
enum { AC_BACK=1500,AC_PROVIDERS,AC_PERMISSIONS,AC_ACCESS,AC_SETTINGS,AC_GATEWAY,AC_RESOURCES,AC_INSTANCE,AC_AUTH,
    AC_PROVIDER_EDIT,AC_PROVIDER_ADD,AC_PROVIDER_NAME,AC_PROVIDER_ENABLE,AC_PROVIDER_USAGE,AC_PROVIDER_REMOVE,
    AC_PROVIDER_NEW,AC_REFRESH,AC_METHOD,AC_LOGIN,AC_LOGOUT,AC_FORGET,AC_CANCEL,AC_CONSENT,AC_RESPONSE,AC_QR,
    AC_CALLBACK,AC_SESSION,AC_DEVICE,AC_INVITE,AC_REVOKE,AC_APPROVE,AC_SECTION,AC_FIELD,AC_VALUE,AC_RESET,
    AC_SERVICE,AC_MCP_START,AC_MCP_END,AC_KEY,AC_TRUST };
static bool accountPage(int kind){return kind>=PREF_ACCOUNT&&kind<=DISPLAY_QR;}
static json_t *hostPermissions(json_t *v){
    return GET(v,"permissions")?GET(v,"permissions"):GET(v,"scopes");
}
static bool hostRight(const char *scope){
    Page *root=parentKind(PREF_ACCOUNT);if(!root)return false;
    json_t *v=root->data;
    if(inList(hostPermissions(v),scope))return true;
    return !GET(v,"permissions")&&inList(GET(v,"scopes"),"orchestration:operate")&&
           (!strcmp(scope,"providers:manage")||!strcmp(scope,"settings:write"));
}
static const char *providerTitle(json_t *v){return orText(str(v,"displayName"),str(v,"instanceId"));}
static const char *clientTitle(json_t *row){
    json_t *c=GET(row,"client");
    return orText(str(c,"label"),orText(str(c,"os"),orText(str(c,"deviceType"),orText(str(row,"label"),"Device"))));
}
static const char *signInUrl(json_t *v){return orText(str(GET(v,"interaction"),"url"),str(v,"authorizationUrl"));}
static json_t *currentProvider(void){
    Page *p=parentKind(HOST_INSTANCE);
    return p?p->args:NULL;
}
static json_t *providerArgs(void){return json_pack("{s:s}","instanceId",str(currentProvider(),"instanceId"));}
#include "host-settings.h"
#include "provider-pages.h"
static const char *accessArray(int code){
    return code==AC_SESSION?"clientSessions":code==AC_DEVICE?"connectDevices":"pairingLinks";
}
static void accessRows(Page *p){
    json_t *a=p->args,*d=p->data,*it;size_t i;
    if(p->kind==HOST_ACCESS){
        rowName(p,"Connected clients","");
        for(int code=AC_SESSION;code<=AC_INVITE;code++){
            EACH(GET(GET(d,"payload"),accessArray(code)),i,it){
                const char *state=code==AC_DEVICE?"Trusted":code==AC_INVITE?GET(it,"connectDeviceRequest")?"Waiting":"Link":
                    IS(it,"current")?"This 3DS":IS(it,"connected")?"Online":"Offline";
                const char *sub=code==AC_DEVICE?"T3 Connect device":code==AC_INVITE?"Pairing invitation":str(it,"method");
                option(code,(int)i,clientTitle(it),state,sub);
            }
        }
        if(!optionCount&&d)action(AC_BACK,"No active clients");
    }else{
        int type=NUM(a,"kind");json_t *it=GET(a,"item");
        rowName(p,type==AC_SESSION?"Client access":type==AC_INVITE?"Invitation":"Trusted device","");
        action(AC_BACK,"Back");
        if(IS(it,"current")||!hostRight("access:write"))return;
        if(type==AC_INVITE&&GET(it,"connectDeviceRequest"))action(AC_APPROVE,"Review device approval");
        action(AC_REVOKE,type==AC_INVITE?"Revoke invitation":type==AC_DEVICE?"Remove trusted device":"Revoke session");
    }
}
static void accountRows(Page *p){
    json_t *a=p->args,*d=p->data,*it;size_t i;
    if(p->kind>=HOST_GENERAL&&p->kind<=HOST_SETTING){hostRows(p);return;}
    if(providerPage(p->kind)){providerRows(p);return;}
    switch(p->kind){
    case PREF_ACCOUNT:
        rowName(p,"Host & accounts","");
        if(waiting()&&!d)break;
        action(AC_PROVIDERS,"Provider accounts");
        action(AC_SETTINGS,"Host settings");
        option(AC_PERMISSIONS,0,"This session",IS(d,"authenticated")?"Connected":"Check access",NULL);
        option(AC_ACCESS,0,"Connected clients",hostRight("access:read")?"":"Restricted",NULL);
        action(AC_GATEWAY,"MCP servers");
        action(AC_RESOURCES,"Host resources");
        break;
    case HOST_CLIENT:case HOST_ACCESS:accessRows(p);break;
    case HOST_PERMISSIONS:
        rowName(p,"This session","");
        EACH(hostPermissions(a),i,it)if(json_is_string(it))option(AC_BACK,0,json_string_value(it),"Granted",NULL);
        if(!optionCount)action(AC_BACK,"No permissions reported");
        break;
    case HOST_GATEWAY:
        rowName(p,"MCP servers","");
        EACH(GET(d,"servers"),i,it)option(AC_SERVICE,i,str(it,"name"),str(it,"signIn"),str(it,"unavailable"));
        if(!optionCount&&d)action(AC_BACK,"No servers listed");
        break;
    case HOST_SERVICE:
        rowName(p,str(a,"name"),"");action(AC_BACK,"Back");
        if(!hostRight("providers:manage"))break;
        if(!strcmp(str(a,"signIn"),"signed-out"))action(AC_MCP_START,"Sign in");
        else if(!strcmp(str(a,"signIn"),"signed-in"))action(AC_MCP_END,"Sign out");
        break;
    case HOST_MCP_LOGIN:
        rowName(p,"MCP sign-in","");action(AC_QR,"Show sign-in QR");action(AC_CALLBACK,"Enter return URL");action(AC_BACK,"Back");break;
    case DISPLAY_QR:
        rowName(p,str(a,"title"),"");
        option(AC_BACK,0,"Hide code","",str(a,"domain"));
        if(*str(a,"code"))option(AC_BACK,0,str(a,"code"),"Code",NULL);
        break;
    case HOST_RESOURCES:rowName(p,"Host resources","");action(AC_BACK,"Back");action(AC_REFRESH,"Refresh readings");break;
    }
}
static void hostSpace(const char *name,json_t *d,const char *freeKey,const char *totalKey){
    double total=json_number_value(GET(d,totalKey)),avail=json_number_value(GET(d,freeKey));
    if(total<=0)return;
    char buf[86];snprintf(buf,sizeof buf,"%.1f / %.1f GiB free",avail/1073741824.,total/1073741824.);pair(name,buf);
}
static void hostResources(json_t *d){
    if(!d)return;
    char label[32];
    snprintf(label,sizeof label,"%d cores",NUM(d,"cpuCount"));pair("CPU",label);
    if(json_is_number(GET(d,"cpuUtilization"))){
        snprintf(label,sizeof label,"%.1f%%",100*json_number_value(GET(d,"cpuUtilization")));pair("In use",label);
    }
    hostSpace("RAM",d,"availableMemoryBytes","totalMemoryBytes");
    json_t *v;size_t i;
    if(json_array_size(GET(d,"disks")))EACH(GET(d,"disks"),i,v){
        hostSpace(orText(str(v,"label"),orText(str(v,"mount"),"Disk")),v,"freeBytes","totalBytes");
    }else hostSpace("Disk",d,"diskFreeBytes","diskTotalBytes");
    gap();note("Y takes a fresh sample.",FADED);
}
static void accountText(Page *p){
    if(p->kind>=HOST_GENERAL&&p->kind<=HOST_SETTING){hostText(p);return;}
    if(providerPage(p->kind)){providerText(p);return;}
    json_t *a=p->args,*d=p->data,*v;Option *o=selectedOption();
    if(p->kind==HOST_RESOURCES){hostResources(d);return;}
    if(p->kind==PREF_ACCOUNT||p->kind==HOST_PERMISSIONS){
        if(p->kind==HOST_PERMISSIONS)d=a;
        note(hosts[current].name,EMPHASIS);pair("Method",str(d,"sessionMethod"));pair("Expires",str(d,"expiresAt"));gap();
        if(p->kind==HOST_PERMISSIONS){
            note("The permissions below were reported by this host. Pair again with a fresh code to request a different level.",PLAIN);return;
        }
        if(!o)return;
        if(o->code==AC_PROVIDERS)note("Review models, manage provider instances and connect or sign out of accounts.",PLAIN);
        if(o->code==AC_SETTINGS)note("Change defaults for this machine. Each setting has a separate confirmation.",PLAIN);
        if(o->code==AC_ACCESS)note(hostRight("access:read")?"Review trusted devices, sessions and pending pairings.":"Pair with Admin access to see other devices.",PLAIN);
        if(o->code==AC_PERMISSIONS)note("See what T3DS can do on this computer.",PLAIN);
        if(o->code==AC_GATEWAY)note("Check the MCP gateway and sign in to a server.",PLAIN);
        if(o->code==AC_RESOURCES)note("CPU, memory and disk usage on this computer.",PLAIN);
        if((o->code==AC_PROVIDERS||o->code==AC_GATEWAY)&&!hostRight("providers:manage")){
            gap();note("Provider changes need Settings access.",FADED);
        }
    }else if(p->kind==HOST_CLIENT||p->kind==HOST_ACCESS){
        if(p->kind==HOST_ACCESS){
            if(!o||o->code==AC_BACK)return;
            v=json_array_get(GET(GET(d,"payload"),accessArray(o->code)),o->arg);
        }else v=GET(a,"item");
        note(clientTitle(v),EMPHASIS);
        pair("App",str(GET(v,"client"),"browser"));pair("OS",str(GET(v,"client"),"os"));
        pair("Last seen",str(v,"lastConnectedAt"));pair("Expires",str(v,"expiresAt"));
        if(IS(v,"current"))note("This is your current session.",FADED);
        if(GET(v,"connectDeviceRequest")){
            note("Match this code on the other device before approval.",EMPHASIS);
            note(str(GET(v,"connectDeviceRequest"),"verificationCode"),PLAIN);
        }
        size_t i;json_t *it;EACH(hostPermissions(v),i,it)if(json_is_string(it))note(json_string_value(it),FADED);
    }else if(p->kind==HOST_GATEWAY||p->kind==HOST_SERVICE){
        if(p->kind==HOST_GATEWAY){
            pair("Gateway",onOff(IS(d,"enabled")));
            if(!o||o->code==AC_BACK)return;
            a=json_array_get(GET(d,"servers"),o->arg);
        }
        note(str(a,"name"),EMPHASIS);pair("Sign-in",str(a,"signIn"));note(str(a,"unavailable"),FADED);
    }else if(p->kind==HOST_MCP_LOGIN){
        note(str(a,"server"),EMPHASIS);gap();
        note("Scan with your phone. After sign-in, enter the final return URL. Keep the link private.",PLAIN);
    }
}
static void accessAction(Page *p,int code){
    int kind=NUM(p->args,"kind");json_t *v=GET(p->args,"item");
    if(!hostRight("access:write")||IS(v,"current"))return;
    if(kind==AC_SESSION&&!strcmp(str(v,"sessionId"),str(parentKind(PREF_ACCOUNT)->data,"sessionId")))return;
    bool approve=code==AC_APPROVE;
    const char *key=kind==AC_SESSION?"sessionId":kind==AC_DEVICE?"proofKeyThumbprint":"id";
    const char *path=kind==AC_SESSION?"/api/auth/clients/revoke":kind==AC_DEVICE?"/api/auth/connect-devices/revoke":
                     approve?"/api/auth/connect-devices/approve":"/api/auth/pairing-links/revoke";
    const char *check=str(GET(v,"connectDeviceRequest"),"verificationCode");
    if(!*str(v,key)||(approve&&(kind!=AC_INVITE||!*check)))return;
    char preview[400];
    if(approve)snprintf(preview,sizeof preview,"Only approve if this matches the code on the device you are pairing.\n\n%.256s",check);
    else COPY(preview,"This disconnects the selected client or invalidates its permission to connect. Pair again to restore access.");
    confirmWrite(path,json_pack("{s:s}",approve?"pairingLinkId":key,str(v,key)),
                 approve?"Approve device":"Revoke access",clientTitle(v),preview,false);
}
static void accountPick(Page *p,int code,int arg){
    if(code==AC_BACK){previousPage();return;}
    if(p->kind>=HOST_GENERAL&&p->kind<=HOST_SETTING){hostPick(p,code,arg);return;}
    if(providerPage(p->kind)){providerPick(p,code,arg);return;}
    json_t *a=p->args,*d=p->data,*v;
    switch(code){
    case AC_PROVIDERS:fetchPage(HOST_PROVIDERS,"server.getConfig",json_object());break;
    case AC_SETTINGS:fetchPage(HOST_GENERAL,"server.getSettings",json_object());break;
    case AC_PERMISSIONS:showPage(HOST_PERMISSIONS,json_incref(d));break;
    case AC_ACCESS:
        if(!hostRight("access:read")){strcpy(status,"Requires access:read");break;}
        fetchPage(HOST_ACCESS,"subscribeAuthAccess",json_object());break;
    case AC_SESSION:case AC_INVITE:case AC_DEVICE:
        v=json_array_get(GET(GET(d,"payload"),accessArray(code)),arg);
        if(v)showPage(HOST_CLIENT,json_pack("{s:i,s:O}","kind",code,"item",v));
        break;
    case AC_REVOKE:case AC_APPROVE:accessAction(p,code);break;
    case AC_RESOURCES:fetchPage(HOST_RESOURCES,"server.getHostResources",json_object());break;
    case AC_GATEWAY:fetchPage(HOST_GATEWAY,"mcpGateway.servers",json_object());break;
    case AC_SERVICE:
        v=json_array_get(GET(d,"servers"),arg);
        if(v)showPage(HOST_SERVICE,json_incref(v));
        break;
    case AC_MCP_START:case AC_MCP_END:
        confirmWrite(code==AC_MCP_START?"mcpGateway.signIn.start":"mcpGateway.signOut",json_pack("{s:s}","server",str(a,"name")),
                     code==AC_MCP_START?"Start sign-in":"Sign out",str(a,"name"),"Applies to this server on the selected host.",false);break;
    case AC_QR:showCode(str(a,"url"),"Sign in","");break;
    case AC_CALLBACK:
        if(!privateInput("Paste the MCP sign-in return URL"))break;
        if(browserURL(entry))confirmWrite("mcpGateway.signIn.complete",json_pack("{s:s,s:s}","server",str(a,"server"),"callbackUrl",entry),
            "Complete sign-in",str(a,"server"),"Send this private return URL to your paired host.",false);
        else strcpy(status,"Use an HTTP or HTTPS callback");
        wipeBytes(entry,sizeof entry);break;
    case AC_REFRESH:reloadPage();break;
    }
}
static void accountSaved(const Remote *r){
    previousPage();Page *p=currentPage();if(!p)return;
    if(providerPage(p->kind)){providerSaved(p,r);return;}
    if(p->kind==HOST_SETTING){
        json_object_update(hostData(),GET(r->args,"patch"));previousPage();
        strcpy(status,"Host setting saved");return;
    }
    if(p->kind==HOST_CLIENT){
        bool ok=IS(r->value,"approved")||IS(r->value,"revoked");previousPage();reloadPage();
        COPY(status,ok?"Access updated":"No change. Check the client list");return;
    }
    if(!strcmp(r->tag,"mcpGateway.signIn.start")){
        if(!browserURL(str(r->value,"authorizationUrl"))){strcpy(status,"No sign-in link returned");return;}
        showPage(HOST_MCP_LOGIN,json_pack("{s:s,s:s}","server",str(r->args,"server"),"url",str(r->value,"authorizationUrl")));return;
    }
    if(p->kind==HOST_MCP_LOGIN)previousPage();
    if(currentPage()&&currentPage()->kind==HOST_SERVICE)previousPage();
    reloadPage();
}
