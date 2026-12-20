/* Pair directly to a running T3 Code server. The browser simulator has
   no camera, no transport and never accepts a real pairing credential. */
enum { ENV_BACK=7100,ENV_SCAN,ENV_MANUAL,ENV_NAME,ENV_ADDRESS,ENV_CONFIRM,ENV_FORGET,ENV_SWITCH,ENV_RIGHTS };
#ifdef T3DS_SIM
static bool scanPairingQr(char *out,size_t cap){
    snprintf(out,cap,"http://100.64.0.3:3773/pair#token=sample-only");return true;
}
#endif
static bool environmentPage(const Page *p){
    return p->kind==CONNECTION_INFO||p->kind==PAIR_ADD||p->kind==PAIR_DROP||p->kind==PAIR_CHECK;
}
static void showEnvironments(void){
    if(view!=OVERLAY)enterOverlay();
    stopRemote();clearPages();panel=MACHINES;sel=current;listY=0;detail=false;
    build();ensureVisible();
}
static void addEnvironment(void){
    if(count==8){strcpy(status,"Eight saved. Forget a paired host first");return;}
    discardPairing();
    showPage(PAIR_ADD,NULL);
}
static void manageEnvironment(int host){
    if(host>=0&&host<count)showPage(CONNECTION_INFO,json_pack("{s:i}","host",host));
}
static int pairedSlot(void){
    for(int i=0;i<count;i++)if(hosts[i].paired&&hosts[i].port==pairing.host.port&&
            !strcmp(hosts[i].ip,pairing.host.ip))return i;
    return count;
}
static void environmentRows(Page *p){
    if(p->kind==PAIR_ADD){
        rowName(p,"Add environment","Scan QR");
        action(ENV_SCAN,"Scan pairing QR");
#ifndef T3DS_SIM
        action(ENV_MANUAL,"Enter a pairing code");
#endif
        action(ENV_BACK,"Cancel");
    }else if(p->kind==PAIR_CHECK){
        rowName(p,"Review pairing","");
        action(ENV_BACK,"Cancel");
        if(pairing.bearer[0])action(ENV_CONFIRM,"Retry saving to SD");
        else if(pairing.code[0]){
            if(pairing.pending)action(ENV_CONFIRM,"Check approval");
            else{
                char addr[40]="Set address";
                if(pairing.host.port)snprintf(addr,sizeof addr,"%s:%u",pairing.host.ip,pairing.host.port);
                option(ENV_ADDRESS,0,"Tailscale",addr,NULL);
                option(ENV_NAME,0,"Name",pairing.host.name,NULL);
                if(pairing.host.port)action(ENV_CONFIRM,pairedSlot()==count?"Pair & switch":"Replace session & switch");
                option(ENV_RIGHTS,0,"Permissions",pairing.rights==2?"Admin":pairing.rights?"Settings":"Standard",NULL);
            }
        }
    }else{
        int index=NUM(p->args,"host");Host *h=&hosts[index];
        if(p->kind==PAIR_DROP){
            rowName(p,"Forget environment","");
            action(ENV_BACK,"Cancel");action(ENV_FORGET,"Forget on this 3DS");return;
        }
        rowName(p,h->name,"");
        if(index!=current)action(ENV_SWITCH,"Switch environment");
        if(h->paired){
            action(ENV_NAME,"Rename on this 3DS");
            action(ENV_FORGET,"Forget environment");
        }
        action(ENV_BACK,"Back");
    }
}
static void environmentText(Page *p){
    if(p->kind==PAIR_ADD){
        note("Connect another machine",EMPHASIS);gap();
        note("On your computer, open the T3 pairing QR or run t3 pair.",PLAIN);gap();
        note("Use the Tailscale IP and T3 port of that same computer.",PLAIN);gap();
#ifdef T3DS_SIM
        note("Demo only. Scan uses a sample QR.",FADED);
#else
        note("You can check the address before connecting.",FADED);
#endif
        return;
    }
    bool check=p->kind==PAIR_CHECK;
    Host *h=check?&pairing.host:&hosts[NUM(p->args,"host")];
    char addr[48];snprintf(addr,sizeof addr,"%s:%u",h->ip,h->port);
    note(h->name,EMPHASIS);
    if(h->port)note(addr,PLAIN);
    if(p->kind==PAIR_DROP){
        gap();note("Remove this session from the SD card?",PLAIN);gap();
        note("This leaves the machine and other devices alone. To revoke access, use T3 on the host.",FADED);
    }else if(check){
        gap();
        if(p->error[0]||pairing.bearer[0])return;
        if(pairing.pending){
            note("Approve this connection on the host, then choose Check approval.",EMPHASIS);
        }else if(!h->port){
            if(*pairing.origin)pair("QR host",pairing.origin);
            note("Enter this machine's Tailscale IPv4 and direct T3 HTTP port.",PLAIN);
            note("Example   100.64.0.3:3773",FADED);
        }else{
            note("Verify this is your T3 server before pairing.",PLAIN);gap();
            note("Allows chat, reviews, file edits, terminal and previews.",PLAIN);
            if(pairing.rights)note("Also requests provider and host settings control.",EMPHASIS);
            if(pairing.rights==2)note("Can manage access and revoke other devices.",REMOVED);
            gap();
            note("The SD card stores the session unencrypted.",FADED);
        }
    }else{
        gap();note(h->paired?"Paired with T3 Code":"Configured on the SD card",PLAIN);
        if(h->expires){
            char date[48]={0};
            struct tm *tm=gmtime(&h->expires);
            if(tm&&strftime(date,sizeof date,"%d %b %Y",tm))pair("Expires",date);
        }
        if(!h->paired)note("Edit direct.cfg and live.cfg to change this connection.",FADED);
        else note("Pair again with the same address to renew this session.",FADED);
    }
}
static bool askAddress(void){
    char old[32]="";
    if(pairing.host.port)snprintf(old,sizeof old,"%s:%u",pairing.host.ip,pairing.host.port);
    if(!keyboard("Tailscale IPv4:port",old))return false;
    if(!addressPort(entry,&pairing.host)){
        strcpy(status,"Use 100.64.0.0/10 and a port");return false;
    }
    return true;
}
#ifndef T3DS_SIM
static bool enterPairingCode(void){
    SwkbdState kb;swkbdInit(&kb,SWKBD_TYPE_NORMAL,2,512);
    swkbdSetHintText(&kb,"T3 pairing code");
    swkbdSetButton(&kb,SWKBD_BUTTON_RIGHT,"Next",true);
#ifdef __3DS__
    swkbdSetPasswordMode(&kb,SWKBD_PASSWORD_HIDE);
#endif
    bool ok=swkbdInputText(&kb,pairing.code,sizeof pairing.code)==SWKBD_BUTTON_RIGHT&&
            validCredential(pairing.code,sizeof pairing.code);
    wipeBytes(&kb,sizeof kb);
    if(!ok)discardPairing();
    return ok;
}
#endif
#if !defined(T3DS_SIM) || defined(T3DS_TEST_HTTP)
static void exchangePairing(Page *p){
    static const char prefix[]="grant_type=urn:ietf:params:oauth:grant-type:token-exchange"
        "&subject_token_type=urn:t3:params:oauth:token-type:environment-bootstrap"
        "&requested_token_type=urn:ietf:params:oauth:token-type:access_token"
        "&client_label=T3DS&client_os=Nintendo+3DS&client_device_type=mobile"
        "&scope=orchestration:read+orchestration:operate+diagnostics:read+source-control:write+"
        "filesystem:read+filesystem:write+terminal:read+terminal:operate+preview:operate";
    char form[sizeof prefix+sizeof pairing.code*3+160];
    int written=snprintf(form,sizeof form,"%s%s%s&subject_token=",prefix,
            pairing.rights?"+providers:manage+settings:write":"",
            pairing.rights==2?"+access:read+access:write":"");
    if(written<0||(size_t)written>=sizeof form-3*strlen(pairing.code)){strcpy(p->error,"Pairing request too long");return;}
    char *end=form+written;
    const char *hex="0123456789ABCDEF";
    for(unsigned char *s=(unsigned char*)pairing.code;*s;s++){
        *end++='%';*end++=hex[*s>>4];*end++=hex[*s&15];
    }
    *end=0;
    int code;
    pendingLabel="Pairing with T3";pendingSince=osGetTime();cancellable=pendingVisible=cancelled=false;
    json_t *v=mobileHttp(&pairing.host,NULL,form,&code);
    pendingLabel=NULL;wipeBytes(form,sizeof form);
    const char *key=str(v,"access_token");
    pairing.pending=!strcmp(str(v,"code"),"connect_approval_pending");
    if(code==200&&!strcmp(str(v,"token_type"),"Bearer")&&validCredential(key,sizeof pairing.bearer)){
        strcpy(pairing.bearer,key);
        int ttl=NUM(v,"expires_in");
        if(ttl>0)pairing.host.expires=time(NULL)+ttl;
    }else if(!pairing.pending){
        COPY(p->error,!code?"No response. Check Tailscale, the port and the pairing code.":
            code==401||code==403?"Pairing declined or expired. Get a fresh code on the host.":
            "Pairing failed. Check the T3 address and use a new code.");
    }
    if(!pairing.pending)wipeBytes(pairing.code,sizeof pairing.code);
    json_decref(v);
}
#endif
static void saveEnvironment(Page *p){
    int i=pairedSlot();
    if(i>=8||!pairing.host.port||!isTailAddress(pairing.host.ip))return;
    if(!pairing.bearer[0]){
        if(!pairing.code[0])return;
#ifdef T3DS_SIM
        strcpy(pairing.bearer,"offline");wipeBytes(pairing.code,sizeof pairing.code);
#else
        exchangePairing(p);
#endif
    }
    p->scroll=0;sel=listY=0;
    if(!pairing.bearer[0])return;
    if(!savePaired(i,&pairing.host,pairing.bearer)){
        COPY(p->error,"Could not save. Check the SD card and retry.");return;
    }
    hosts[i]=pairing.host;strcpy(liveKeys[i],pairing.bearer);
    if(i==count)count++;
    loadHost(i);
}
static void environmentPick(Page *p,int code,int delta){
    if(delta)return;
    int i=NUM(p->args,"host");
    if(code==ENV_RIGHTS){pairing.rights=(pairing.rights+1)%3;return;}
    if(code==ENV_BACK){previousPage();return;}
    if(code==ENV_SWITCH){switchHost(i);return;}
    if(code==ENV_SCAN||code==ENV_MANUAL||code==-1){
        discardPairing();
        if(code==ENV_MANUAL){
#ifndef T3DS_SIM
            if(!enterPairingCode())return;
#else
            return;
#endif
        }else{
            char link[2049]={0};bool scanned=scanPairingQr(link,sizeof link);
            bool ok=scanned&&readPairingLink(link);
            wipeBytes(link,sizeof link);
            if(!ok){if(scanned)strcpy(status,"Use a T3 Code pairing QR");return;}
        }
        pairing.host.paired=true;
        if(!*pairing.host.name)snprintf(pairing.host.name,sizeof pairing.host.name,"T3 host %d",count+1);
        showPage(PAIR_CHECK,NULL);return;
    }
    if(code==ENV_CONFIRM){saveEnvironment(p);return;}
    if(code==ENV_ADDRESS){askAddress();return;}
    if(code==ENV_NAME){
        Host h=p->kind==PAIR_CHECK?pairing.host:hosts[i];
        if(!keyboard("Environment name",h.name))return;
        COPY(h.name,entry);
        if(h.name[0]==' '){strcpy(status,"Start with a letter or number");return;}
        if(p->kind==PAIR_CHECK)pairing.host=h;
        else if(h.paired&&savePaired(i,&h,liveKeys[i]))hosts[i]=h;
        else strcpy(status,"SD write failed");
        return;
    }
    if(code!=ENV_FORGET||i<0||i>=count||!hosts[i].paired)return;
    if(p->kind!=PAIR_DROP){showPage(PAIR_DROP,json_incref(p->args));return;}
    if(!savePaired(i,NULL,NULL)){strcpy(status,"SD write failed");return;}
    bool replaced=i==current;
    for(int j=i;j<count-1;j++){hosts[j]=hosts[j+1];memcpy(liveKeys[j],liveKeys[j+1],sizeof liveKeys[j]);}
    count--;wipeBytes(&hosts[count],sizeof hosts[0]);wipeBytes(liveKeys[count],sizeof liveKeys[0]);
    if(replaced)loadHost(0);
    else{if(i<current)current--;savePreferences();showEnvironments();}
}
