/* Only the picker knows local sources. The confirmed send replaces them
   with server references. Never pass a draft directly to rpc(). */
#define ATT_DIR DIR3 "attachments/"
#define ATT_MAX 8
enum { ATT_DONE=1,ATT_REMOVE,ATT_SD,ATT_HOST,ATT_ADD,ATT_REFRESH,ATT_CAMERA };

static bool attachmentName(const char *s){
    return *s&&*s!='.'&&*s!=' '&&strlen(s)<=255&&s[strlen(s)-1]!=' '&&
        !strpbrk(s,"/\\:\r\n\t")&&!strchr(s,127);
}
static const char *attachmentMime(const char *name){
    const char *ext=strrchr(name,'.');
    if(!ext)return "application/octet-stream";
    if(!strcasecmp(ext,".jpg")||!strcasecmp(ext,".jpeg"))return "image/jpeg";
    if(!strcasecmp(ext,".png"))return "image/png";
    if(!strcasecmp(ext,".gif"))return "image/gif";
    if(!strcasecmp(ext,".webp"))return "image/webp";
    if(!strcasecmp(ext,".pdf"))return "application/pdf";
    if(!strcasecmp(ext,".json"))return "application/json";
    if(!strcasecmp(ext,".md"))return "text/markdown";
    if(!strcasecmp(ext,".txt")||!strcasecmp(ext,".log"))return "text/plain";
    return "application/octet-stream";
}
static json_t *attachmentItem(const char *name,size_t n){
    if(!attachmentName(name)||!n)return NULL;
    const char *mime=attachmentMime(name);
    bool image=!strncmp(mime,"image/",6);
    if(n>(image?10u:50u)*1024*1024)return NULL;
    return json_pack("{s:s,s:s,s:s,s:i}","name",name,"type",image?"image":"file","mimeType",mime,"sizeBytes",(int)n);
}
#ifdef T3DS_SIM
#include "sim/attachment-fixtures.h"
static json_t *captureAttachment(void){
    json_t *it=attachmentItem("camera-demo.jpg",3);putString(it,"photo","/9j/");return it;
}
#elif defined(__3DS__)
static json_t *captureAttachment(void);
#else
static json_t *captureAttachment(void){return NULL;}
#endif
#ifndef T3DS_SIM
#include <dirent.h>
#include <sys/stat.h>
static json_t *attachmentScan(void){
    DIR *dir=opendir(ATT_DIR);
    if(!dir)return NULL;
    json_t *list=json_array();
    struct dirent *e;
    while((e=readdir(dir))!=NULL&&json_array_size(list)<MAX_OPTIONS-2){
        if(!attachmentName(e->d_name))continue;
        char path[sizeof ATT_DIR+256];struct stat st;
        strcpy(path,ATT_DIR);strcat(path,e->d_name);
        if(stat(path,&st)||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>50*1024*1024)continue;
        json_t *it=attachmentItem(e->d_name,st.st_size);
        if(it){json_object_set_new(it,"mtime",json_integer(st.st_mtime));json_array_append_new(list,it);}
    }
    closedir(dir);return list;
}
/* The signed path authorizes the POST. Keep it on this MCP host, without
   bearer headers, redirects, or absolute URLs from a server response. */
