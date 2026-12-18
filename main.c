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
static int view,sel,scroll,lines;
static bool detail;
static char project[128],thread[128],title[96],state[48],projectTitle[96];
static char history[4096][128],entry[2049];
static json_t *catalog;
static u64 nextRead;
/* Copies at most len source bytes for the 3DS fonts: control characters become
   spaces and common UTF-8 punctuation becomes its ASCII look-alike. */
static void copyn(char *dst,size_t cap,const char *src,size_t len){
    const unsigned char *s=(const unsigned char*)src;
    size_t i=0,o=0;
    while(i<len && s[i] && o+1<cap){
        unsigned c=s[i++];
        const char *alt=NULL;
        if(c>=0x80){
            int more=c>=0xf0?3:c>=0xe0?2:c>=0xc0?1:0;
            unsigned cp=c&(0x3f>>more);
            while(more-- && i<len && (s[i]&0xc0)==0x80)cp=cp<<6|(s[i++]&0x3f);
            alt=cp==0x2018||cp==0x2019?"'":cp==0x201c||cp==0x201d?"\"":cp==0x2013||cp==0x2014?"-":
                cp==0x2026?"...":cp==0x2022||cp==0xb7?"*":cp==0x2192?"->":cp==0xa0?" ":"?";
        }else if(c<32||c==127)alt=" ";
        if(!alt){dst[o++]=c;continue;}
        for(;*alt && o+1<cap;alt++)dst[o++]=*alt;
    }
    dst[o]=0;
}
static void copy(char *dst,size_t cap,const char *src){copyn(dst,cap,src,(size_t)-1);}
#define COPY(d,s) copy(d,sizeof(d),s)

/* Typography: the console's shared system font, scaled and anti-aliased in
   software. Falls back to the 8x8 console font if the sheets look wrong. */
#include <math.h>
enum {SMALL,BODY,LARGE};
static const u8 fontPx[3]={11,13,17};
typedef struct { u8 *a; u8 w,h; s8 left; u16 adv; } Glyph; /* adv in 1/16 px */
static Glyph glyphs[3][95];
static CFNT_s *sysFont;
static int sheetFlip=-1; /* -1 unknown, 0/1 sheet row order, 2 bitmap fallback */
static int texel(int sheet,int x,int y,int flip){
    TGLP_s *g=sysFont->finf.tglp;
    int w=g->sheetWidth,h=g->sheetHeight;
    if(x<0||y<0||x>=w||y>=h)return 0;
    int r=flip?y:h-1-y;
    int i=((r>>3)*(w>>3)+(x>>3))*64+((x&1)|(r&1)<<1|(x&2)<<1|(r&2)<<2|(x&4)<<2|(r&4)<<3);
    return g->sheetData[sheet*g->sheetSize+(i>>1)]>>((i&1)*4)&15;
}
static int glyphCell(unsigned ch,int *sheet,int *x0,int *y0,charWidthInfo_s **cw){
    int idx=fontGlyphIndexFromCodePoint(sysFont,ch);
    if(idx<0)return -1;
    TGLP_s *g=sysFont->finf.tglp;
    int per=g->nRows*g->nLines,in=idx%per;
    *sheet=idx/per;
    *x0=in%g->nRows*(g->cellWidth+1)+1;
    *y0=in/g->nRows*(g->cellHeight+1)+1;
    *cw=fontGetCharWidthInfo(sysFont,idx);
    return *cw?idx:-1;
}
static int ink(unsigned ch,int flip,int *centre){
    int sheet,x0,y0;charWidthInfo_s *cw;
    if(glyphCell(ch,&sheet,&x0,&y0,&cw)<0)return -1;
    int sum=0,ys=0;
    for(int y=0;y<sysFont->finf.tglp->cellHeight;y++)for(int x=0;x<cw->glyphWidth;x++){
        int v=texel(sheet,x0+x,y0+y,flip);sum+=v;ys+=v*y;
    }
    *centre=sum?ys/sum:0;
    return sum;
}
static void fontInit(void){
    sheetFlip=2;
    if(R_FAILED(fontEnsureMapped()))return;
    sysFont=fontGetSystemFont();
    TGLP_s *g=sysFont?sysFont->finf.tglp:NULL;
    /* 0xB is GPU_A4, the sheet format of the retail system fonts. */
    if(!g||g->sheetFmt!=0xB||!sysFont->finf.lineFeed||g->sheetWidth%8||g->sheetHeight%8||!g->nRows||!g->nLines)return;
    /* Keep the row order that draws known glyphs upright: an empty space,
       an inked '#', and '^' sitting above '_'. */
    for(int flip=0;flip<2;flip++){
        int a,up,low;
        if(!ink(' ',flip,&a) && ink('#',flip,&a)>60 && ink('^',flip,&up)>6 && ink('_',flip,&low)>6 && up<low){
            sheetFlip=flip;return;
        }
    }
}
static Glyph *glyph(int size,unsigned ch){
    if(ch<32||ch>126)ch='?';
    Glyph *g=&glyphs[size][ch-32];
    if(g->adv)return g;
    if(sheetFlip<0)fontInit();
    int sheet,x0,y0;charWidthInfo_s *cw=NULL;
    if(sheetFlip>1||glyphCell(ch,&sheet,&x0,&y0,&cw)<0){
        const ConsoleFont *f=&consoleGetDefault()->font;
        g->w=g->h=8;g->adv=8*16;g->a=malloc(64);
        if(g->a)for(int j=0;j<8;j++){
            unsigned bits=f->gfx[(ch-f->asciiOffset)*8+j];
            for(int b=0;b<8;b++)g->a[j*8+b]=bits&(128>>b)?255:0;
        }
        return g;
    }
    float sc=(float)fontPx[size]/sysFont->finf.lineFeed;
    int sw=cw->glyphWidth,sh=sysFont->finf.tglp->cellHeight,dw=sw*sc+1,dh=sh*sc+1;
    u16 *acc=calloc(dw*dh*2,sizeof(u16));
    g->a=malloc(dw*dh);
    if(acc && g->a){
        u16 *cnt=acc+dw*dh;
        for(int y=0;y<sh;y++)for(int x=0;x<sw;x++){
            int d=(int)(y*sc)*dw+(int)(x*sc);
            acc[d]+=texel(sheet,x0+x,y0+y,sheetFlip);cnt[d]++;
        }
        /* Slightly heavier than a plain average so small text stays crisp. */
        for(int i=0;i<dw*dh;i++){int v=cnt[i]?acc[i]*20/cnt[i]:0;g->a[i]=v>255?255:v;}
        g->w=dw;g->h=dh;
    }
    free(acc);
    g->left=(s8)(cw->left*sc);
    int adv=cw->charWidth*sc*16+0.5f;
    g->adv=adv>0?adv:1;
    return g;
}
static int advance(int size,unsigned ch){
    if(ch>=0x80)return (ch&0xc0)==0x80?0:glyph(size,'?')->adv;
    return glyph(size,ch)->adv;
}
static int lineH(int size){
    if(sheetFlip<0)fontInit();
    return sheetFlip>1?10:fontPx[size];
}
static int textW(const char *s,int size){
    int w=0;
    for(;*s;s++)w+=advance(size,(unsigned char)*s);
    return (w+15)/16;
}
/* Conversation layout on the top screen. latest() and pumpLive() keep the
   newest 24 lines in view; firstLine() maps that onto the rows shown here. */
