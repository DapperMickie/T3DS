/* Account HTTP calls share the asynchronous reader with media. Only
   literal routes in mediaStart accept a bearer. Never follow a redirect. */
#ifndef T3DS_SIM
static MediaBody accountBody;
static void accountHttpClear(void){mediaDiscard(&accountBody);}
static void accountHttpStep(void){
    bool voices=!strncmp(foreground.tag,"/api/voice/synthesis/",21);
    if(!accountBody.conn){
        char *payload=foreground.write?json_dumps(foreground.args,JSON_COMPACT):NULL;
        bool ok=(!foreground.write||payload)&&mediaStart(&accountBody,foreground.tag,payload,voices?1048576:262144);
        if(payload){wipeBytes(payload,strlen(payload));free(payload);}
        if(!ok){remoteError("Cannot reach the account service");return;}
    }
    if(!mediaStep(&accountBody)){
        accountHttpClear();
        remoteError(voices?"Voice catalog unavailable. Check host settings and access":
            foreground.write?"Change not confirmed. Check access on the host":"Session unavailable. Check your pairing");
        return;
    }
    if(!accountBody.complete)return;
    json_t *v=json_loadb((char*)accountBody.data,accountBody.size,0,NULL);
    accountHttpClear();
    if(!json_is_object(v)||(voices?!json_is_array(GET(v,"models")):!foreground.write&&!IS(v,"authenticated"))){
        json_decref(v);remoteError("Session unavailable. Check your pairing");return;
    }
    foreground.value=v;foreground.done=true;
}
#endif
static bool showCode(const char *url,const char *label,const char *code){
    size_t n=strlen(url);
    if(!browserURL(url)||n>2048){strcpy(status,"This URL cannot fit in a QR code");return false;}
    uint8_t *temp=malloc(qrcodegen_BUFFER_LEN_MAX);
    if(!temp){strcpy(status,"Low memory");return false;}
    memcpy(temp,url,n);
    bool ok=qrcodegen_encodeBinary(temp,n,qrPixels,qrcodegen_Ecc_LOW,1,40,qrcodegen_Mask_AUTO,true);
    wipeBytes(temp,qrcodegen_BUFFER_LEN_MAX);free(temp);
    if(!ok){strcpy(status,"Cannot encode this link");return false;}
    const char *from=strstr(url,"://")+3;
    showPage(DISPLAY_QR,json_pack("{s:s,s:s,s:o}","title",label,"code",code,
                 "domain",json_stringn(from,strcspn(from,"/?#"))));
    if(!currentPage()||currentPage()->kind!=DISPLAY_QR){wipeBytes(qrPixels,sizeof qrPixels);return false;}
    return true;
}
static bool privateInput(const char *hint){
    wipeBytes(entry,sizeof entry);
#ifdef __3DS__
    SwkbdState kb;swkbdInit(&kb,SWKBD_TYPE_NORMAL,2,512);
    swkbdSetHintText(&kb,hint);swkbdSetPasswordMode(&kb,SWKBD_PASSWORD_HIDE);
    swkbdSetButton(&kb,SWKBD_BUTTON_RIGHT,"Next",true);
    bool ok=swkbdInputText(&kb,entry,sizeof entry)==SWKBD_BUTTON_RIGHT&&*entry;
    wipeBytes(&kb,sizeof kb);
    if(!ok)wipeBytes(entry,sizeof entry);
    return ok;
#else
    (void)hint;strcpy(status,"Private input is disabled in this demo");return false;
#endif
}
