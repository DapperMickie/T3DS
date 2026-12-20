/* Keep published document references separate from the activity log.
   A result is accepted only from its producing tool. */
static bool noteApp(json_t *it){
    const char *name=str(it,"toolName"),*id=str(it,"id");
    if(!*name||!*id||!GET(it,"output")||json_is_true(GET(it,"isError")))return false;
    json_t *out=GET(it,"output"),*parsed=NULL;
    if(json_is_string(out)&&json_string_length(out)<131072){
        parsed=json_loads(json_string_value(out),0,NULL);out=parsed;
    }
    bool html=!strcmp(name,"html_render")||!strcmp(name,"mcp__t3_code__html_render")||!strcmp(name,"t3_code.html_render");
    const char *key=html?"htmlRender":"t3McpApp";
    json_t *ref=GET(out,key);
    if(!ref)ref=GET(GET(out,"result"),key);
    if(!ref)ref=GET(GET(out,"structuredContent"),key);
    bool ok=!json_is_true(GET(out,"isError"))&&*str(ref,"attachmentId")&&strlen(str(ref,"attachmentId"))<=256;
    if(ok&&!html){
        char expected[512],claude[512];
        const char *server=str(ref,"server"),*tool=str(ref,"tool");
        snprintf(expected,sizeof expected,"%s.%s",server,tool);snprintf(claude,sizeof claude,"mcp__%s__%s",server,tool);
        ok=*server&&*tool&&strlen(server)+strlen(tool)<490&&!strncmp(str(ref,"resourceUri"),"ui://",5)&&
           (!strcmp(name,expected)||!strcmp(name,claude));
    }
    if(ok){
        if(!messageApps)messageApps=json_object();
        if(json_object_size(messageApps)>=24&&!GET(messageApps,id))json_object_del(messageApps,json_object_iter_key(json_object_iter(messageApps)));
        json_t *v=json_pack("{s:s,s:s,s:b,s:O}","itemId",id,"threadId",thread,"html",html,"app",ref);
        json_object_set_new(messageApps,id,v);
    }
    json_decref(parsed);return ok;
}
enum { THUMB_W=164,THUMB_H=88,THUMB_SLOTS=4 };
static struct {char id[257];int w,h;u16 pixels[THUMB_W*THUMB_H];} thumbs[THUMB_SLOTS];
static int thumbOf(const char *id){
    if(*id)for(int j=0;j<THUMB_SLOTS;j++)if(!strcmp(thumbs[j].id,id))return j;
    return -1;
}
static void attachLabel(Log *log,json_t *it,bool user){
    const char *name=str(it,"name");int slot=thumbOf(str(it,"id"));
    if(slot>=0&&thumbs[slot].w){
        int n=(thumbs[slot].h+CHAT_LH-1)/CHAT_LH;
        for(int i=0;i<n;i++){
            int old=log->length;addText(log," ",INLINE_IMAGE);
            if(old==log->length)break;
            u8 *row=log->ink[log->length-1];row[0]=slot;row[1]=i;row[2]=user;
        }
    }
    if(*name){char line[260];snprintf(line,sizeof line,"%s   %s",!strcmp(str(it,"type"),"image")?"Image":"File",name);addText(log,line,FADED);}
}
static bool receiveThumbnail(json_t *root);
