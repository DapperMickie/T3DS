/* A single PTY is attached to the focused terminal sheet. The renderer
   follows the shared grid without resizing another viewer's PTY on attach. */
#include <vterm.h>
enum {VT_MAX_COLS=240,VT_MAX_ROWS=100,VT_BACK=600,VT_MEMORY=1536*1024};
typedef struct {VTermScreenCell *cells;int cols;} SavedLine;
static struct {
    VTerm *vt;
    VTermScreen *screen;
    SavedLine lines[VT_BACK];
    int cols,rows,start,used,bytes,skip,x,y,shape;
    bool cursor,alt,clamped,zoom,keyboard,fn,touch,follow;
    int hot,mods;
    char keys[2304],reply[128],queue[4096];
    size_t queued;
    size_t n,nreply;
    bool encoding,overflow,replaying;
    json_int_t sequence;
} term;
static void termDrop(SavedLine *line){
    term.bytes-=line->cols*(int)sizeof(VTermScreenCell);
    free(line->cells);*line=(SavedLine){0};
}
static int termNoHistory(void *opaque){
    (void)opaque;
    for(int i=0;i<VT_BACK;i++)if(term.lines[i].cells)termDrop(&term.lines[i]);
    term.used=term.start=0;
    return 1;
}
static void termRelease(void){
    if(term.vt)vterm_free(term.vt);
    termNoHistory(NULL);memset(&term,0,sizeof term);
}
static int termPush(int cols,const VTermScreenCell *cells,void *opaque){
    (void)opaque;
    if(cols<1||cols>VT_MAX_COLS||term.alt)return 0;
    int bytes=cols*sizeof *cells;
    while(term.used&&(term.used==VT_BACK||term.bytes+bytes>VT_MEMORY)){
        termDrop(&term.lines[term.start]);term.used--;term.start=(term.start+1)%VT_BACK;
    }
    VTermScreenCell *copy=malloc(bytes);
    if(!copy)return 0;
    memcpy(copy,cells,bytes);
    term.lines[(term.start+term.used)%VT_BACK]=(SavedLine){copy,cols};
    term.used++;term.bytes+=bytes;
    if(!term.follow)term.y=maxInt(-term.used,term.y-1);
    return 1;
}
static int termPop(int cols,VTermScreenCell *cells,void *opaque){
    (void)opaque;
    if(!term.used||term.alt||cols<1||cols>VT_MAX_COLS)return 0;
    SavedLine *line=&term.lines[(term.start+(--term.used))%VT_BACK];
    int n=minInt(line->cols,cols);memcpy(cells,line->cells,n*sizeof *cells);
    VTermColor fg,bg;vterm_state_get_default_colors(vterm_obtain_state(term.vt),&fg,&bg);
    for(int i=n;i<cols;i++)cells[i]=(VTermScreenCell){.width=1,.fg=fg,.bg=bg};
    termDrop(line);return 1;
}
static int termProp(VTermProp prop,VTermValue *v,void *opaque){
    (void)opaque;
    if(prop==VTERM_PROP_ALTSCREEN){term.alt=v->boolean;term.follow=true;term.x=term.y=0;}
    if(prop==VTERM_PROP_CURSORVISIBLE)term.cursor=v->boolean;
    if(prop==VTERM_PROP_CURSORSHAPE)term.shape=v->number;
    return 1;
}
static void termOutput(const char *s,size_t len,void *opaque){
    (void)opaque;
    if(term.encoding){
        if(len>=sizeof term.keys-term.n){term.overflow=true;return;}
        memcpy(term.keys+term.n,s,len);term.n+=len;term.keys[term.n]=0;return;
    }
    /* Renderer replies are separate from typed input. During live control
       allow numeric device/cursor status only. No OSC clipboard, command
       echoes, title strings or queries from stored history leave the device. */
    if(!term.keyboard||term.replaying||len<4||len>sizeof term.reply-term.nreply||
       s[0]!=27||s[1]!='['||!strchr("cRny",s[len-1])||!s[len-1])return;
    for(size_t i=2;i<len-1;i++)if(!s[i]||!strchr("0123456789;?>$",s[i]))return;
    memcpy(term.reply+term.nreply,s,len);term.nreply+=len;
}
static void termSize(int cols,int rows){
    if(!term.vt||cols<1||rows<1)return;
    term.clamped=cols>VT_MAX_COLS||rows>VT_MAX_ROWS;
    cols=minInt(cols,VT_MAX_COLS);rows=minInt(rows,VT_MAX_ROWS);
    if(cols==term.cols&&rows==term.rows)return;
    vterm_set_size(term.vt,rows,cols);term.cols=cols;term.rows=rows;
    term.follow=true;term.x=term.y=0;
}
/* T3 may trim a snapshot after the start of an unfinished escape sequence.
   Consume just that suffix, even if it spans multiple output events. */