static bool attachmentUpload(json_t *it,const char *url){
    static const char prefix[]="/api/attachments/upload/";
    const char *valid="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.";
    if(strncmp(url,prefix,sizeof prefix-1)||strlen(url)>4096)return false;
    const char *token=url+sizeof prefix-1;
    if(!*token||*token=='.'||token[strspn(token,valid)])return false;
    size_t left=NUM(it,"sizeBytes");
    json_t *text=GET(it,"contents");
    FILE *f=NULL;
    if(GET(it,"photo")){
        if(!json_is_string(GET(it,"photo"))||!left||left>1024*1024)return false;
    }else if(text){
        if(!json_is_string(text)||json_string_length(text)!=left)return false;
    }else{
        char path[sizeof ATT_DIR+256];struct stat st;
        strcpy(path,ATT_DIR);strcat(path,str(it,"name"));
        if(stat(path,&st)||!S_ISREG(st.st_mode)||st.st_size!=(off_t)left||
           st.st_mtime!=json_integer_value(GET(it,"mtime")))return false;
        f=fopen(path,"rb");if(!f)return false;
    }
    Host *h=&hosts[current];
    int n=snprintf(wire,sizeof wire,"POST %s HTTP/1.1\r\nHost: %s:%u\r\nContent-Type: application/octet-stream\r\n"
        "Content-Length: %u\r\nConnection: close\r\n\r\n",url,h->ip,h->port,(unsigned)left);
    pendingLabel="Uploading attachment";pendingSince=osGetTime();pendingVisible=cancellable=cancelled=false;
    ts3ds_conn *conn=NULL;
    bool ok=n>0&&n<(int)sizeof wire&&ts3ds_dial_tcp(node,h->ip,h->port,&conn)==TS3DS_OK&&transfer(conn,wire,n,true);
    if(ok&&GET(it,"photo")){
        const char *photo=str(it,"photo");size_t decoded=0;
        unsigned char *data=malloc(left);
        ok=data&&!mbedtls_base64_decode(data,left,&decoded,(const unsigned char*)photo,strlen(photo))
           &&decoded==left&&transfer(conn,data,left,true);
        free(data);
    }else if(ok&&text)ok=transfer(conn,(void *)json_string_value(text),left,true);
    while(ok&&f&&left){
        size_t chunk=left>16384?16384:left;
        ok=fread(wire,1,chunk,f)==chunk&&transfer(conn,wire,chunk,true);
        left-=chunk;
    }
    if(f)fclose(f);
    ok=ok&&transfer(conn,wire,13,false)&&
       (!memcmp(wire,"HTTP/1.1 204 ",13)||!memcmp(wire,"HTTP/1.0 204 ",13));
    if(conn)ts3ds_conn_close(conn);
    pendingLabel=NULL;return ok;
}
#endif

/* Called only AFTER confirmation. Returns owned references, or NULL to
   abort the whole send. Never retry a send whose outcome is unknown. */
static json_t *attachmentPayload(json_t *draft){
    json_t *list=GET(draft,"attachments"),*refs=json_array(),*it;
    size_t i;
    if(!refs||json_array_size(list)>ATT_MAX)goto fail;
    EACH(list,i,it){
        json_t *ref=attachmentItem(str(it,"name"),NUM(it,"sizeBytes"));
        if(!ref)goto fail;
        if(GET(it,"contents")){putString(ref,"type","file");putString(ref,"mimeType","text/plain");}
#ifdef T3DS_SIM
        char id[32];snprintf(id,sizeof id,"pending_sim_%u",(unsigned)i);
        putString(ref,"id",id);
        if(!attachmentFixtureValid(it)){json_decref(ref);goto fail;}
#else
        json_t *ticket=rpc("t3_attachment_prepare_upload",json_pack("{s:O}","upload",ref));
        const char *id=str(ticket,"attachmentId");
        if(!*id){json_decref(ticket);json_decref(ref);goto fail;}
        putString(ref,"id",id);
        bool ok=attachmentUpload(it,str(ticket,"relativeUrl"));
        json_decref(ticket);
        if(!ok){json_array_append_new(refs,ref);goto fail;}
#endif
        if(json_array_append_new(refs,ref))goto fail;
    }
    return refs;
fail:
#ifndef T3DS_SIM
    EACH(refs,i,it)json_decref(rpc("t3_attachment_discard",json_pack("{s:s}","attachmentId",str(it,"id"))));
#endif
    json_decref(refs);strcpy(status,"Attachment failed. Check files and permissions.");return NULL;
}