#define CHAT_TOP 46
#define CHAT_LH 15
#define CHAT_VIS ((238-CHAT_TOP)/CHAT_LH)
#define CHAT_W 368
#define BUBBLE_W 268
static bool userText;
static void append(const char *s){
    if(!strcmp(s,"YOU"))userText=true;
    else if(!strcmp(s,"T3"))userText=false;
    int limit=(detail||!userText?CHAT_W:BUBBLE_W)*16;
    while(*s && lines<4096){
        int n=0,cut=-1,w=0;
        while(s[n] && s[n]!='\n' && n<120){
            w+=advance(BODY,(unsigned char)s[n]);
            if(w>limit && n)break;
            if(s[n]==' ')cut=n;
            n++;
        }
        if(s[n] && s[n]!='\n' && cut>n/3)n=cut;
        while(n && s[n] && ((unsigned char)s[n]&0xc0)==0x80)n--;
        if(!n && *s!='\n')n=1;
        copyn(history[lines++],sizeof history[0],s,n);
        s+=n;if(*s=='\n'||*s==' ')s++;
    }
}
#include "live.h"
static void latest(void){
    disconnectLive();
    if(*thread && view==CHAT && liveKeys[current][0]){
        status[0]=0;
        if(!openSocket(true)){disconnectLive();strcpy(status,"Live connection failed. Y retries");}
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
/* Sidebar model: projects expand inline to show their threads, as in the
   mobile app's thread navigation sidebar. */
#define MAXP 48
#define MAXT 24
typedef struct { char id[96],title[96],status[16]; bool waiting,settled; } Thr;
typedef struct { char id[96],title[96]; bool open,loaded,more; int cursor,n; Thr t[MAXT]; } Proj;
static Proj projs[MAXP];
static int nproj,projCursor;
static bool projMore,expandedFirst;
enum {R_PROJECT,R_THREAD,R_MORE,R_EMPTY,R_PROJMORE,R_TOOL,R_GROUP,R_INBOX,R_PAGE,R_PERIOD,R_STAT};
typedef struct { u8 kind,p,t; } Row;
static Row rowv[MAXP*(MAXT+2)+2];
static int nrows,listY,pressRow=-1,toolCount,toolSel,sideSel,sideY;
static bool focusVisible;
static u64 stopArmed;
#define LIST_TOP (view==TOOLS?40:70)
static int listBottom(void){return view==CHAT?194:240;}
static bool working(const char *s){
    return !strcmp(s,"running")||!strcmp(s,"starting")||!strcmp(s,"queued")||!strcmp(s,"preparing");
}
#include "tabs.h"
static int rowH(int i){
    switch(rowv[i].kind){
        case R_INBOX:return 37;
        case R_PROJECT:case R_PROJMORE:return 34;
        case R_MORE:case R_EMPTY:return 26;
        default:return 30;
    }
}
static int rowTop(int i){int y=0;while(i-->0)y+=rowH(i);return y;}
static int maxListY(void){
    int m=rowTop(nrows)+8-(listBottom()-LIST_TOP);
    return m>0?m:0;
}
static void clampList(void){int m=maxListY();if(listY>m)listY=m;if(listY<0)listY=0;}
static void ensureVisible(void){
    if(!nrows)return;
    int t=rowTop(sel),h=rowH(sel),area=listBottom()-LIST_TOP;
    if(t<listY)listY=t-4;
    if(t+h>listY+area)listY=t+h-area+4;
    clampList();
}
static int rowAt(int y){
    int top=LIST_TOP-listY;
    for(int i=0;i<nrows;i++){int h=rowH(i);if(y>=top&&y<top+h)return i;top+=h;}
    return -1;
}
static bool selectRow(int kind,int p,int t){
    for(int i=0;i<nrows;i++)if(rowv[i].kind==kind&&rowv[i].p==p&&(kind!=R_THREAD||rowv[i].t==t)){
        sel=i;ensureVisible();return true;
    }
    return false;
}
static void build(void){
    nrows=0;
    if(view==TOOLS){for(int i=0;i<toolCount;i++)rowv[nrows++]=(Row){R_TOOL,0,i};}
    else if(tab==STATUS_TAB){
        if(cursor)rowv[nrows++]=(Row){R_PAGE,0,0};
        for(int g=0;g<4;g++){
            rowv[nrows++]=(Row){R_GROUP,0,g};
            if(!folded[g])for(int j=0;j<total;j++)if(inbox[j].group==g)rowv[nrows++]=(Row){R_INBOX,0,j};
        }
        if(nextPage>=0)rowv[nrows++]=(Row){R_PAGE,0,1};
    }else if(tab==USAGE_TAB){
        rowv[nrows++]=(Row){R_PERIOD,0,0};
        for(int j=0;j<statCount;j++)rowv[nrows++]=(Row){R_STAT,0,j};
    }
    else{
        for(int p=0;p<nproj;p++){
            rowv[nrows++]=(Row){R_PROJECT,p,0};
            if(!projs[p].open)continue;
            if(projs[p].loaded&&!projs[p].n)rowv[nrows++]=(Row){R_EMPTY,p,0};
            for(int t=0;t<projs[p].n;t++)rowv[nrows++]=(Row){R_THREAD,p,t};
            if(projs[p].more)rowv[nrows++]=(Row){R_MORE,p,0};
        }
        if(projMore)rowv[nrows++]=(Row){R_PROJMORE,0,0};
    }
    if(sel>=nrows)sel=nrows?nrows-1:0;
    clampList();
}
static void fetchThreads(Proj *p,bool more){
    json_t *r=rpc("t3_thread_list",json_pack("{s:s,s:i,s:i}","projectId",p->id,"limit",more?10:6,"cursor",more?p->cursor:0));
    if(!r)return;
    if(!more)p->n=0;
    size_t i;json_t *item;
    json_array_foreach(GET(r,"threads"),i,item){
        if(p->n>=MAXT)break;
        Thr *t=&p->t[p->n++];
        COPY(t->id,str(item,"threadId"));COPY(t->title,str(item,"title"));COPY(t->status,str(item,"status"));
        t->waiting=json_is_true(GET(item,"waitingForInput"));
        t->settled=json_is_true(GET(item,"settled"));
    }
    p->more=json_is_integer(GET(r,"nextCursor"))&&p->n<MAXT;
    if(p->more)p->cursor=json_integer_value(GET(r,"nextCursor"));
    p->loaded=true;
    json_decref(r);
}
static void loadProjects(bool more){
    static char keep[MAXP][96],selProject[96],selThread[96];
    int kept=0,selKind=nrows&&view!=TOOLS?rowv[sel].kind:-1;
    selProject[0]=selThread[0]=0;
    if(selKind>=0&&selKind!=R_PROJMORE){
        COPY(selProject,projs[rowv[sel].p].id);
        if(selKind==R_THREAD)COPY(selThread,projs[rowv[sel].p].t[rowv[sel].t].id);
    }
    if(!more)for(int i=0;i<nproj;i++)if(projs[i].open)copy(keep[kept++],sizeof keep[0],projs[i].id);
    json_t *r=rpc("t3_project_list",json_pack("{s:i,s:i}","limit",18,"cursor",more?projCursor:0));
    if(!r){build();return;}
    if(!more)nproj=0;
    size_t i;json_t *item;
    json_array_foreach(GET(r,"projects"),i,item){
        if(nproj>=MAXP)break;
        Proj *p=&projs[nproj++];
        memset(p,0,sizeof *p);
        COPY(p->id,str(item,"id"));COPY(p->title,str(item,"title"));
        for(int j=0;j<kept;j++)if(!strcmp(keep[j],p->id))p->open=true;
        if(*thread&&!strcmp(project,p->id))p->open=true;
    }
    projMore=json_is_integer(GET(r,"nextCursor"))&&nproj<MAXP;
    if(projMore)projCursor=json_integer_value(GET(r,"nextCursor"));
    json_decref(r);
    if(!expandedFirst&&nproj){expandedFirst=true;projs[0].open=true;}
    for(int p=0;p<nproj;p++)if(projs[p].open&&!projs[p].loaded)fetchThreads(&projs[p],false);
    build();
    for(int p=0;p<nproj && *selProject;p++)if(!strcmp(projs[p].id,selProject)){
        int t=-1;
        for(int j=0;j<projs[p].n;j++)if(!strcmp(projs[p].t[j].id,selThread))t=j;
        if(t<0||!selectRow(R_THREAD,p,t))selectRow(R_PROJECT,p,0);
        break;
    }
}
static void toggleProject(int p){
    projs[p].open=!projs[p].open;
    if(projs[p].open&&!projs[p].loaded)fetchThreads(&projs[p],false);
    build();selectRow(R_PROJECT,p,0);
}
static bool keyboard(const char *hint,const char *initial){
    SwkbdState kb;swkbdInit(&kb,SWKBD_TYPE_NORMAL,2,512);
    swkbdSetHintText(&kb,hint);swkbdSetInitialText(&kb,initial);
    swkbdSetButton(&kb,SWKBD_BUTTON_RIGHT,"Confirm",true);
    return swkbdInputText(&kb,entry,sizeof entry)==SWKBD_BUTTON_RIGHT && entry[0];
}
static int firstLine(void){
    int f=scroll+24-CHAT_VIS,m=lines>CHAT_VIS?lines-CHAT_VIS:0;
    return f<0?0:f>m?m:f;
}
static void setFirst(int f){
    int m=lines>CHAT_VIS?lines-CHAT_VIS:0;
    if(f>m)f=m;
    if(f<0)f=0;
    scroll=f-24+CHAT_VIS;
}
static void openThread(int p,int t){
    Proj *pr=&projs[p];Thr *th=&pr->t[t];
    COPY(project,pr->id);COPY(projectTitle,pr->title);COPY(thread,th->id);
    COPY(title,*th->title?th->title:"Untitled thread");COPY(state,th->status);
    view=CHAT;detail=false;lines=scroll=0;stopArmed=0;
    latest();
    build();selectRow(R_THREAD,p,t);
}
static void newThread(int p){
    Proj *pr=&projs[p];
    char hint[96];snprintf(hint,sizeof hint,"New thread in %.60s",pr->title);
    if(!keyboard(hint,""))return;
    char shortTitle[60],id[96];COPY(shortTitle,entry);
    json_t *r=rpc("t3_thread_launch",json_pack("{s:s,s:s,s:s,s:s}","projectId",pr->id,"title",shortTitle,"message",entry,"runtimeMode","approval-required"));
    if(!r)return;
    COPY(id,str(r,"threadId"));json_decref(r);
    pr->open=true;fetchThreads(pr,false);
    int t=-1;
    for(int j=0;j<pr->n;j++)if(!strcmp(pr->t[j].id,id))t=j;
    if(t<0&&*id){
        if(pr->n==MAXT)pr->n--;
        memmove(&pr->t[1],&pr->t[0],sizeof(Thr)*pr->n);pr->n++;
        memset(&pr->t[0],0,sizeof(Thr));
        COPY(pr->t[0].id,id);COPY(pr->t[0].title,shortTitle);strcpy(pr->t[0].status,"queued");
        t=0;
    }
    build();
    if(t>=0)openThread(p,t);else selectRow(R_PROJECT,p,0);
}
#include "voice.h"
static void sendDraft(const char *draft){
    if(!*thread||!keyboard("Message T3",draft))return;
    json_t *r=rpc("t3_thread_send",json_pack("{s:s,s:s,s:s}","threadId",thread,"message",entry,"mode","queue"));
    if(!r)return;
    json_decref(r);latest();
}
static void sendMessage(void){sendDraft("");}
static void stopRun(void){
    if(stopArmed<=osGetTime()){stopArmed=osGetTime()+3000;return;}
    stopArmed=0;
    json_t *r=rpc("t3_thread_interrupt",json_pack("{s:s}","threadId",thread));
    if(r){json_decref(r);latest();}
}
static void loadTools(void){
    json_t *r=rpc(NULL,json_object());
    if(r){json_decref(catalog);catalog=r;}
    toolCount=json_array_size(GET(catalog,"tools"));
    if(toolCount>200)toolCount=200;
}
static void enterTools(void){
    if(view==TOOLS)return;
    sideSel=sel;sideY=listY;view=TOOLS;detail=false;sel=listY=0;
    if(!catalog)loadTools();
    build();
}
static void leaveTools(void){
    view=*thread?CHAT:PROJECTS;detail=false;lines=scroll=0;
    sel=sideSel;listY=sideY;
    build();ensureVisible();
    if(*thread)latest();
}
static void toolAction(int t){
    json_t *tool=json_array_get(GET(catalog,"tools"),t);
    if(!tool)return;
    if(!detail||toolSel!=t){
        toolSel=t;detail=true;lines=0;
        append(str(tool,"name"));append(str(tool,"description"));append("\n");
        char *s=json_dumps(GET(tool,"inputSchema"),JSON_INDENT(2));
        if(s){append(s);free(s);}
        setFirst(0);return;
    }
    char name[128],initial[192]="{}";
    COPY(name,str(tool,"name"));
    if(*thread && GET(GET(GET(tool,"inputSchema"),"properties"),"threadId"))
        snprintf(initial,sizeof initial,"{\"threadId\":\"%s\"}",thread);
    if(!keyboard("Run with JSON arguments",initial))return;
    json_t *args=json_loads(entry,JSON_REJECT_DUPLICATES,NULL);
    if(!json_is_object(args)){json_decref(args);strcpy(status,"Expected a JSON object");return;}
    json_t *r=rpc(name,args);
    if(r){
        char *s=json_dumps(r,JSON_INDENT(2)|JSON_ENCODE_ANY);
        lines=0;if(s){append(s);free(s);}json_decref(r);
        setFirst(0);
    }
}
static void chooseTab(int next){
    tabSel[tab]=sel;tabY[tab]=listY;
    tab=next;sel=tabSel[tab];listY=tabY[tab];status[0]=0;
    if(tab==STATUS_TAB)fetchInbox(cursor);
    if(tab==USAGE_TAB)fetchUsage();
    build();
}
static void refresh(void){
    if(view!=TOOLS && tab!=PROJECT_TAB){chooseTab(tab);return;}
    if(view==TOOLS){loadTools();build();return;}
    loadProjects(false);
    if(*thread)latest();
}
static void switchHost(void){
    if(count<2)return;
    tab=cursor=total=statCount=0;nextPage=-1;
    memset(tabSel,0,sizeof tabSel);memset(tabY,0,sizeof tabY);
    current=(current+1)%count;
    session[0]=thread[0]=project[0]=title[0]=state[0]=projectTitle[0]=0;
    detail=false;lines=scroll=0;view=PROJECTS;
    latest(); /* with no thread this only drops the old host's stream */
    json_decref(catalog);catalog=NULL;toolCount=0;
    nproj=nrows=sel=listY=0;expandedFirst=false;
    loadProjects(false);
}
static void openMenu(int mode){
    if(mode==TOOLS){enterTools();return;}
    view=mode==CHAT&&*thread?CHAT:PROJECTS;
    if(view==CHAT)latest();
    else loadProjects(false);
    build();
}
static void activateRow(int i){
    if(i<0||i>=nrows)return;
    Row r=rowv[i];
    sel=i;
    switch(r.kind){
        case R_GROUP:folded[r.t]=!folded[r.t];build();break;
        case R_INBOX:{
            Inbox *a=&inbox[r.t];
            COPY(thread,a->th.id);COPY(title,a->th.title);COPY(state,a->th.status);
            COPY(project,a->pid);COPY(projectTitle,projectName(a->pid));
            view=CHAT;detail=false;lines=scroll=0;stopArmed=0;latest();ensureVisible();break;
        }
        case R_PAGE:fetchInbox(r.t?nextPage:cursor>=100?cursor-100:0);sel=listY=0;build();break;
        case R_PERIOD:period=(period+1)%4;chooseTab(tab);break;
        case R_STAT:break;
        case R_PROJECT:toggleProject(r.p);break;
        case R_THREAD:openThread(r.p,r.t);break;
        case R_MORE:fetchThreads(&projs[r.p],true);build();break;
        case R_EMPTY:newThread(r.p);break;
        case R_PROJMORE:loadProjects(true);break;
        case R_TOOL:toolAction(r.t);break;
    }
}
static void collapseOrParent(void){
    if(!nrows)return;
    Row r=rowv[sel];
    if(r.kind==R_PROJECT){if(projs[r.p].open)toggleProject(r.p);}
    else if(r.kind!=R_PROJMORE)selectRow(R_PROJECT,r.p,0);
}
static void back(void){
    if(view!=TOOLS){if(tab)chooseTab(0);else collapseOrParent();return;}
    if(detail){detail=false;lines=scroll=0;}
    else leaveTools();
}
static void compose(void){
    if(tab && view!=TOOLS){if(*thread)sendMessage();else chooseTab(0);return;}
    if(view==TOOLS||!nrows){if(view!=TOOLS)sendMessage();return;}
    Row r=rowv[sel];
    if(*thread&&view==CHAT&&r.kind!=R_PROJECT)sendMessage();
    else if(r.kind!=R_PROJMORE)newThread(r.p);
}

/* Drawing */
#define RGB(r,g,b) (u16)(((r)>>3)<<11|((g)>>2)<<5|((b)>>3))
#define BG RGB(16,16,19)
#define DRAWER RGB(23,23,27)
#define PANEL RGB(36,36,43)
#define RAISED RGB(50,50,61)
#define LINE RGB(42,42,50)
#define INK RGB(238,238,242)
#define SOFT RGB(198,198,208)
#define MUTED RGB(136,136,150)
#define ACCENT RGB(129,140,248)
#define GREEN RGB(74,222,128)
#define AMBER RGB(251,191,36)
#define RED RGB(248,113,113)
#define BUBBLE RGB(44,46,66)
static int clipTop=0,clipBottom=240;
static inline void blend(PrintConsole *c,int x,int y,u16 col,int a){
    if(a<=0||y<clipTop||y>=clipBottom||x<0||x>=(c==&top?400:320))return;
    u16 *p=&c->frameBuffer[x*240+239-y];
    if(a>=255){*p=col;return;}
    u16 d=*p;
    int r=((d>>11)*(255-a)+(col>>11)*a)/255;
    int g=((d>>5&63)*(255-a)+(col>>5&63)*a)/255;
    int b=((d&31)*(255-a)+(col&31)*a)/255;
    *p=r<<11|g<<5|b;
}
static void box(PrintConsole *c,int x,int y,int w,int h,int radius,u16 color){
    if(!radius){
        int x0=x<0?0:x,x1=x+w>(c==&top?400:320)?(c==&top?400:320):x+w;
        int y0=y<clipTop?clipTop:y,y1=y+h>clipBottom?clipBottom:y+h;
        for(int i=x0;i<x1;i++){u16 *col=&c->frameBuffer[i*240+239];for(int j=y0;j<y1;j++)col[-j]=color;}
        return;
    }
    for(int j=0;j<h;j++)for(int i=0;i<w;i++){
        float dx=i<radius?radius-i-.5f:i>=w-radius?i+.5f-(w-radius):0;
        float dy=j<radius?radius-j-.5f:j>=h-radius?j+.5f-(h-radius):0;
        int a=255;
        if(dx>0&&dy>0){float e=radius+.5f-sqrtf(dx*dx+dy*dy);a=e<=0?0:e>=1?255:(int)(e*255);}
        blend(c,x+i,y+j,color,a);
    }
}
/* dir: 0 right, 1 down, 2 left, 3 up; centred on x,y. */
static void chevron(PrintConsole *c,int x,int y,int dir,u16 col){
    for(int i=-3;i<=3;i++){
        int along=3-abs(i);
        int px=dir==0?x-2+along:dir==2?x+2-along:x+i;
        int py=dir==1?y-2+along:dir==3?y+2-along:y+i;
        blend(c,px,py,col,255);
        if(dir==0||dir==2)blend(c,px+(dir==0?-1:1),py,col,255);
        else blend(c,px,py+(dir==1?-1:1),col,255);
    }
}
static void plus(PrintConsole *c,int x,int y,u16 col){
    box(c,x-5,y-1,11,2,0,col);box(c,x-1,y-5,2,11,0,col);
}
static void refreshIcon(PrintConsole *c,int cx,int cy,u16 col){
    int r=5;
    for(int j=-r-1;j<=r+1;j++)for(int i=-r-1;i<=r+1;i++){
        if(i>0&&j<0&&-j<i*2)continue;
        float e=1.2f-fabsf(sqrtf(i*i+j*j)-r);
        if(e>0)blend(c,cx+i,cy+j,col,e>=1?255:(int)(e*255));
    }
    for(int k=0;k<4;k++)box(c,cx+1+k,cy-6-(3-k),1,2*(3-k)+1,0,col);
}
static void blit(PrintConsole *c,int x,int y,Glyph *g,u16 col){
    if(!g->a||!g->w)return;
    for(int j=0;j<g->h;j++)for(int i=0;i<g->w;i++)blend(c,x+i,y+j,col,g->a[j*g->w+i]);
}
/* Draws s from its top-left corner; maxw>0 truncates with an ellipsis.
   Returns the x after the text. */
static int text(PrintConsole *c,int x,int y,const char *s,int size,u16 col,int maxw){
    glyph(size,' ');
    if(sheetFlip>1)y+=(lineH(size)-8)/2;
    int pen=x*16,end=maxw>0?(x+maxw)*16:1<<30;
    bool cut=maxw>0&&textW(s,size)>maxw;
    if(cut)end-=textW("...",size)*16;
    for(;*s;s++){
        Glyph *g=glyph(size,(unsigned char)*s);
        if(cut&&pen+g->adv>end)break;
        blit(c,pen/16+g->left,y,g,col);pen+=g->adv;
    }
    if(cut)for(int i=0;i<3;i++){Glyph *g=glyph(size,'.');blit(c,pen/16+g->left,y,g,col);pen+=g->adv;}
    return (pen+15)/16;
}
/* Draws at most width characters; notice() uses it before the UI is up. */
static void label(PrintConsole *c,int x,int y,const char *s,int width,u16 color){
    char buf[128];
    copyn(buf,sizeof buf,s,width>0?(size_t)width:0);
    text(c,x,y,buf,BODY,color,(c==&top?400:320)-x-4);
}
#define MID(y,h,size) ((y)+((h)-lineH(size))/2)
static u16 statusColor(const char *s,bool waiting){
    if(waiting||!strcmp(s,"waiting"))return AMBER;
    if(!strcmp(s,"failed"))return RED;
    if(working(s))return ACCENT;
    return 0;
}
static const char *statusLabel(const char *s){
    if(working(s))return "Working";
    if(!strcmp(s,"waiting"))return "Needs you";
    if(!strcmp(s,"failed"))return "Failed";
    if(!strcmp(s,"completed"))return "Done";
    if(!strcmp(s,"interrupted")||!strcmp(s,"cancelled"))return "Stopped";
    if(!strcmp(s,"idle"))return "Idle";
    return s;
}
static void drawTop(void){
    box(&top,0,0,400,240,0,BG);
    const char *head=detail?"Tool details":*title?title:"T3 Code";
    char sub[160];
    if(detail&&view==TOOLS)snprintf(sub,sizeof sub,"%s",str(json_array_get(GET(catalog,"tools"),toolSel),"name"));
    else if(*thread)snprintf(sub,sizeof sub,"%s  /  %s",*projectTitle?projectTitle:"Project",hosts[current].name);
    else snprintf(sub,sizeof sub,"%s",hosts[current].name);
    int right=388;
    if(!detail&&*thread&&*state){
        const char *label=statusLabel(state);
        u16 dot=statusColor(state,false);
        int w=textW(label,SMALL)+(dot?26:18),x=388-w;
        box(&top,x,9,w,22,11,PANEL);
        if(dot)box(&top,x+10,17,6,6,3,dot);
        text(&top,x+(dot?20:9),MID(9,22,SMALL),label,SMALL,SOFT,0);
        right=x-10;
    }
    text(&top,14,5,head,LARGE,INK,right-14);
    text(&top,14,7+lineH(LARGE),sub,SMALL,MUTED,right-14);
    box(&top,0,CHAT_TOP-5,400,1,0,LINE);
    if(!lines){
        const char *a=*thread?"Loading conversation...":view==TOOLS?"Choose a tool":"Pick a thread";
        const char *b=*thread||view==TOOLS?"":"Your projects and threads are on the touch screen.";
        text(&top,200-textW(a,BODY)/2,104,a,BODY,*thread?MUTED:INK,0);
        text(&top,200-textW(b,SMALL)/2,126,b,SMALL,MUTED,0);
        if(!*thread&&view!=TOOLS){
            const char *c="A open   X new thread   Y refresh   SELECT tools";
            text(&top,200-textW(c,SMALL)/2,206,c,SMALL,MUTED,0);
        }
        return;
    }
    int first=firstLine(),last=first+CHAT_VIS;
    if(last>lines)last=lines;
    short bx[CHAT_VIS];
    memset(bx,0,sizeof bx);
    clipTop=CHAT_TOP-3;
    if(!detail){
        /* User messages sit in right-aligned bubbles sized to their widest line. */
        int speaker=0,start=0,end=-1,widest=0;
        for(int i=0;i<=lines;i++){
            const char *s=i<lines?history[i]:"T3";
            bool you=!strcmp(s,"YOU");
            if(you||!strcmp(s,"T3")){
                if(speaker==1&&end>=start&&end>=first&&start<last){
                    int w=widest+24,x=392-w;
                    int y0=CHAT_TOP+(start-first)*CHAT_LH-3,y1=CHAT_TOP+(end-first+1)*CHAT_LH+1;
                    box(&top,x,y0,w,y1-y0,y1-y0<20?(y1-y0)/2:10,BUBBLE);
                    for(int j=start;j<=end;j++)if(j>=first&&j<last)bx[j-first]=x+12;
                }
                if(i>=last)break;
                speaker=you?1:2;start=i+1;end=-1;widest=0;
            }else if(speaker==1&&*s){end=i;int w=textW(s,BODY);if(w>widest)widest=w;}
        }
    }
    for(int i=first;i<last;i++){
        const char *s=history[i];
        int y=CHAT_TOP+(i-first)*CHAT_LH;
        if(!detail&&!strcmp(s,"YOU")){text(&top,390-textW("You",SMALL),y+3,"You",SMALL,MUTED,0);continue;}
        if(!detail&&!strcmp(s,"T3")){box(&top,15,y+6,6,6,3,ACCENT);text(&top,26,y+3,"T3 Code",SMALL,ACCENT,0);continue;}
        int x=bx[i-first]?bx[i-first]:14,size=BODY;
        u16 col=bx[i-first]?INK:SOFT;
        bool heading=false;
        const char *p=s;
        if(!detail&&!bx[i-first]){
            if(*p=='#'){while(*p=='#')p++;while(*p==' ')p++;heading=true;col=INK;}
            else if(!strncmp(p,"```",3)){col=MUTED;size=SMALL;}
        }
        char buf[128];int o=0;
        for(;*p&&o<127;p++){if(!detail&&p[0]=='*'&&p[1]=='*'){p++;continue;}buf[o++]=*p;}
        buf[o]=0;
        text(&top,x,y,buf,size,col,0);
        if(heading)text(&top,x+1,y,buf,size,col,0);
    }
    clipTop=0;
    if(lines>CHAT_VIS){
        int track=240-CHAT_TOP-6,h=track*CHAT_VIS/lines;
        if(h<14)h=14;
        int y=CHAT_TOP+(track-h)*first/(lines-CHAT_VIS);
        box(&top,395,y,3,h,1,RAISED);
    }
}
static void drawRow(int i,int y,int h){
    Row r=rowv[i];
    Proj *p=&projs[r.p];
    bool focus=(focusVisible&&i==sel)||i==pressRow;
    u16 fill=i==pressRow?RAISED:PANEL;
    switch(r.kind){
    case R_GROUP:{
        int n=0;for(int j=0;j<total;j++)n+=inbox[j].group==r.t;
        char line[48];snprintf(line,sizeof line,"%s   %d",sections[r.t],n);
        if(focus)box(&bottom,6,y+1,308,h-2,9,fill);
        text(&bottom,14,MID(y,h,BODY),line,BODY,INK,255);
        chevron(&bottom,296,y+h/2,folded[r.t]?0:1,MUTED);break;
    }
    case R_INBOX:{
        Inbox *a=&inbox[r.t];bool open=!strcmp(thread,a->th.id);
        if(open||focus)box(&bottom,6,y+1,308,h-2,9,open?RAISED:fill);
        u16 dot=statusColor(a->th.status,a->th.waiting);
        if(dot)box(&bottom,14,y+14,6,6,3,dot);
        text(&bottom,28,y+2,*a->th.title?a->th.title:"Untitled thread",BODY,INK,278);
        text(&bottom,28,y+19,projectName(a->pid),SMALL,MUTED,278);break;
    }
    case R_PAGE:text(&bottom,18,MID(y,h,BODY),r.t?"Older threads":"Newer threads",BODY,ACCENT,280);break;
    case R_PERIOD:
        for(int j=0;j<4;j++){
            if(j==period)box(&bottom,9+j*76,y+2,72,26,10,RAISED);
            text(&bottom,20+j*76,MID(y,h,SMALL),((const char*[]){"Today","7 days","30 days","90 days"})[j],SMALL,j==period?INK:MUTED,64);
        }break;
    case R_STAT:text(&bottom,14,MID(y,h,BODY),stats[r.t],r.t?SMALL:BODY,r.t?SOFT:GREEN,292);break;
    case R_PROJECT:{
        if(focus)box(&bottom,6,y+2,308,h-4,10,fill);
        static const u16 tones[6]={RGB(129,140,248),RGB(52,211,153),RGB(251,146,60),RGB(244,114,182),RGB(56,189,248),RGB(250,204,21)};
        unsigned hash=0;for(const char *s=p->title;*s;s++)hash=hash*31+(unsigned char)*s;
        box(&bottom,14,y+(h-20)/2,20,20,6,tones[hash%6]);
        char initial[2]={p->title[0]>='a'&&p->title[0]<='z'?p->title[0]-32:p->title[0]?p->title[0]:'?',0};
        text(&bottom,24-textW(initial,SMALL)/2,MID(y,h,SMALL),initial,SMALL,BG,0);
        int end=text(&bottom,42,MID(y,h,BODY),*p->title?p->title:"Untitled project",BODY,INK,196);
        if(!p->open&&p->loaded&&p->n){
            char n[8];snprintf(n,sizeof n,"%d%s",p->n,p->more?"+":"");
            text(&bottom,end+8,MID(y,h,SMALL),n,SMALL,MUTED,0);
        }
        plus(&bottom,270,y+h/2,MUTED);
        chevron(&bottom,299,y+h/2,p->open?1:0,MUTED);
        break;
    }
    case R_THREAD:{
        Thr *t=&p->t[r.t];
        bool open=view==CHAT&&!strcmp(t->id,thread);
        if(open)box(&bottom,6,y+1,308,h-2,10,i==pressRow?PANEL:RAISED);
        else if(focus)box(&bottom,6,y+1,308,h-2,10,fill);
        if(open)box(&bottom,9,y+9,3,h-18,1,ACCENT);
        if(open&&focusVisible&&i==sel)box(&bottom,6,y+h-3,308,1,0,ACCENT);
        u16 dot=statusColor(open&&*state?state:t->status,t->waiting);
        if(dot)box(&bottom,24,y+h/2-3,6,6,3,dot);
        text(&bottom,38,MID(y,h,BODY),*t->title?t->title:"Untitled thread",BODY,open?INK:t->settled?MUTED:SOFT,262);
        break;
    }
    case R_MORE:
        if(focus)box(&bottom,6,y+1,308,h-2,10,fill);
        chevron(&bottom,42,y+h/2,1,MUTED);
        text(&bottom,54,MID(y,h,SMALL),"Show more",SMALL,MUTED,0);
        break;
    case R_EMPTY:
        if(focus)box(&bottom,6,y+1,308,h-2,10,fill);
        text(&bottom,38,MID(y,h,SMALL),"No threads yet. Tap to start one.",SMALL,MUTED,0);
        break;
    case R_PROJMORE:
        if(focus)box(&bottom,6,y+2,308,h-4,10,fill);
        chevron(&bottom,24,y+h/2,1,ACCENT);
        text(&bottom,38,MID(y,h,BODY),"Show more projects",BODY,ACCENT,0);
        break;
    case R_TOOL:{
        bool shown=detail&&r.t==toolSel;
        if(shown)box(&bottom,6,y+1,308,h-2,10,RAISED);
        else if(focus)box(&bottom,6,y+1,308,h-2,10,fill);
        if(shown)box(&bottom,9,y+9,3,h-18,1,ACCENT);
        text(&bottom,20,MID(y,h,BODY),str(json_array_get(GET(catalog,"tools"),r.t),"name"),BODY,shown?INK:SOFT,280);
        break;
    }
    }
}
static void drawBottom(void){
    box(&bottom,0,0,320,240,0,DRAWER);
    if(view==TOOLS){
        chevron(&bottom,16,19,2,INK);
        text(&bottom,28,MID(7,24,LARGE),"Tools",LARGE,INK,0);
        if(detail){
            box(&bottom,232,7,44,24,12,ACCENT);
            text(&bottom,254-textW("Run",SMALL)/2,MID(7,24,SMALL),"Run",SMALL,BG,0);
        }
    }else{
        const char *name=hosts[current].name;
        int w=textW(name,SMALL)+(count>1?44:32);
        if(w>200)w=200;
        box(&bottom,8,7,w,24,12,PANEL);
        box(&bottom,18,16,6,6,3,GREEN);
        text(&bottom,30,MID(7,24,SMALL),name,SMALL,INK,w-(count>1?44:32));
        if(count>1)chevron(&bottom,8+w-14,19,1,MUTED);
        box(&bottom,226,7,50,24,12,PANEL);
        text(&bottom,251-textW("Tools",SMALL)/2,MID(7,24,SMALL),"Tools",SMALL,SOFT,0);
    }
    box(&bottom,282,7,30,24,12,PANEL);
    refreshIcon(&bottom,297,19,SOFT);
    box(&bottom,0,37,320,1,0,LINE);

    if(view!=TOOLS)for(int j=0;j<3;j++){
        const char *name=((const char*[]){"Projects","Threads","Usage"})[j];
        if(tab==j)box(&bottom,7+j*103,40,100,26,10,RAISED);
        text(&bottom,57+j*103-textW(name,BODY)/2,MID(40,26,BODY),name,BODY,tab==j?INK:MUTED,98);
    }
    int bottomY=listBottom();
    clipTop=LIST_TOP-2;clipBottom=bottomY;
    int y=LIST_TOP-listY;
    for(int i=0;i<nrows;i++){
        int h=rowH(i);
        if(y+h>LIST_TOP&&y<bottomY)drawRow(i,y,h);
        y+=h;
    }
    if(!nrows){
        const char *e=view==TOOLS?"No tools loaded":"No projects yet";
        text(&bottom,160-textW(e,BODY)/2,100,e,BODY,MUTED,0);
        text(&bottom,160-textW("Press Y to refresh",SMALL)/2,122,"Press Y to refresh",SMALL,MUTED,0);
    }
    int content=rowTop(nrows)+8,area=bottomY-LIST_TOP;
    if(content>area){
        int h=area*area/content;
        if(h<16)h=16;
        box(&bottom,315,LIST_TOP+(area-h)*listY/(content-area),3,h,1,RAISED);
    }
    clipTop=0;clipBottom=240;

    if(view==CHAT){
        bool run=working(state),armed=stopArmed>osGetTime();
        int px=8,cy=199;
        box(&bottom,0,194,320,1,0,LINE);
        if(run){
            box(&bottom,8,cy,36,36,18,armed?RED:PANEL);
            box(&bottom,22,cy+14,8,8,2,armed?BG:RED);
            px=50;
        }
        box(&bottom,px,cy,312-px,36,18,PANEL);
        text(&bottom,px+16,MID(cy,36,BODY),armed?"Tap stop again to interrupt":"Message T3",BODY,MUTED,226-px-16);
        box(&bottom,231,cy+2,43,32,14,RAISED);
        text(&bottom,241,MID(cy,36,BODY),"Mic",BODY,INK,32);
        box(&bottom,278,cy+4,28,28,14,ACCENT);
        box(&bottom,291,cy+11,2,14,0,BG);
        chevron(&bottom,292,cy+13,3,BG);
    }
    if(*status){
        int sy=bottomY-32;
        box(&bottom,8,sy,304,26,13,RAISED);
        text(&bottom,20,MID(sy,26,SMALL),status,SMALL,INK,280);
    }
}
static void draw(void){drawTop();drawBottom();}

/* Touch: drag the list to scroll it, tap to act on release. */
static int touchX0,touchY0,listY0;
static bool touching,dragging;
static void tap(int x,int y){
    if(y<38){
        if(x>=282)refresh();
        else if(view==TOOLS){
            if(x<120)back();
            else if(detail&&x>=228)toolAction(toolSel);
        }else if(x>=222)enterTools();
        else if(x<210)switchHost();
        return;
    }
    if(view!=TOOLS && y<70){chooseTab(x<110?0:x<213?1:2);return;}
    if(y<listBottom()){
        int i=rowAt(y);
        if(i<0)return;
        sel=i;
        if(rowv[i].kind==R_PERIOD){period=x<85?0:x<161?1:x<237?2:3;chooseTab(tab);}
        else if(rowv[i].kind==R_PROJECT&&x>=254&&x<286)newThread(rowv[i].p);
        else activateRow(i);
        return;
    }
    if(view==CHAT){
        if(working(state)&&x<47)stopRun();
        else if(x>=226 && x<276){bool resume=ws!=NULL;
            if(resume)disconnectLive();
            status[0]=0;
            if(dictate())sendDraft(transcript);
            if(resume && !ws){
                char saved[sizeof status];
                memcpy(saved,status,sizeof saved);
                latest();
                if(*saved)memcpy(status,saved,sizeof status);
            }}
        else sendMessage();
    }
}
static bool input(u32 k){
    bool changed=false;
    if(stopArmed&&osGetTime()>stopArmed){stopArmed=0;changed=true;}
    if(k&KEY_TOUCH){
        touchPosition t;hidTouchRead(&t);
        touchX0=t.px;touchY0=t.py;listY0=listY;touching=true;dragging=focusVisible=false;
        pressRow=touchY0>=LIST_TOP&&touchY0<listBottom()?rowAt(touchY0):-1;
        return true;
    }
    if(touching){
        if(hidKeysHeld()&KEY_TOUCH){
            touchPosition t;hidTouchRead(&t);
            if(!dragging&&pressRow>=0&&abs(t.py-touchY0)>6){dragging=true;pressRow=-1;}
            if(!dragging)return changed;
            int before=listY;
            listY=listY0-(t.py-touchY0);clampList();
            return changed||listY!=before;
        }
        touching=false;pressRow=-1;
        if(!dragging)tap(touchX0,touchY0);
        return true;
    }
    if(!k)return changed;
    if(k&KEY_SELECT){if(view==TOOLS)leaveTools();else enterTools();}
    else if(k&KEY_B)back();
    else if(k&KEY_Y)refresh();
    else if(k&KEY_A)activateRow(sel);
    else if(k&KEY_X)compose();
    else if(k&(KEY_DUP|KEY_DDOWN)){
        focusVisible=true;
        if(nrows){sel+=k&KEY_DUP?-1:1;if(sel<0)sel=0;if(sel>=nrows)sel=nrows-1;ensureVisible();}
    }else if(k&KEY_DLEFT){focusVisible=true;back();}
    else if(k&KEY_DRIGHT){
        focusVisible=true;
        if(nrows&&rowv[sel].kind==R_PROJECT&&projs[rowv[sel].p].open){if(sel+1<nrows){sel++;ensureVisible();}}
        else activateRow(sel);
    }else if(k&(KEY_CPAD_UP|KEY_CPAD_DOWN|KEY_CSTICK_UP|KEY_CSTICK_DOWN|KEY_L|KEY_R|KEY_ZL|KEY_ZR)){
        int page=CHAT_VIS-2;
        int step=k&(KEY_L|KEY_ZL)?-page:k&(KEY_R|KEY_ZR)?page:k&(KEY_CPAD_UP|KEY_CSTICK_UP)?-1:1;
        setFirst(firstLine()+step);
    }
    return true;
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
    cfg.max_peers=32;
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
        u32 k=hidKeysDown()|(hidKeysDownRepeat()&(KEY_DUP|KEY_DDOWN|KEY_DLEFT|KEY_DRIGHT|KEY_CPAD_UP|KEY_CPAD_DOWN|KEY_CSTICK_UP|KEY_CSTICK_DOWN));
        if(k&KEY_START)break;
        if(!ready){gspWaitForVBlank();continue;}
        ts3ds_poll(node);
        if(k)dirty=true;
        if(pumpLive())dirty=true;
        if(input(k))dirty=true;
        else if(view==CHAT && !liveKeys[current][0] && osGetTime()>nextRead && scroll+24>=lines && !*status){latest();dirty=true;}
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

