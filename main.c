#define _GNU_SOURCE
#include <jansson.h>
#include <strings.h>
#include <3ds.h>
#include <ts3ds.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>

unsigned int __stacksize__ = 256 * 1024;

#define DIR3 "sdmc:/3ds/T3DS/"
typedef struct { char name[15], ip[16], key[1025]; unsigned port; } Host;
static Host hosts[8];
static int count,current;
static char auth[512],session[192],status[96];
static PrintConsole top,bottom;
static ts3ds *node;
static void label(PrintConsole *,int,int,const char *,int,u16);
static void notice(const char *s){
    bottom.frameBuffer=(u16*)gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,NULL,NULL);
    memset(bottom.frameBuffer,0,320*240*sizeof(u16));
    label(&bottom,12,100,"T3DS",4,0xd4bf);
    label(&bottom,12,122,s,37,0xef7e);
    gfxFlushBuffers();
    gfxSwapBuffers();
    gspWaitForVBlank();
}
static bool transfer(ts3ds_conn *conn, void *data, size_t size, bool writing) {
    char *p = data;
    u64 deadline = osGetTime() + 85000;
    while (size && osGetTime() < deadline) {
        ts3ds_poll(node);
        ssize_t n = writing ? ts3ds_conn_write(conn,p,size) : ts3ds_conn_read(conn,p,size);
        if (n == TS3DS_ERR_AGAIN) { svcSleepThread(3000000); continue; }
        if (n <= 0) return false;
        size -= n;
        p += n;
    }
    return size == 0;
}


