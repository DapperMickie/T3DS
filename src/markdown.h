/* Parse a message once, before wrapping. Ink follows the UTF-8 bytes so a
   wrap in the middle of a styled span, link or emoji keeps the same style.
   Raw HTML is always text. No script or automatic external fetch. */
#include "third_party/md4c/md4c.h"
enum { MK_BOLD=1,MK_EM=2,MK_CODE=4,MK_LINK=8,MK_STRIKE=16,MK_HEAD=32,MK_QUOTE=64,MK_BLOCK=128 };
typedef struct {
    Log *log;json_t *links;
    int depth,quotes,spans[8],cell;
    unsigned order[16];
    bool fenced,header,headCell,spacer,inItem;
    size_t n;char row[8193];u8 ink[8193];
} Markup;
static bool richSource(const char *s){
    return *s&&(strpbrk(s,"*_~[#|>")||strchr(s,96)||strstr(s,"://")||strstr(s,"\n- ")||
        !strncmp(s,"- ",2)||strstr(s,"&amp;")||strstr(s,"&lt;")||strstr(s,"&gt;"));
}
static void markFlush(Markup *m,bool allowEmpty){
    if(m->n){
        m->row[m->n]=0;
        if(m->log)wrapStyled(m->log,m->row,RICH,CHAT_W-12,0,NULL,m->ink);
        m->n=0;
    }else if(allowEmpty&&m->log)addText(m->log,"\n",PLAIN);
}
static u8 markStyle(const Markup *m){
    u8 style=0;
    if(m->spans[MD_SPAN_EM])style|=MK_EM;
    if(m->spans[MD_SPAN_STRONG]||m->headCell)style|=MK_BOLD;
    if(m->spans[MD_SPAN_CODE])style|=MK_CODE;
    if(m->spans[MD_SPAN_IMG]||m->spans[MD_SPAN_A])style|=MK_LINK;
    if(m->spans[MD_SPAN_DEL])style|=MK_STRIKE;
    if(m->header)style|=MK_HEAD|MK_BOLD;
    if(m->fenced)style|=MK_BLOCK;
    if(m->quotes)style|=MK_QUOTE;
    return style;
}
static void markAdd(Markup *m,const char *s,size_t n,u8 ink){
    if(!m->log)return;
    if(m->spacer&&n){
        if(!m->inItem)addText(m->log,"\n",PLAIN);
        m->spacer=false;
    }
    while(n){
        if(*s=='\n'){markFlush(m,true);s++;n--;continue;}
        size_t bytes=1;
        if((u8)*s>=128)utf8Read(s,n,&bytes);
        if(m->n+bytes>sizeof m->row-1)markFlush(m,false);
        if(*s=='\t'){
            int extra=4-(m->n%4);
            if(m->n+extra>sizeof m->row-1)markFlush(m,false);
            memset(m->row+m->n,' ',extra);memset(m->ink+m->n,ink,extra);m->n+=extra;
        }else{
            memcpy(m->row+m->n,s,bytes);memset(m->ink+m->n,ink,bytes);m->n+=bytes;
        }
        n-=bytes;s+=bytes;
    }
}
static void markToken(Markup *m,const char *s,u8 ink){markAdd(m,s,strlen(s),ink);}
static int markBlock(MD_BLOCKTYPE kind,void *detail,void *context){
    Markup *m=context;
    if(kind!=MD_BLOCK_TD&&kind!=MD_BLOCK_TH&&!(kind==MD_BLOCK_P&&m->inItem))markFlush(m,false);
    switch(kind){
    case MD_BLOCK_H:m->header=true;break;
    case MD_BLOCK_QUOTE:m->quotes++;break;
    case MD_BLOCK_CODE:{
        m->fenced=true;
        MD_BLOCK_CODE_DETAIL *code=detail;
        if(code->lang.size&&code->lang.size<40){markAdd(m,code->lang.text,code->lang.size,MK_EM|MK_BLOCK);markFlush(m,false);}
        break;
    }
    case MD_BLOCK_HR:markToken(m,"────────────────────────",MK_QUOTE);break;
    case MD_BLOCK_OL:case MD_BLOCK_UL:
        if(m->depth<16)m->order[m->depth]=kind==MD_BLOCK_OL?((MD_BLOCK_OL_DETAIL*)detail)->start:0;
        m->depth++;break;
    case MD_BLOCK_LI:{
        m->inItem=true;m->spacer=false;
        MD_BLOCK_LI_DETAIL *it=detail;
        for(int i=1;i<m->depth&&i<6;i++)markToken(m,"   ",0);
        if(it->is_task)markToken(m,it->task_mark==' '?"[ ]  ":"[x]  ",MK_LINK);
        else if(m->depth&&m->depth<=16&&m->order[m->depth-1]){
            char num[18];snprintf(num,sizeof num,"%u.  ",m->order[m->depth-1]++);markToken(m,num,MK_LINK);
        }else markToken(m,"•  ",MK_LINK);
        break;
    }
    case MD_BLOCK_TR:m->cell=0;break;
    case MD_BLOCK_TH:case MD_BLOCK_TD:
        if(m->cell++)markToken(m,"   |   ",MK_EM);
        m->headCell=kind==MD_BLOCK_TH;break;
    default:break;
    }
    return 0;
}
static int markEndBlock(MD_BLOCKTYPE kind,void *detail,void *context){
    (void)detail;Markup *m=context;
    if(kind==MD_BLOCK_TD||kind==MD_BLOCK_TH){m->headCell=false;return 0;}
    markFlush(m,false);
    switch(kind){
    case MD_BLOCK_H:m->header=false;break;
    case MD_BLOCK_QUOTE:m->quotes--;break;
    case MD_BLOCK_CODE:m->fenced=false;break;
    case MD_BLOCK_OL:case MD_BLOCK_UL:if(m->depth)m->depth--;break;
    case MD_BLOCK_LI:m->inItem=m->depth>1;break;
    case MD_BLOCK_P:if(!m->depth)m->spacer=true;break;
    default:break;
    }
    return 0;
}
static int markSpan(MD_SPANTYPE span,void *detail,void *context){
    Markup *m=context;
    if((unsigned)span<8)m->spans[span]++;
    if(span==MD_SPAN_A||span==MD_SPAN_IMG){
        bool image=span==MD_SPAN_IMG;
        MD_ATTRIBUTE attr=image?((MD_SPAN_IMG_DETAIL*)detail)->src:((MD_SPAN_A_DETAIL*)detail)->href;
        if(m->links&&json_array_size(m->links)<96&&attr.size&&attr.size<=4096){
            json_t *s=json_stringn(attr.text,attr.size);
            if(s)json_array_append_new(m->links,json_pack("{s:o,s:b}","url",s,"image",image));
        }
        if(image)markToken(m,"Image  ",MK_LINK|MK_BOLD);
    }
    return 0;
}
static int markEndSpan(MD_SPANTYPE span,void *detail,void *context){
    (void)detail;Markup *m=context;
    if((unsigned)span<8&&m->spans[span])m->spans[span]--;
    return 0;
}
static int markBody(MD_TEXTTYPE kind,const MD_CHAR *s,MD_SIZE size,void *context){
    Markup *m=context;
    if(kind==MD_TEXT_BR||kind==MD_TEXT_SOFTBR){markFlush(m,true);return 0;}
    if(kind==MD_TEXT_ENTITY){
        const char *names[]={"&amp;","&lt;","&gt;","&quot;","&apos;","&nbsp;","&#39;","&#91;","&#93;"};
        const char *repl[]={"&","<",">","\"","'"," ","'","[","]"};
        for(unsigned j=0;j<sizeof names/sizeof *names;j++)if(size==strlen(names[j])&&!memcmp(s,names[j],size)){
            markToken(m,repl[j],markStyle(m));return 0;
        }
    }
    if(kind==MD_TEXT_NULLCHAR)markToken(m,"?",0);else markAdd(m,s,size,markStyle(m));
    return 0;
}
static void richText(Log *log,const char *s,json_t *links){
    if(!*s)return;
    size_t n=strlen(s);int begin=log?log->length:0;unsigned dropped=logDropped;
    if(n<=512*1024&&richSource(s)){
        Markup *m=calloc(1,sizeof *m);
        if(m){
            m->log=log;m->links=links;
            MD_PARSER parser={.flags=MD_DIALECT_GITHUB|MD_FLAG_NOHTML,.enter_block=markBlock,.leave_block=markEndBlock,
                .enter_span=markSpan,.leave_span=markEndSpan,.text=markBody};
            int result=md_parse(s,(MD_SIZE)n,&parser,m);free(m);
            if(!result||logDropped!=dropped)return;
            if(log)log->length=begin;
        }
    }
    if(log)addText(log,s,PLAIN);
}