static void termWrite(const char *s,size_t n){
    if(!term.vt||!s)return;
    while(term.skip&&n){
        unsigned c=(u8)*s;
        if(term.skip==1){
            term.skip=0;
            if(c!='\\'){vterm_input_write(term.vt,"\033",1);break;}
        }else if(c==27)term.skip=1;
        else if(c==24||c==26||(term.skip==2&&c>=48&&c<127)||(term.skip==3&&c>=64&&c<127)||
                (term.skip==6&&c==7))term.skip=0;
        else if(term.skip==3&&c<16)vterm_input_write(term.vt,s,1);
        s++;n--;
    }
    while(n){
        size_t length=n>1536?1536:n;
        if(length<n)while(length&&((u8)s[length]&0xc0)==0x80)length--;
        if(!length)break;
        size_t used=vterm_input_write(term.vt,s,length);
        if(!used||used>length)break;
        s+=used;n-=used;
    }
    vterm_screen_flush_damage(term.screen);
}
static bool termBegin(json_t *v){
    static const VTermScreenCallbacks callbacks={.settermprop=termProp,.sb_pushline=termPush,.sb_popline=termPop,.sb_clear=termNoHistory};
    termRelease();
    int cols=json_integer_value(GET(v,"cols")),rows=json_integer_value(GET(v,"rows"));
    term.cols=cols>0?minInt(cols,VT_MAX_COLS):80;term.rows=rows>0?minInt(rows,VT_MAX_ROWS):24;
    term.clamped=cols>VT_MAX_COLS||rows>VT_MAX_ROWS;
    term.vt=vterm_new(term.rows,term.cols);
    if(!term.vt)return false;
    vterm_set_utf8(term.vt,1);vterm_output_set_callback(term.vt,termOutput,NULL);
    term.screen=vterm_obtain_screen(term.vt);
    if(!term.screen){termRelease();return false;}
    vterm_screen_set_callbacks(term.screen,&callbacks,NULL);
    vterm_screen_enable_altscreen(term.screen,1);vterm_screen_enable_reflow(term.screen,false);
    vterm_state_set_bold_highbright(vterm_obtain_state(term.vt),1);
    term.cursor=term.follow=true;
    term.replaying=true;
    vterm_screen_reset(term.screen,1);
    termWrite(str(v,"history"),json_string_length(GET(v,"history")));
    term.sequence=json_integer_value(GET(v,"sequence"));
    term.skip=json_integer_value(GET(v,"historySequenceState"))&7;
    term.replaying=false;
    return true;
}
static bool termCell(int x,int y,VTermScreenCell *cell){
    if(!term.screen||x<0||x>=term.cols||y>=term.rows)return false;
    if(y>=0)return vterm_screen_get_cell(term.screen,(VTermPos){y,x},cell);
    if(term.alt||y< -term.used)return false;
    SavedLine *line=&term.lines[(term.start+term.used+y)%VT_BACK];
    if(x>=line->cols)return false;
    *cell=line->cells[x];return true;
}
static int termWidth(void){return term.zoom?50:80;}
static int termHeight(void){return term.zoom?16:24;}
static void termFit(void){
    int w=termWidth(),h=termHeight();
    if(term.follow){
        VTermPos cur;vterm_state_get_cursorpos(vterm_obtain_state(term.vt),&cur);
        if(cur.row<term.y||cur.row>=term.y+h)term.y=maxInt(0,cur.row-h+1);
        if(cur.col<term.x||cur.col>=term.x+w)term.x=maxInt(0,cur.col-w+6);
    }
    term.x=maxInt(0,minInt(term.x,term.cols-w));
    term.y=maxInt(term.alt?0:-term.used,minInt(term.y,maxInt(0,term.rows-h)));
}
static void termPan(int x,int y){
    term.follow=false;term.x+=x;term.y+=y;termFit();
}
static void termLive(void){term.follow=true;term.x=term.y=0;termFit();}
static void termEndInput(void){
    term.keyboard=term.fn=term.touch=false;term.n=term.nreply=term.mods=term.queued=0;
    memset(term.queue,0,sizeof term.queue);
    memset(term.keys,0,sizeof term.keys);
}