#define GET json_object_get
static const char *str(json_t *v,const char *k){
    const char *s=json_string_value(GET(v,k)); return s?s:"";
}
static char wire[1024*1024];
static json_t *post(const char *method,json_t *params){
    Host *h=&hosts[current];
    json_t *obj=json_pack("{s:s,s:s,s:o}","jsonrpc","2.0","method",method,"params",params);
    if(strncmp(method,"notifications/",14))json_object_set_new(obj,"id",json_integer(1));
    char *body=json_dumps(obj,JSON_COMPACT);json_decref(obj);
    if(!body)return NULL;
    char hdr[2048];
    int len=snprintf(hdr,sizeof hdr,"POST /mcp HTTP/1.1\r\nHost: %s:%u\r\nAuthorization: Bearer %s\r\nAccept: application/json, text/event-stream\r\nContent-Type: application/json\r\nConnection: close\r\n%sContent-Length: %u\r\n\r\n",h->ip,h->port,h->key,session,(unsigned)strlen(body));
    ts3ds_conn *c=NULL;
    bool ok=ts3ds_dial_tcp(node,h->ip,h->port,&c)==TS3DS_OK &&
        transfer(c,hdr,len,true)&&transfer(c,body,strlen(body),true);
    free(body);
    size_t used=0;
    char *payload=NULL;
    u64 until=osGetTime()+30000;
    while(ok && !payload && used<16384 && osGetTime()<until){
        ts3ds_poll(node);
        ssize_t n=ts3ds_conn_read(c,wire+used,4096);
        if(n==TS3DS_ERR_AGAIN){svcSleepThread(3000000);continue;}
        if(n<=0)break;
        used+=n; wire[used]=0;payload=strstr(wire,"\r\n\r\n");
    }
    json_t *result=NULL;
    if(payload){
        *payload=0;payload+=4;
        int code=atoi(wire+9);
        char *id=strcasestr(wire,"\r\nmcp-session-id:");
        if(id){
            id+=strlen("\r\nmcp-session-id:");
            while(*id==' ')id++;
            snprintf(session,sizeof session,"Mcp-Session-Id: %.*s\r\n",(int)strcspn(id,"\r\n"),id);
        }
        char *cl=strcasestr(wire,"\r\ncontent-length:");
        size_t size=cl?strtoul(cl+strlen("\r\ncontent-length:"),NULL,10):0;
        size_t got=used-(payload-wire);
        if(code==202)result=json_object();
        else if(code==200 && size && size<sizeof wire-20000 && got<=size &&
                transfer(c,payload+got,size-got,false)){
            json_t *root=json_loadb(payload,size,0,NULL);
            result=json_incref(GET(root,"result"));json_decref(root);
        }
        if(!result)snprintf(status,sizeof status,"HTTP %d / check session or size",code);
        if(code==404||code==401)session[0]=0;
    }else strcpy(status,"Connection failed. Y retries");
    if(c)ts3ds_conn_close(c);
    return result;
}
static json_t *rpc(const char *tool,json_t *args){
    status[0]=0;
    if(!session[0]){
        json_t *init=post("initialize",json_pack("{s:s,s:{},s:{s:s,s:s}}","protocolVersion","2025-06-18","capabilities","clientInfo","name","T3DS","version","0.2"));
        if(!init){json_decref(args);return NULL;}
        json_decref(init);
        json_t *ack=post("notifications/initialized",json_object());
        if(!ack){session[0]=0;json_decref(args);return NULL;}
        json_decref(ack);
    }
    if(!tool)return post("tools/list",args);
    json_t *res=post("tools/call",json_pack("{s:s,s:o}","name",tool,"arguments",args));
    if(!res)return NULL;
    const char *text=str(json_array_get(GET(res,"content"),0),"text");
    json_t *out=NULL;
    if(json_is_true(GET(res,"isError")))snprintf(status,sizeof status,"%.85s",text);
    else {
        out=json_incref(GET(res,"structuredContent"));
        if(!out)out=json_loads(text,0,NULL);
        if(!out)out=json_string(text);
    }
    json_decref(res);return out;
}
enum {PROJECTS,THREADS,CHAT,TOOLS};
static int view,sel,rows,offset,offsets[128],depth,scroll,lines;
static bool more,detail;
static char labels[128][96],ids[128][128],project[128],thread[128],title[96],state[48];
static char history[4096][47],entry[2049];
static json_t *catalog;
static u64 nextRead;
static void copy(char *dst,size_t cap,const char *src){
    size_t i=0;
    for(;i+1<cap && src[i];i++)dst[i]=(unsigned char)src[i]<32 || (unsigned char)src[i]>126?' ':src[i];
    dst[i]=0;
}
#define COPY(d,s) copy(d,sizeof(d),s)
static void append(const char *s){
    while(*s && lines<4096){
        int n=strcspn(s,"\n");
        if(n>46){
            n=46;
            while(n>22 && s[n]!=' ')n--;
            if(n==22)n=46;
        }
        copy(history[lines++],n+1,s);
        s+=n;if(*s=='\n'||*s==' ')s++;
    }
}
#include "live.h"
static void latest(void){
    disconnectLive();
    if(*thread && view==CHAT && liveKeys[current][0]){
        status[0]=0;
        if(!startLive()){disconnectLive();strcpy(status,"Live connection failed. Y retries");}
        return;
    }
    if(!thread[0])return;
    json_t *res=rpc("t3_thread_read",json_pack("{s:s,s:s,s:i,s:i,s:i}","threadId",thread,"view","messages","limit",40,"runLimit",1,"maxCharsPerItem",4096));
    nextRead=osGetTime()+6000;
    if(!res)return;
    lines=0;detail=false;
    COPY(state,str(GET(res,"thread"),"status"));
    size_t i;json_t *item;
    json_array_foreach(GET(res,"items"),i,item){
        const char *type=str(item,"type");
        if(!strcmp(type,"user_message"))append("YOU");
        else if(!strcmp(type,"assistant_message"))append("T3");
        else continue;
        append(str(item,"text"));append("\n");
    }
    scroll=lines>24?lines-24:0;
    json_decref(res);
}
static void load(int mode,int start){
    view=mode;sel=rows=0;more=false;offset=start;
    if(mode==CHAT){latest();return;}
    bool tools=mode==TOOLS;
    json_t *res=tools?rpc(NULL,json_object()):mode==PROJECTS?
        rpc("t3_project_list",json_pack("{s:i,s:i}","limit",18,"cursor",start)):
        rpc("t3_thread_list",json_pack("{s:s,s:i,s:i}","projectId",project,"limit",18,"cursor",start));
    if(!res)return;
    if(tools){json_decref(catalog);catalog=json_incref(res);}
    size_t i;json_t *item;
    json_array_foreach(GET(res,tools?"tools":mode==PROJECTS?"projects":"threads"),i,item){
        if(rows>=128)break;
        COPY(labels[rows],str(item,tools?"name":"title"));
        COPY(ids[rows],str(item,tools?"name":mode==PROJECTS?"id":"threadId"));
        rows++;
    }
    more=json_is_integer(GET(res,"nextCursor")) && depth<126;
    if(more)offsets[depth+1]=json_integer_value(GET(res,"nextCursor"));
    json_decref(res);
}
static void openMenu(int mode){depth=0;load(mode,0);}
static bool keyboard(const char *hint,const char *initial){
    SwkbdState kb;swkbdInit(&kb,SWKBD_TYPE_NORMAL,2,512);
    swkbdSetHintText(&kb,hint);swkbdSetInitialText(&kb,initial);
    swkbdSetButton(&kb,SWKBD_BUTTON_RIGHT,"Confirm",true);
    return swkbdInputText(&kb,entry,sizeof entry)==SWKBD_BUTTON_RIGHT && entry[0];
}
static void action(bool create){
    if(!keyboard(create?"Start a thread":"Message T3",""))return;
    char shortTitle[60];COPY(shortTitle,entry);
    json_t *r=create?rpc("t3_thread_launch",json_pack("{s:s,s:s,s:s,s:s}","projectId",project,"title",shortTitle,"message",entry,"runtimeMode","approval-required")):
        rpc("t3_thread_send",json_pack("{s:s,s:s,s:s}","threadId",thread,"message",entry,"mode","queue"));
    if(!r)return;
    if(create){
        COPY(thread,str(r,"threadId"));COPY(title,shortTitle);
        if(!*thread){openMenu(THREADS);json_decref(r);return;}
    }
    json_decref(r);openMenu(CHAT);
}
static void activate(void){
    if(view==CHAT){action(false);return;}
    if(!rows)return;
    if(view==PROJECTS){thread[0]=state[0]=title[0]=0;lines=scroll=0;COPY(project,ids[sel]);openMenu(THREADS);}
    else if(view==THREADS){
        COPY(thread,ids[sel]);COPY(title,labels[sel]);lines=scroll=0;state[0]=0;openMenu(CHAT);
    }else if(!detail){
        json_t *t=json_array_get(GET(catalog,"tools"),sel);
        lines=scroll=0;append(str(t,"name"));append(str(t,"description"));
        char *s=json_dumps(GET(t,"inputSchema"),JSON_INDENT(2));
        if(s){append(s);free(s);}detail=true;
    }else{
        char initial[192]="{}";
        json_t *t=json_array_get(GET(catalog,"tools"),sel);
        if(*thread && GET(GET(GET(t,"inputSchema"),"properties"),"threadId"))
            snprintf(initial,sizeof initial,"{\"threadId\":\"%s\"}",thread);
        if(!keyboard("Run with JSON arguments",initial))return;
        json_t *args=json_loads(entry,JSON_REJECT_DUPLICATES,NULL);
        if(!json_is_object(args)){json_decref(args);strcpy(status,"Expected a JSON object");return;}
        json_t *r=rpc(ids[sel],args);
        if(r){
            char *s=json_dumps(r,JSON_INDENT(2)|JSON_ENCODE_ANY);
            lines=scroll=0;if(s){append(s);free(s);}json_decref(r);
        }
    }
}
static void box(PrintConsole *c,int x,int y,int w,int h,int radius,u16 color){
    for(int j=0;j<h;j++)for(int i=0;i<w;i++){
        int dx=i<radius?radius-i:i>=w-radius?i-w+radius+1:0;
        int dy=j<radius?radius-j:j>=h-radius?j-h+radius+1:0;
        if(dx*dx+dy*dy<=radius*radius)c->frameBuffer[(x+i)*240+239-y-j]=color;
    }
}
static void label(PrintConsole *c,int x,int y,const char *s,int width,u16 color){
    for(int i=0;i<width && s[i];i++){
        unsigned ch=(unsigned char)s[i];if(ch<32||ch>126)ch='?';
        for(int j=0;j<8;j++){
            unsigned bits=c->font.gfx[(ch-c->font.asciiOffset)*8+j];
            for(int b=0;b<8;b++)if(bits&(128>>b))c->frameBuffer[(x+i*8+b)*240+239-y-j]=color;
        }
    }
}
#define BG 0x1083
#define PANEL 0x2125
#define INK 0xef7e
#define MUTED 0x9cf4
#define ACCENT 0xd4bf
#define BL(x,y,s,w,c) label(&bottom,x,y,s,w,c)
static void draw(void){
    box(&top,0,0,400,240,0,BG);
    label(&top,12,8,detail?"Tool details":*title?title:"T3 Code",36,INK);
    label(&top,310,8,detail?"":state,10,ACCENT);
    box(&top,12,22,376,1,0,PANEL);
    if(!lines)label(&top,112,112,"Choose a conversation",22,MUTED);
    for(int i=0;i<24 && i+scroll<lines;i++){
        char *s=history[i+scroll];
        label(&top,16,26+9*i,s,46,!strcmp(s,"YOU")||!strcmp(s,"T3")?ACCENT:INK);
    }
    box(&bottom,0,0,320,240,0,BG);
    BL(12,12,"<",1,ACCENT);BL(36,12,hosts[current].name,14,INK);
    BL(198,12,"Tools",5,MUTED);BL(264,12,"Home",4,ACCENT);
    if(view==CHAT){
        BL(14,48,"Conversation",20,INK);
        BL(14,70,"D-pad to read   Y to refresh",35,MUTED);
        box(&bottom,10,92,144,36,12,PANEL);BL(22,106,"+ New thread",15,INK);
        box(&bottom,162,92,148,36,12,PANEL);BL(178,106,"Stop run",14,INK);
        box(&bottom,10,164,300,65,16,PANEL);BL(24,181,"Message T3...",28,MUTED);
        box(&bottom,264,181,32,32,16,ACCENT);BL(276,193,"^",1,BG);
    }else{
        BL(14,36,view==PROJECTS?"Projects":view==THREADS?"Threads":"MCP tools",20,ACCENT);
        if(view==THREADS)BL(254,36,"+ New",6,INK);
        for(int i=0;i<5;i++){
            int n=sel/5*5+i;if(n>=rows)break;
            if(n==sel)box(&bottom,7,51+29*i,306,27,9,0x31aa);
            BL(16,61+29*i,labels[n],36,n==sel?INK:MUTED);
        }
        BL(14,206,"< Prev",7,MUTED);BL(238,206,"Next >",7,MUTED);
        if(view==TOOLS && detail)BL(96,206,"A Run JSON",12,ACCENT);
    }
    if(*status){box(&bottom,0,218,320,22,0,PANEL);BL(8,225,status,38,INK);}
}
static bool setup(void) {
    FILE *f = fopen(DIR3 "direct.cfg","r");
    char line[1200];
    while (f && count<8 && fgets(line,sizeof line,f)) {
        Host *h = &hosts[count];
        struct in_addr addr;
        if (sscanf(line,"%14s %15s %u %1024s",h->name,h->ip,&h->port,h->key)==4 &&
            strlen(h->key)>=32 && h->port && h->port<=65535 && inet_aton(h->ip,&addr) &&
            (ntohl(addr.s_addr)>>22)==401) count++;
    }
    if (f) fclose(f);
    if (!count) { notice("Missing or invalid /3ds/T3DS/direct.cfg"); return false; }
    f = fopen(DIR3 "auth.key","r");
    if (f) { if (fgets(auth,sizeof auth,f)) auth[strcspn(auth,"\r\n")]=0; fclose(f); }
    ts3ds_config cfg;
    ts3ds_config_init(&cfg);
    cfg.hostname="t3ds";
    cfg.state_path=DIR3 "node.state";
    cfg.auth_key=*auth ? auth : NULL;
    notice("Connecting...");
    node=ts3ds_new(&cfg);
    if (!node || ts3ds_up(node)!=TS3DS_OK) {
        notice("Offline. Check network and sign-in.");
        return false;
    }
    memset(auth,0,sizeof auth);
    return true;
}

