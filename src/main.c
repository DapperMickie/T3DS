#define _GNU_SOURCE
#include <jansson.h>
#include <strings.h>
#include <3ds.h>
#ifndef T3DS_SIM
#include <ts3ds.h>
#include <arpa/inet.h>
#include <malloc.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

unsigned int __stacksize__ = 256 * 1024;

#define DIR3 "sdmc:/3ds/T3DS/"
typedef struct { char name[28], ip[16], key[1025]; unsigned port; bool paired; time_t expires; } Host;
static Host hosts[8];
static int count,current;
static char session[192],status[96];
static char liveKeys[8][1025];
static PrintConsole top,bottom;
#ifndef T3DS_SIM
static ts3ds *node;
static char auth[512];
static void notice(const char *s);
static void showPending(const char *message,bool canCancel);
static const char *pendingLabel;
static u64 pendingSince;
static bool pendingVisible,cancellable,cancelled;
static bool keepWaiting(void){
    if(!pendingLabel||osGetTime()-pendingSince<260)return true;
    if(!pendingVisible){showPending(pendingLabel,cancellable);pendingVisible=true;}
    if(cancellable){
        hidScanInput();
        if(hidKeysDown()&KEY_B){cancelled=true;return false;}
    }
    return true;
}
#endif
#define GET json_object_get
static int minInt(int a,int b){return a<b?a:b;}
static int maxInt(int a,int b){return a>b?a:b;}
static const char *str(json_t *v,const char *k){
    const char *s=json_string_value(GET(v,k)); return s?s:"";
}
#ifndef T3DS_SIM
static bool transfer(ts3ds_conn *conn, void *data, size_t size, bool writing) {
    char *p = data;
    u64 deadline = osGetTime() + 85000;
    while (size && osGetTime() < deadline && keepWaiting()) {
        ts3ds_poll(node);
        ssize_t n = writing ? ts3ds_conn_write(conn,p,size) : ts3ds_conn_read(conn,p,size);
        if (n == TS3DS_ERR_AGAIN) { svcSleepThread(3000000); continue; }
        if (n <= 0) return false;
        size -= n;
        p += n;
    }
    return size == 0;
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
    while(ok && !payload && used<16384 && osGetTime()<until && keepWaiting()){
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
static json_t *mobileRpc(const char *tool,json_t *args);
static json_t *callTool(const char *tool,json_t *args){
    status[0]=0;
    if(!session[0]){
        json_t *init=post("initialize",json_pack("{s:s,s:{},s:{s:s,s:s}}","protocolVersion","2025-06-18","capabilities","clientInfo","name","T3DS","version","0.6.0"));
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
/* Defer feedback for fast requests so the sidebar never flashes on a cache
   hit. Only allow cancellation of reads. A write might already be accepted. */
static json_t *rpc(const char *tool,json_t *args){
    bool projects=tool&&!strcmp(tool,"t3_project_list");
    bool threads=tool&&!strcmp(tool,"t3_thread_list");
    bool find=tool&&!strcmp(tool,"t3_thread_search");
    cancellable=!tool||projects||threads||find;
    pendingLabel=!tool?"Loading tools":projects?"Loading projects":threads?"Loading threads":
        find?"Finding threads":!strcmp(tool,"t3_thread_launch")?"Starting thread":
        !strcmp(tool,"t3_thread_send")?"Sending message":!strcmp(tool,"t3_thread_read")?NULL:"Waiting for T3";
    pendingSince=osGetTime();cancelled=pendingVisible=false;
    json_t *r;
    if(hosts[current].paired)r=mobileRpc(tool,args);
    else if((projects||threads)&&liveKeys[current][0]){
        /* Use the same versioned shell as a paired phone. Older MCP-only
           environments can keep listing projects if that API is unavailable. */
        r=mobileRpc(tool,json_incref(args));
        if(!r&&!cancelled)r=callTool(tool,args);
        else json_decref(args);
    }else r=callTool(tool,args);
    pendingLabel=NULL;
    if(cancelled)strcpy(status,"Cancelled");
    return r;
}
#else
static json_t *rpc(const char *tool,json_t *args);
#endif
enum {PROJECTS,CHAT,OVERLAY};
static int view,sel;
static bool detail;
#define THREAD_CAP 320
static char project[128],thread[THREAD_CAP],title[128],state[48],projectTitle[96];
static char entry[2049];
static json_t *catalog;
static u64 nextRead;
#include "utf8.h"
static void copy(char *dst,size_t cap,const char *src){copyn(dst,cap,src,(size_t)-1);}
#define COPY(d,s) copy(d,sizeof(d),s)

/* Typography: the console's shared system font, scaled and anti-aliased in
   software. Falls back to the 8x8 console font if the sheets look wrong. */
#include <math.h>
enum {SMALL,BODY,LARGE,HERO};
static const u8 fontPx[4]={13,16,20,34};
typedef struct { u8 *a; u8 w,h; s8 left; u16 adv; } Glyph; /* adv in 1/16 px */
static Glyph glyphs[4][95];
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
    /* Most titles are ASCII. Keep a small, bounded cache for non-ASCII
       glyphs found in the console's regional shared font. */
    static struct { unsigned cp; Glyph value; } extra[4][64];
    if(sheetFlip<0)fontInit();
    if(ch<32||ch==127)ch=' ';
    if(ch>=128){
        if(ch==0x2018||ch==0x2019)ch='\'';
        else if(ch==0x201c||ch==0x201d)ch='"';
        else if(ch==0xa0)ch=' ';
        else if(ch==0x2013||ch==0x2014||ch==0x2212)ch='-';
        else if(ch==0xfe0f||ch==0xfe0e||ch==0x200d||ch==0x200b){
            static Glyph invisible;return &invisible;
        }
    }
    Glyph *g;
    if(ch<127)g=&glyphs[size][ch-32];
    else{
        unsigned slot=ch%64;
        g=&extra[size][slot].value;
        if(extra[size][slot].cp==ch&&g->adv)return g;
        int idx=sheetFlip>1?-1:fontGlyphIndexFromCodePoint(sysFont,ch);
        if(idx<0||idx==sysFont->finf.alterCharIndex||idx==fontGlyphIndexFromCodePoint(sysFont,'?')){
            if(ch==0x2026)return glyph(size,'.');
            if(ch==0x2022||ch==0xb7)return glyph(size,'*');
            if(ch==0x2192)return glyph(size,'>');
            return glyph(size,'?');
        }
        free(g->a);memset(g,0,sizeof *g);extra[size][slot].cp=ch;
    }
    if(g->adv)return g;
    int sheet,x0,y0;charWidthInfo_s *cw=NULL;
    if(sheetFlip>1||glyphCell(ch,&sheet,&x0,&y0,&cw)<0){
        if(ch>126)return glyph(size,'?');
        const ConsoleFont *f=&consoleGetDefault()->font;
        g->w=g->h=8;g->adv=8*16;g->a=malloc(64);
        if(g->a)for(int j=0;j<8;j++){
            unsigned bits=f->gfx[(ch-f->asciiOffset)*8+j];
            for(int b=0;b<8;b++)g->a[j*8+b]=bits&(128>>b)?255:0;
        }
        return g;
    }
    /* Average each destination pixel over the portion of the A4 sheet it
       covers. A forward scatter leaves seams in text larger than the sheet. */
    int px=fontPx[size],feed=sysFont->finf.lineFeed;
    int sw=cw->glyphWidth,sh=sysFont->finf.tglp->cellHeight;
    int dw=(sw*px+feed-1)/feed,dh=(sh*px+feed-1)/feed;
    g->a=malloc(dw*dh);
    if(g->a){
        for(int y=0;y<dh;y++)for(int x=0;x<dw;x++){
            int y1=y*feed,y2=y1+feed,x1=x*feed,x2=x1+feed,sum=0;
            for(int j=y1/px;j*px<y2&&j<sh;j++){
                int height=((j+1)*px<y2?(j+1)*px:y2)-(j*px>y1?j*px:y1);
                for(int i=x1/px;i*px<x2&&i<sw;i++){
                    int width=((i+1)*px<x2?(i+1)*px:x2)-(i*px>x1?i*px:x1);
                    sum+=texel(sheet,x0+i,y0+j,sheetFlip)*height*width;
                }
            }
            int v=sum*(size==HERO?19:22)/(feed*feed);
            g->a[y*dw+x]=v>255?255:v;
        }
        g->w=dw;g->h=dh;
    }
    g->left=(s8)(cw->left*px/feed);
    int adv=(cw->charWidth*px*16+feed/2)/feed;
    g->adv=adv>0?adv:1;
    return g;
}
typedef struct { size_t bytes; int emoji,advance; Glyph *glyph; } TextUnit;
static TextUnit textUnit(const char *s,int size){
    TextUnit u={1,-1,0,NULL};
    unsigned cp=(u8)*s;
    if(cp>=128)cp=utf8Read(s,(size_t)-1,&u.bytes);
    if(cp>=128||((u8)s[1]>=0xe0&&(cp=='#'||cp=='*'||(cp>='0'&&cp<='9'))))
        u.emoji=emojiMatch(s,(size_t)-1,&u.bytes);
    if(u.emoji>=0)u.advance=(fontPx[size]+1)*16;
    else{
        u.glyph=glyph(size,cp);
        u.advance=u.glyph->adv;
    }
    return u;
}
static int lineH(int size){
    if(sheetFlip<0)fontInit();
    return sheetFlip>1?10:fontPx[size];
}
static int textW(const char *s,int size){
    int w=0;
    while(*s&&w<1<<26){
        TextUnit u=textUnit(s,size);
        w+=u.advance;s+=u.bytes;
    }
    return (w+15)/16;
}
/* The tool inspector never borrows the conversation's scroll position or
   buffer. Live updates can continue behind menus and Usage. */
#define CHAT_TOP 44
#define CHAT_LH 17
#define CHAT_VIS ((239-CHAT_TOP)/CHAT_LH)
#define CHAT_W 368
#define BUBBLE_W 284
enum { PLAIN, USER_NAME, AGENT_NAME, USER_LINE, EMPHASIS, FADED, ADDED, REMOVED, CODE_LINE, ACTIVITY, RICH, INLINE_IMAGE };
typedef struct {
    int length,first;
    char text[4096][128];
    u8 kind[4096],ink[4096][128];
} Log;
static Log chat,inspector;
static bool received;
static unsigned logDropped;
static int lastLine(const Log *log){return log->length>CHAT_VIS?log->length-CHAT_VIS:0;}
static void setFirst(Log *log,int f){
    int m=lastLine(log);
    log->first=f>m?m:f<0?0:f;
}
typedef struct {int line;size_t offset;} WrapPoint;
static void wrapStyled(Log *log,const char *body,int kind,int width,size_t offset,WrapPoint *tail,const u8 *ink){
    const char *s=body+offset;
    if(tail)memset(tail,0,2*sizeof *tail);
    int limit=width*16;
    while(*s){
        if(log->length>=4096){
            if(log!=&chat)return;
            /* Keep the answer, even when the previous turns fill the log. */
            memmove(log->text,log->text+1024,3072*sizeof log->text[0]);
            memmove(log->kind,log->kind+1024,3072*sizeof log->kind[0]);
            memmove(log->ink,log->ink+1024,3072*sizeof log->ink[0]);
            log->length=3072;logDropped+=1024;
        }
        int n=0,cut=-1,w=0;
        while(s[n] && s[n]!='\n' && n<127){
            TextUnit u=textUnit(s+n,BODY);
            if(n+(int)u.bytes>127)break;
            w+=u.advance;
            if(w>limit && n)break;
            if(s[n]==' ')cut=n;
            n+=(int)u.bytes;
        }
        if(s[n] && s[n]!='\n' && cut>n/3)n=cut;
        if(!n && *s!='\n')n=(int)textUnit(s,BODY).bytes;
        if(tail){tail[0]=tail[1];tail[1]=(WrapPoint){log->length,(size_t)(s-body)};}
        log->kind[log->length]=kind;
        if(ink)memcpy(log->ink[log->length],ink+(s-body),n);
        copyn(log->text[log->length++],sizeof log->text[0],s,n);
        s+=n;if(*s=='\n'||*s==' ')s++;
    }
}
static void wrapFrom(Log *log,const char *body,int kind,int width,size_t offset,WrapPoint *tail){
    wrapStyled(log,body,kind,width,offset,tail,NULL);
}
static void wrapLog(Log *log,const char *s,int kind,int width){wrapFrom(log,s,kind,width,0,NULL);}
static void addText(Log *log,const char *s,int kind){wrapLog(log,s,kind,kind==USER_LINE?BUBBLE_W:CHAT_W);}
#include "markdown.h"
static void addMessage(bool user,const char *body){
    if(!*body)return;
    if(chat.length)addText(&chat,"\n",PLAIN);
    addText(&chat,user?"You":"T3 Code",user?USER_NAME:AGENT_NAME);
    if(user)addText(&chat,body,USER_LINE);else richText(&chat,body,NULL);
}
static bool working(const char *s);
#include "live.h"
#ifdef T3DS_TEST_HTTP
#include "sim/transport-fixture.h"
#endif
#include "environments.h"
static void latest(void){
    if(ws&&view==CHAT&&thread[0]&&liveKeys[current][0]){
        detachConversation();subscribeThread(true);status[0]=0;return;
    }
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
    chat.length=0;received=true;
    COPY(state,str(GET(res,"thread"),"status"));
    size_t i;json_t *item;
    json_array_foreach(GET(res,"items"),i,item){
        const char *type=str(item,"type");
        if(!strcmp(type,"user_message")&&strcmp(str(item,"createdBy"),"system"))addMessage(true,str(item,"text"));
        if(!strcmp(type,"assistant_message")&&(showProgress==PROGRESS_ALL||strcmp(str(item,"phase"),"commentary")))addMessage(false,str(item,"text"));
    }
    chat.first=lastLine(&chat);
    json_decref(res);
}
/* Sidebar model: projects expand inline to show their threads, as in the
   mobile app's thread navigation sidebar. */
#define MAXP 200
#define MAXT 100
typedef struct { char id[THREAD_CAP],title[128],status[24],model[48]; bool waiting,settled,snoozed,pinned;int items;time_t updated; } Thr;
static void readThread(Thr *t,json_t *item){
    COPY(t->id,str(item,"threadId"));COPY(t->title,str(item,"title"));
    COPY(t->status,str(item,"status"));COPY(t->model,str(item,"model"));
    t->items=(int)json_integer_value(GET(item,"itemCount"));
    t->updated=stamp(str(item,"updatedAt"));
    t->snoozed=json_is_true(GET(item,"snoozed"));t->pinned=json_is_true(GET(item,"pinned"));
    t->waiting=json_is_true(GET(item,"wantsInput"))||json_is_true(GET(item,"waitingForInput"));
    t->settled=json_is_true(GET(item,"settled"));
}
typedef struct { char id[96],title[96]; bool open,loaded,more,pinned,archived,autoPull; int cursor,n,capacity; Thr *t; json_t *root; } Proj;
static Proj projs[MAXP];
static int nproj,projCursor;
static bool projMore,expandedFirst;
enum {R_PROJECT,R_THREAD,R_MORE,R_EMPTY,R_PROJMORE,R_TOOL,R_GROUP,R_INBOX,R_PAGE,R_FILTER,R_MENU,R_HOST,R_FOUND,R_MATCH,R_OPTION,R_TICKET,R_NEXT,R_ADD_HOST};
typedef struct { u8 kind,p; u16 t; } Row;
static Row rowv[MAXP*(MAXT+2)+2];
static int nrows,listY,pressRow=-1,toolCount,toolSel,sideSel,sideY;
static bool focusVisible=true;
static u64 stopArmed;
enum { HOME, FIND, MACHINES, START_TAB, RANGE, SHOW_LIMITS, PROGRESS, ALERT_MENU, UI_MENU, HOST_MENU, CATALOG, SHEET };
static int panel;
static bool usageOpen(void);
static int listStart(void);
#define LIST_TOP listStart()
static bool trackerOpen(void);
static int listBottom(void){return usageOpen()||trackerOpen()||view!=CHAT?216:196;}
static bool working(const char *s){
    return !strcmp(s,"running")||!strcmp(s,"starting")||!strcmp(s,"queued")||!strcmp(s,"preparing");
}
#include "tabs.h"
#include "navigation.h"
static int rowH(int i){
    switch(rowv[i].kind){
        case R_OPTION:return options[rowv[i].t].sub[0]?40:33;
        case R_TICKET:return 43;
        case R_FILTER:return metric==LIMITS?33:30;
        case R_MENU:case R_HOST:case R_ADD_HOST:return 38;
        case R_FOUND:case R_MATCH:case R_INBOX:return 38;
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
    if(view==OVERLAY){
        if(panel==HOME){
            for(int i=MACHINES;i<=(hosts[current].paired?HOST_MENU:CATALOG);i++)rowv[nrows++]=(Row){R_MENU,0,i};
        }else if(panel==SHEET){
            buildPage();
            for(int i=0;i<optionCount;i++)rowv[nrows++]=(Row){R_OPTION,0,i};
        }else if(panel==FIND){
            for(int p=0;p<nproj;p++)if(*searchTerm&&strcasestr(projs[p].title,searchTerm))
                rowv[nrows++]=(Row){R_FOUND,p,0};
            for(int i=0;i<matchCount;i++)rowv[nrows++]=(Row){R_MATCH,0,i};
        }else if(panel==MACHINES){
            for(int i=0;i<count;i++)rowv[nrows++]=(Row){R_HOST,0,i};
            if(count<8)rowv[nrows++]=(Row){R_ADD_HOST,0,0};
        }else for(int i=0;i<toolCount;i++)rowv[nrows++]=(Row){R_TOOL,0,i};
    }
    else if(trackerOpen())buildTickets();
    else if(tab==STATUS_TAB){
        if(cursor)rowv[nrows++]=(Row){R_PAGE,0,0};
        for(int g=0;g<4;g++){
            rowv[nrows++]=(Row){R_GROUP,0,g};
            if(folded[g])continue;
            int visible=0;
            for(int j=0;j<total;j++)if(inbox[j].group==g){rowv[nrows++]=(Row){R_INBOX,0,j};visible++;}
            if(sectionPages&&visible<groupCount[g])rowv[nrows++]=(Row){R_PAGE,0,g+2};
        }
        if(nextPage>=0)rowv[nrows++]=(Row){R_PAGE,0,1};
    }else if(tab==USAGE_TAB){
        if(metric==LIMITS){
            for(int j=0;j<quotas.count;j++)rowv[nrows++]=(Row){R_FILTER,0,j};
            sel=provider;
        }else if(hasReport()){
            for(int j=0;j<=usage.count;j++)rowv[nrows++]=(Row){R_FILTER,0,usage.order[j]};
            sel=modelPosition();
        }
    }else{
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
/* A catalog can contain hundreds of projects. Allocate thread rows only
   for the projects the user actually opens. */
static void freeProjects(void){
    for(int i=0;i<nproj;i++){free(projs[i].t);projs[i].t=NULL;json_decref(projs[i].root);projs[i].root=NULL;}
    nproj=0;
}
static bool reserveThreads(Proj *p,int n){
    if(n<=p->capacity)return true;
    Thr *threads=realloc(p->t,(size_t)n*sizeof *threads);
    if(!threads){strcpy(status,"Not enough memory to load more threads");return false;}
    p->t=threads;p->capacity=n;return true;
}
static void fetchThreads(Proj *p,bool more){
    json_t *r=rpc("t3_thread_list",json_pack("{s:s,s:i,s:i}","projectId",p->id,"limit",more?10:6,"cursor",more?p->cursor:0));
    if(!r){if(!p->loaded)p->open=false;return;}
    if(more&&p->cursor>0&&p->cursor<p->n)p->n=p->cursor; /* Extra search hits. */
    size_t size=json_array_size(GET(r,"threads"))+(more?p->n:0);
    if(!reserveThreads(p,size>MAXT?MAXT:(int)size)){json_decref(r);return;}
    if(!more)p->n=0;
    size_t i;json_t *item;
    json_array_foreach(GET(r,"threads"),i,item){
        if(p->n>=MAXT)break;
        Thr *t=&p->t[p->n++];
        readThread(t,item);
    }
    p->more=json_is_integer(GET(r,"nextCursor"))&&p->n<MAXT;
    if(p->more)p->cursor=json_integer_value(GET(r,"nextCursor"));
    p->loaded=true;
    json_decref(r);
}
static void loadProjects(bool more){
    static char keep[MAXP][96],selProject[96],selThread[THREAD_CAP];
    int kept=0,selKind=nrows&&view!=OVERLAY?rowv[sel].kind:-1;
    selProject[0]=selThread[0]=0;
    if(tab==PROJECT_TAB&&selKind>=0&&selKind!=R_PROJMORE){
        COPY(selProject,projs[rowv[sel].p].id);
        if(selKind==R_THREAD)COPY(selThread,projs[rowv[sel].p].t[rowv[sel].t].id);
    }
    if(!more)for(int i=0;i<nproj;i++)if(projs[i].open)copy(keep[kept++],sizeof keep[0],projs[i].id);
    json_t *r=rpc("t3_project_list",json_pack("{s:i,s:i}","limit",100,"cursor",more?projCursor:0));
    if(!r){build();return;}
    if(!more)freeProjects();
    size_t i;json_t *item;
    json_array_foreach(GET(r,"projects"),i,item){
        if(nproj>=MAXP)break;
        Proj *p=&projs[nproj++];
        memset(p,0,sizeof *p);
        COPY(p->id,str(item,"id"));COPY(p->title,str(item,"title"));
        p->root=json_incref(GET(item,"workspaceRoot"));
        p->pinned=*str(item,"pinnedAt")||json_is_true(GET(item,"pinned"));
        p->archived=*str(item,"archivedAt")||json_is_true(GET(item,"archived"));
        p->autoPull=json_is_true(GET(item,"autoPull"));
        for(int j=0;j<kept;j++)if(!strcmp(keep[j],p->id))p->open=true;
        if(*thread&&!strcmp(project,p->id))p->open=true;
    }
    projMore=json_is_integer(GET(r,"nextCursor"))&&nproj<MAXP;
    if(projMore)projCursor=json_integer_value(GET(r,"nextCursor"));
    json_decref(r);
    if(!expandedFirst&&nproj){expandedFirst=true;projs[0].open=true;}
    for(int p=0;p<nproj;p++)if(projs[p].open&&!projs[p].loaded){
        fetchThreads(&projs[p],false);
        if(!projs[p].loaded){
            for(int q=p+1;q<nproj;q++)if(!projs[q].loaded)projs[q].open=false;
            break;
        }
    }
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
static bool messageInput;
static bool keyboardButton(const char *hint,const char *initial,const char *button){
    SwkbdState kb;swkbdInit(&kb,SWKBD_TYPE_NORMAL,2,512);
#ifdef __3DS__
    if(messageInput)swkbdSetFeatures(&kb,(prefs.predictive?SWKBD_PREDICTIVE_INPUT:0)|(prefs.multiline?SWKBD_MULTILINE:0));
#endif
    swkbdSetHintText(&kb,hint);swkbdSetInitialText(&kb,initial);
    swkbdSetButton(&kb,SWKBD_BUTTON_RIGHT,button,true);
    return swkbdInputText(&kb,entry,sizeof entry)==SWKBD_BUTTON_RIGHT && entry[0];
}
static bool typeMessage(const char *hint,const char *initial,const char *button){
    messageInput=true;bool ok=keyboardButton(hint,initial,button);messageInput=false;return ok;
}
static bool keyboard(const char *hint,const char *initial){
    return keyboardButton(hint,initial,"Done");
}
static void openThread(int p,int t){
    Proj *pr=&projs[p];Thr *th=&pr->t[t];
    if(!strcmp(thread,th->id)&&((ws&&*feed.request)||!liveKeys[current][0])){jumpToLatest();build();selectRow(R_THREAD,p,t);return;}
    COPY(project,pr->id);COPY(projectTitle,pr->title);COPY(thread,th->id);
    COPY(title,*th->title?th->title:"Untitled thread");COPY(state,th->status);
    view=CHAT;detail=false;chat.length=chat.first=0;received=false;stopArmed=0;
    latest();
    build();selectRow(R_THREAD,p,t);
}
static void didLaunch(int p,const char *id,const char *shortTitle){
    Proj *pr=&projs[p];
    inboxFetched=0;fetchThreads(pr,false);pr->open=true;
    int t=-1;
    for(int j=0;j<pr->n;j++)if(!strcmp(pr->t[j].id,id))t=j;
    if(t<0&&*id){
        if(pr->n==MAXT)pr->n--;
        if(!reserveThreads(pr,pr->n+1)){build();return;}
        memmove(&pr->t[1],&pr->t[0],sizeof(Thr)*pr->n);pr->n++;
        memset(&pr->t[0],0,sizeof(Thr));
        COPY(pr->t[0].id,id);COPY(pr->t[0].title,shortTitle);strcpy(pr->t[0].status,"queued");
        t=0;
    }
    build();
    if(t>=0)openThread(p,t);else selectRow(R_PROJECT,p,0);
}
static void launchDraft(int p,const char *message){
    char shortTitle[60];COPY(shortTitle,message);
    json_t *r=rpc("t3_thread_launch",json_pack("{s:s,s:s,s:s,s:s}","projectId",projs[p].id,
        "title",shortTitle,"message",message,"runtimeMode","approval-required"));
    if(!r)return;
    didLaunch(p,str(r,"threadId"),shortTitle);
    json_decref(r);
}
static bool quickCompletion(int projectIndex);
static void newThread(int p){
    char hint[96];snprintf(hint,sizeof hint,"New thread in %.60s",projs[p].title);
    if(typeMessage(hint,"",prefs.review?"Review":"Start")&&!quickCompletion(p))launchDraft(p,entry);
}
#ifndef T3DS_SIM
#include "voice.h"
#endif
static void sendDraft(const char *draft){
    if(!*thread)return;
    char prompt[96];
    snprintf(prompt,sizeof prompt,"Reply to %.67s",title);
    if(!typeMessage(prompt,draft,prefs.review||prefs.delivery>1?"Review":"Send")||quickCompletion(-1))return;
    json_t *r=rpc("t3_thread_send",json_pack("{s:s,s:s,s:s}","threadId",thread,"message",entry,"mode",prefs.delivery?"auto":"queue"));
    if(!r)return;
    json_decref(r);
    if(!ws||!*feed.request)latest();
    else jumpToLatest();
}
static void sendMessage(void){sendDraft("");}
static void stopRun(void){
    if(stopArmed<=osGetTime()){stopArmed=osGetTime()+3000;return;}
    stopArmed=0;
    json_t *r=rpc("t3_thread_interrupt",json_pack("{s:s}","threadId",thread));
    if(r){json_decref(r);if(!ws||!*feed.request)latest();}
}
#include "actions.h"
#include "pages.h"

/* Drawing */
#define RGB(r,g,b) (u16)(((r)>>3)<<11|((g)>>2)<<5|((b)>>3))
#include "palettes.h"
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
#include "symbols.h"
/* dir: 0 right, 1 down, 2 left, 3 up; centred on x,y. */
static void chevron(PrintConsole *c,int x,int y,int dir,u16 col){
    static const int ids[]={IC_CHEVRON_RIGHT,IC_CHEVRON_DOWN,IC_CHEVRON_LEFT,IC_CHEVRON_UP};
    icon(c,x,y,ids[dir],16,col);
}
static void plus(PrintConsole *c,int x,int y,u16 col){
    icon(c,x,y,IC_PLUS,20,col);
}
static void refreshIcon(PrintConsole *c,int cx,int cy,u16 col){
    icon(c,cx,cy,IC_REFRESH,20,col);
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
    while(*s){
        TextUnit u=textUnit(s,size);
        if(cut&&pen+u.advance>end)break;
        if(u.emoji>=0)drawEmoji(c,pen/16,y,u.emoji,size);
        else blit(c,pen/16+u.glyph->left,y,u.glyph,col);
        pen+=u.advance;s+=u.bytes;
    }
    if(cut)for(int i=0;i<3;i++){Glyph *g=glyph(size,'.');blit(c,pen/16+g->left,y,g,col);pen+=g->adv;}
    return (pen+15)/16;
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
#include "display.h"
#include "qr-camera.h"
#include "controls.h"

#ifndef T3DS_SIM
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
        loadPaired();readPreferences();
        if(count){loadProjects(false);chooseTab(firstTab);}
        else showEnvironments();
    }
    bool dirty=true;
    hidSetRepeatParameters(20,5);
    while(aptMainLoop()){
        hidScanInput();
        u32 k=hidKeysDown()|(hidKeysDownRepeat()&(KEY_DUP|KEY_DDOWN|KEY_DLEFT|KEY_DRIGHT|KEY_CPAD_UP|KEY_CPAD_DOWN|KEY_CPAD_LEFT|KEY_CPAD_RIGHT|KEY_CSTICK_UP|KEY_CSTICK_DOWN));
        if((k&KEY_START)&&!saving())break;
        if(!ready){gspWaitForVBlank();continue;}
        ts3ds_poll(node);
        if(k)dirty=true;
        if(update())dirty=true;
        if(input(k))dirty=true;
        else if(view==CHAT && !usageOpen() && !trackerOpen() && !liveKeys[current][0] && osGetTime()>nextRead && chat.first==lastLine(&chat) && !*status){latest();dirty=true;}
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
    closeViewfinder();
    if(ready&&count)savePreferences();
    json_decref(activityTimes);activityTimes=NULL;
    resetNavigation();disconnectLive();if(ssl)sslcExit();
    json_decref(catalog);freeProjects();
    if(node)ts3ds_close(node);
    if(net)socExit();
    free(buf);gfxExit();return 0;
}
#endif