static void attachmentOpen(json_t *draft){
    showPage(ATTACHMENTS,json_incref(draft));
}
static void attachmentRows(Page *p){
    if(p->kind==ATTACHMENTS){
        rowName(p,"Attachments","");
        action(ATT_DONE,"Done");
        action(ATT_SD,"Choose from SD card");
        if(*str(p->args,"cwd"))action(ATT_HOST,"Workspace text file");
        action(ATT_CAMERA,"Take a photo");
        size_t i;json_t *it;
        EACH(GET(p->args,"attachments"),i,it)option(ATT_REMOVE,i,str(it,"name"),NULL,"Remove from draft");
    }else if(p->command){
        rowName(p,"Workspace text","");
        if(p->data&&!IS(p->data,"truncated")&&!IS(p->data,"readOnly")&&json_string_length(GET(p->data,"contents")))
            action(ATT_ADD,"Attach this text");
        action(ATT_DONE,"Back");
    }else{
        rowName(p,"SD attachments","");
        action(ATT_REFRESH,"Refresh folder");
        size_t i;json_t *it;
        EACH(p->data,i,it){
            char size[32];snprintf(size,sizeof size,"%d bytes",NUM(it,"sizeBytes"));
            option(ATT_ADD,i,str(it,"name"),NULL,size);
        }
        action(ATT_DONE,"Back");
    }
}
static void attachmentText(Page *p){
    if(p->kind==ATTACHMENTS){
        note("Attachments",EMPHASIS);countPair("Selected out of 8",json_array_size(GET(p->args,"attachments")));
        note("Files upload only when you confirm sending.",PLAIN);
        if(sel>=0&&sel<optionCount&&options[sel].code==ATT_CAMERA){
            gap();note("A takes a photo. B cancels. The picture stays in this draft until you send it or discard it.",FADED);
        }
        if(sel>=0&&sel<optionCount&&options[sel].code==ATT_REMOVE){
            json_t *it=json_array_get(GET(p->args,"attachments"),options[sel].arg);
            note(str(it,"name"),EMPHASIS);note(str(it,"relativePath"),PLAIN);
            countPair("Bytes",NUM(it,"sizeBytes"));note("A removes this file",FADED);
        }
    }else if(p->command){
        note(str(p->args,"relativePath"),EMPHASIS);
        if(p->data){
            if(IS(p->data,"truncated")||IS(p->data,"readOnly")||!json_string_length(GET(p->data,"contents")))
                note("Choose a complete, nonempty workspace text file.",REMOVED);
            else codeLines(str(p->data,"contents"),false);
        }
    }else{
        note(ATT_DIR,EMPHASIS);
        if(!p->data)note("Create this folder on the SD card and refresh.",REMOVED);
        else if(!json_array_size(p->data))note("No eligible files in this folder.",FADED);
        else if(sel>0&&sel<optionCount&&options[sel].code==ATT_ADD)
            note(str(json_array_get(p->data,options[sel].arg),"name"),PLAIN);
        note("Images up to 10 MiB. Other files up to 50 MiB.",FADED);
        if(json_array_size(p->data)==MAX_OPTIONS-2)note("Showing the first 248 files.",FADED);
    }
}
static void attachmentPick(Page *p,int code,int arg,int delta){
    if(delta)return;
    Page *owner=parentKind(ATTACHMENTS);if(!owner)return;
    json_t *draft=owner->args,*list=GET(draft,"attachments");
    if(code==ATT_DONE){previousPage();return;}
    if(code==ATT_REMOVE){
        json_array_remove(list,arg);
        if(!json_array_size(list))json_object_del(draft,"attachments");
        sel=0;return;
    }
    if(json_array_size(list)>=ATT_MAX){strcpy(status,"Remove a file first (8 maximum)");return;}
    if(code==ATT_HOST){
        if(!keyboard("Workspace text path",""))return;
        const char *name=strrchr(entry,'/');name=name?name+1:entry;
        if(!attachmentName(name)||entry[0]=='/'||strpbrk(entry,"\\:")||!strncmp(entry,"../",3)||strstr(entry,"/../")){
            strcpy(status,"Use a workspace-relative file path");return;
        }
        fetchPage(ATTACH_FILE,"projects.readFile",json_pack("{s:s,s:s}","cwd",str(draft,"cwd"),"relativePath",entry));
    }else if(code==ATT_SD||code==ATT_REFRESH){
        if(code==ATT_SD){
            int was=depth;showPage(ATTACH_FILE,NULL);if(depth==was)return;
            p=currentPage();
        }
        json_decref(p->data);p->data=attachmentScan();sel=0;renderPage();
    }else if(code==ATT_ADD||code==ATT_CAMERA){
        json_t *it;
        if(code==ATT_CAMERA)it=captureAttachment();
        else if(p->command){
            const char *path=str(p->args,"relativePath"),*base=strrchr(path,'/');
            json_t *text=GET(p->data,"contents");
            if(IS(p->data,"truncated")||IS(p->data,"readOnly"))return;
            it=attachmentItem(base?base+1:path,json_string_length(text));
            if(!it||json_object_set(it,"contents",text)){json_decref(it);strcpy(status,"Cannot attach text");return;}
            putString(it,"relativePath",path);putString(it,"type","file");putString(it,"mimeType","text/plain");
        }else it=json_incref(json_array_get(p->data,arg));
        if(!it)return;
        size_t i;json_t *old;
        EACH(list,i,old)if(!strcmp(str(old,"name"),str(it,"name"))){
            json_decref(it);strcpy(status,"Already attached a file with this name");return;
        }
        if(!list){json_object_set_new(draft,"attachments",json_array());list=GET(draft,"attachments");}
        if(json_array_append_new(list,it)){strcpy(status,"Could not add attachment");return;}
        if(code==ATT_CAMERA){sel=0;strcpy(status,"Photo added");}else previousPage();
    }
}