int main(void) {
    // Only borrow the font. consoleInit would route library stdout/stderr
    // into the visible framebuffer, including WireGuard packet traces.
    gfxInit(GSP_RGB565_OES,GSP_RGB565_OES,false);
    top.font=bottom.font=consoleGetDefault()->font;
    void *buf=memalign(4096,1<<20);
    bool net=buf && R_SUCCEEDED(socInit(buf,1<<20));
    if (!net) notice("Network initialization failed.");
    bool ready=net && setup();
    bool ssl=R_SUCCEEDED(sslcInit(0));
    if(ready){
        FILE *live=fopen(DIR3 "live.cfg","r");
        if(live){
            for(int i=0;i<count && fgets(liveKeys[i],sizeof liveKeys[i],live);i++)
                liveKeys[i][strcspn(liveKeys[i],"\r\n")]=0;
            fclose(live);
        }
        gfxSetDoubleBuffering(GFX_TOP,true);
        gfxSetDoubleBuffering(GFX_BOTTOM,true);
        openMenu(PROJECTS);
    }
    bool dirty=true;
    hidSetRepeatParameters(20,5);
    while(aptMainLoop()){
        hidScanInput();
        u32 k=hidKeysDown()|(hidKeysDownRepeat()&(KEY_DUP|KEY_DDOWN|KEY_DLEFT|KEY_DRIGHT));
        if(k&KEY_START)break;
        if(!ready){gspWaitForVBlank();continue;}
        ts3ds_poll(node);
        if(k)dirty=true;
        if(pumpLive())dirty=true;
        if(k&KEY_TOUCH){
            touchPosition t;hidTouchRead(&t);
            int x=t.px,y=t.py;k=0;
            if(y<30){
                if(x<55)k=KEY_B;
                else if(x>=250){detail=false;openMenu(PROJECTS);}
                else if(x>=170){detail=false;openMenu(TOOLS);}
                else if(count>1)k=KEY_R;
            }else if(view==CHAT){
                if(y>=158)k=KEY_X;
                else if(y>=90&&y<=132){
                    if(x<160)action(true);
                    else if(keyboard("Type STOP to interrupt","")&&!strcmp(entry,"STOP")){
                        json_t *r=rpc("t3_thread_interrupt",json_pack("{s:s}","threadId",thread));
                        if(r){json_decref(r);latest();}
                    }
                }
            }else if(y<51&&view==THREADS&&x>210)action(true);
            else if(y>=51&&y<196){
                int n=sel/5*5+(y-51)/29;
                if(n<rows){sel=n;detail=false;k=KEY_A;}
            }else if(y>=196)k=x<90?KEY_DLEFT:x>220?KEY_DRIGHT:detail?KEY_A:0;
        }
        if(k&(KEY_L|KEY_R)){
            current=(current+count+((k&KEY_R)?1:-1))%count;
            session[0]=thread[0]=project[0]=title[0]=state[0]=0;
            detail=false;lines=scroll=0;openMenu(PROJECTS);
        }else if(k&KEY_B){
            if(detail){detail=false;lines=scroll=0;if(*thread)latest();}
            else openMenu(view==CHAT?THREADS:PROJECTS);
        }else if(k&KEY_Y){detail=false;load(view,offset);}
        else if(k&KEY_A)activate();
        else if((k&KEY_X)&&(view==THREADS||view==CHAT))action(view==THREADS);
        else if(k&(KEY_DUP|KEY_DDOWN|KEY_DLEFT|KEY_DRIGHT)){
            int step=k&KEY_DUP?-1:k&KEY_DDOWN?1:k&KEY_DLEFT?-5:5;
            if(view==CHAT||detail){
                scroll+=step;
                if(scroll>lines-24)scroll=lines-24;
                if(scroll<0)scroll=0;
            }else if(sel+step>=rows&&more){depth++;load(view,offsets[depth]);}
            else if(sel+step<0&&depth){depth--;load(view,offsets[depth]);sel=rows?rows-1:0;}
            else if(rows){sel+=step;if(sel<0)sel=0;if(sel>=rows)sel=rows-1;}
        }else if(view==CHAT && !liveKeys[current][0] && osGetTime()>nextRead && scroll+24>=lines && !*status){latest();dirty=true;}
        if(dirty){
            top.frameBuffer=(u16*)gfxGetFramebuffer(GFX_TOP,GFX_LEFT,NULL,NULL);
            bottom.frameBuffer=(u16*)gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,NULL,NULL);
            draw();
            gfxFlushBuffers();
            gfxSwapBuffers();
            dirty=false;
        }
        gspWaitForVBlank();
    }
    disconnectLive();if(ssl)sslcExit();
    json_decref(catalog);
    if(node)ts3ds_close(node);
    if(net)socExit();
    free(buf);gfxExit();return 0;
}

