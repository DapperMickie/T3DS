#include "media-http.h"
#include "read-aloud.h"
/* The render cache holds at most four reduced images. The browser and
   the picture viewer use the same decoder, never at the same time. */
static struct {
    int selected;bool busy,ready;
    MediaBody body;
    char name[256],mime[100],id[257];
    u16 pixels[400*240];
} picture;
static struct {
    char request[16],id[257],tid[THREAD_CAP];
    int host,slot;
    json_t *reply,*attempts;
    MediaBody body;
    u64 deadline;
    bool started;
} thumbJob;
static int nextThumb;
static void releaseAsset(void){mediaDiscard(&picture.body);memset(&picture,0,sizeof picture);}
static void stopThumb(void){
    mediaDiscard(&thumbJob.body);json_decref(thumbJob.reply);thumbJob.reply=NULL;
    thumbJob.request[0]=thumbJob.id[0]=0;thumbJob.started=false;
}
static void resetMedia(void){
    releaseAsset();stopThumb();speechStop();
    json_decref(thumbJob.attempts);thumbJob.attempts=NULL;thumbJob.tid[0]=0;
    memset(thumbs,0,sizeof thumbs);nextThumb=0;
}
static bool decodePicture(MediaBody *b){
    if(preview.active)return false;
#ifdef T3DS_SIM
    (void)b;preview.fw=360;preview.fh=216;
    memset(preview.pixels,0,sizeof preview.pixels);
    for(int y=0;y<216;y++)for(int x=0;x<360;x++){
        int r=(157*x/360+35),g=90+y*116/216,blue=156+x*83/360;
        if((x-255)*(x-255)+(y-60)*(y-60)<625){r=255;g=225;blue=152;}
        if(y>145-45*sin(x*0.025)+19*cos(x*0.013)){r=38;g=82;blue=99;}
        if(y>161+23*sin(x*0.019)+11*cos(x*0.027)){r=15;g=43;blue=57;}
        preview.pixels[(x+20)*240+227-y]=(u16)((r>>3)<<11|(g>>2)<<5|(blue>>3));
    }
    return true;
#else
    if(!b->data||b->size<8||preview.body)return false;
    bool ok=false;
    if(!png_sig_cmp(b->data,0,8)){
        preview.body=b->data;preview.received=b->size;
        ok=previewPng();preview.body=NULL;preview.offset=preview.received=0;
    }else if(b->data[0]==255&&b->data[1]==216)ok=previewJpeg(b->data,b->size);
    return ok;
#endif
}
static void cachePreview(const char *id){
    if(!*id||strlen(id)>256||!preview.fw||!preview.fh)return;
    int slot=thumbOf(id);if(slot<0)slot=nextThumb++%THUMB_SLOTS;
    int fw=preview.fw,fh=preview.fh;
    int w=minInt(THUMB_W,maxInt(1,fw*THUMB_H/fh)),h=minInt(THUMB_H,maxInt(1,fh*THUMB_W/fw));
    COPY(thumbs[slot].id,id);thumbs[slot].w=w;thumbs[slot].h=h;
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        int tx=(400-fw)/2+(2*x+1)*fw/(2*w),ty=(240-fh)/2+(2*y+1)*fh/(2*h);
        thumbs[slot].pixels[y*THUMB_W+x]=preview.pixels[tx*240+239-ty];
    }
    redrawMessages();layoutMessages();
}
static bool receiveThumbnail(json_t *root){
    if(!*thumbJob.request||strcmp(str(root,"requestId"),thumbJob.request))return false;
    if(!strcmp(str(root,"_tag"),"Exit")){
        json_t *exit=GET(root,"exit");
        thumbJob.reply=json_incref(GET(exit,"value"));
        if(!thumbJob.reply)thumbJob.reply=json_null();
        thumbJob.request[0]=0;
    }
    return true;
}
static bool imageAttachment(json_t *it){
    return !strcmp(str(it,"type"),"image")||!strncmp(str(it,"mimeType"),"image/",6);
}
static json_t *assetArguments(const char *id,const char *name,const char *mime,bool app){
    json_t *resource=json_pack("{s:s,s:s,s:s}","_tag","attachment","attachmentId",id,"disposition","inline");
    if(*name&&strlen(name)<=255)putString(resource,"fileName",name);
    if(*mime&&strlen(mime)<=100)putString(resource,"mimeType",mime);
    if(app)putString(resource,"renderIntent","mcp-app");
    return json_pack("{s:o}","resource",resource);
}
static bool requestThumb(void){
    if(!ws||!messages||!feed.haveSnapshot||!liveKeys[current][0]||waiting())return false;
    const char *key;json_t *m,*target=NULL;
    json_object_foreach(messages,key,m){
        (void)key;size_t i;json_t *file;
        EACH(GET(m,"attachments"),i,file){
            const char *id=str(file,"id");
            if(imageAttachment(file)&&*id&&strlen(id)<=256&&!GET(thumbJob.attempts,id)&&
              NUM(file,"sizeBytes")<=3*1024*1024&&thumbOf(id)<0)target=file;
        }
    }
    if(!target||json_object_size(thumbJob.attempts)>=THUMB_SLOTS)return false;
    const char *id=str(target,"id");
    json_object_set_new(thumbJob.attempts,id,json_true());COPY(thumbJob.id,id);
    snprintf(thumbJob.request,sizeof thumbJob.request,"%u",++serial);
    json_t *q=json_pack("{s:s,s:s,s:s,s:o,s:[]}","_tag","Request","id",thumbJob.request,"tag","assets.createUrl",
             "payload",assetArguments(id,str(target,"name"),str(target,"mimeType"),false),"headers");
    char *s=json_dumps(q,JSON_COMPACT);json_decref(q);
    if(!s){stopThumb();return false;}
    enqueue(s);free(s);thumbJob.deadline=osGetTime()+15000;return true;
}
static bool tickThumbnail(void){
    if(strcmp(thumbJob.tid,thread)||thumbJob.host!=current){
        stopThumb();COPY(thumbJob.tid,thread);thumbJob.host=current;
        json_decref(thumbJob.attempts);thumbJob.attempts=json_object();
        nextThumb=0;memset(thumbs,0,sizeof thumbs);
        if(*thread&&messages){redrawMessages();layoutMessages();}
    }
    if(!*thread||picture.busy||preview.active||view!=CHAT||usageOpen()||trackerOpen())return false;
    if(!*thumbJob.id){
        static u64 check;
        if(osGetTime()<check)return false;
        check=osGetTime()+800;requestThumb();return false;
    }
    if(!thumbJob.started){
        if(!thumbJob.reply){if(!ws||osGetTime()>thumbJob.deadline)stopThumb();return false;}
        const char *path=str(thumbJob.reply,"relativeUrl");
        if(!assetPathAllowed(path)){stopThumb();return false;}
#ifndef T3DS_SIM
        if(!mediaStart(&thumbJob.body,path,NULL,3*1024*1024)){stopThumb();return false;}
#else
        thumbJob.body.complete=true;
#endif
        thumbJob.started=true;
    }
#ifndef T3DS_SIM
    if(!mediaStep(&thumbJob.body)){stopThumb();return false;}
#endif
    if(!thumbJob.body.complete)return false;
    bool ok=decodePicture(&thumbJob.body);
    if(ok)cachePreview(thumbJob.id);
    stopThumb();return ok;
}
static void startAsset(Page *p,const Remote *r){
    const char *url=str(r->value,"relativeUrl");
    if(!assetPathAllowed(url)){strcpy(p->error,"No valid asset link");return;}
    releaseAsset();json_t *res=GET(p->args,"resource");
    COPY(picture.name,orText(str(res,"fileName"),lastPart(str(res,"path"))));
    COPY(picture.mime,str(res,"mimeType"));COPY(picture.id,str(res,"attachmentId"));
    if(p->mode)return; /* Host browser mode. Keep the path private until consent. */
#ifdef T3DS_SIM
    picture.body.complete=true;
    if(!imageAttachment(res)&&!strstr(picture.name,".png")&&!strstr(picture.name,".jpg")){
        const char sample[]="# Notes\n\nThe latest build passed all **24 checks**.";
        picture.body.size=sizeof sample-1;picture.body.data=(unsigned char*)strdup(sample);
        strcpy(picture.body.mime,"text/markdown");
    }else strcpy(picture.body.mime,"image/png");
#else
    if(!mediaStart(&picture.body,url,NULL,10*1024*1024)){strcpy(p->error,"Could not start file transfer");return;}
#endif
    picture.busy=true;
}
static bool tickAsset(void){
    if(!picture.busy)return false;
    Page *p=currentPage();
    if(!p||p->kind!=READ_ASSET){releaseAsset();return true;}
    MediaBody *b=&picture.body;
#ifndef T3DS_SIM
    if(!mediaStep(b)){
        releaseAsset();strcpy(p->error,"Transfer failed or file exceeds 10 MiB");renderPage();return true;
    }
#endif
    if(!b->complete)return false;
    picture.busy=false;
    const char *mime=orText(b->mime,picture.mime);
    if(!strncmp(mime,"image/",6)||(b->size>=3&&((b->data[0]==255&&b->data[1]==216)||b->data[0]==137))){
        if(decodePicture(b)){
            picture.ready=true;memcpy(picture.pixels,preview.pixels,sizeof picture.pixels);cachePreview(picture.id);
        }else strcpy(p->error,"Open this image in the host viewer");
    }else if(!strcmp(mime,"audio/mpeg")||strcasestr(picture.name,".mp3")){
        playAttachment(b,picture.name);putFlag(pageState(p),"audio",true);
    }else if(b->data&&b->size<=512*1024&&!memchr(b->data,0,b->size)){
        json_t *content=json_stringn((const char*)b->data,b->size);
        if(content)json_object_set_new(pageState(p),"text",content);
        else strcpy(p->error,"Open this file in the host viewer");
    }else strcpy(p->error,"Use the host viewer for this format");
    mediaDiscard(b);sel=0;renderPage();return true;
}
