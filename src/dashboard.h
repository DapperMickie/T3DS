/* Usage reports occupy the entire, wider upper screen. The touch screen
   always keeps the selectors in the same place. */
#define colors ((const u16[CATEGORIES]){ACCENT,RGB(246,175,96),TEAL,RGB(226,137,203)})
static const char *partLabels[]={"Input","Output","Cache read","Cache write"};
static void amountLabel(char *s,size_t cap,double v,bool money){
    const char *p=money?"$":"";
    if(v>=1e9)snprintf(s,cap,"%s%.2fB",p,v/1e9);
    else if(v>=1e6)snprintf(s,cap,"%s%.2fM",p,v/1e6);
    else if(!money&&v>=1e3)snprintf(s,cap,"%.1fK",v/1e3);
    else if(money&&v>0&&v<.005)copy(s,cap,"< $0.01");
    else snprintf(s,cap,money?"$%.2f":"%.0f",v);
}
static void tokenLabel(char *s,size_t cap,double value){
    char num[48];snprintf(num,sizeof num,"%.0f",value);
    int len=(int)strlen(num);
    size_t i=0;
    for(int j=0;j<len&&i+10<cap;j++){
        if(j&&(len-j)%3==0)s[i++]=',';
        s[i++]=num[j];
    }
    snprintf(s+i,cap-i," tokens");
}
static void chartDate(char *out,size_t cap,int i,bool full){
    dateLabel(out,cap,barTime(i),usage.period?"%b %d":full?"%b %d  %H:%M":"%H:%M");
}
static u16 dimColor(u16 color){return (color&0xf7de)>>1;}
static void bars(const Model *m,int x,int y,int width,int h,bool miniature){
    int n=usage.n;
    if(!n)return;
    double peak=0;
    for(int i=0;i<n;i++)peak=fmax(peak,valueOf(&m->series[i]));
    if(!miniature){
        for(int i=0;i<=2;i++)
            for(int j=0;j<width;j+=6)box(&top,x+j,y+i*h/2,3,1,0,LINE);
    }
    PrintConsole *screen=miniature?&bottom:&top;
    for(int i=0;i<n;i++){
        const Amount *a=&m->series[i];
        int slot=width*(i+1)/n-width*i/n;
        int w=minInt(34,maxInt(2,slot-(slot>=24?9:slot>=8?3:1)));
        int left=x+i*width/n+(slot-w)/2;
        double v=valueOf(a);
        int height=peak>0&&v>0?maxInt(1,(int)round(h*v/peak)):0;
        if(bar==i)box(screen,left-1,y-3,w+2,h+6,minInt(5,w/2),RAISED);
        if(!height){box(screen,left,y+h-1,w,1,0,bar==i?INK:RAISED);continue;}
        double sum=0;
        for(int k=0;k<CATEGORIES;k++)sum+=a->parts[metric][k];
        if(miniature||!sum||(a->noMix&&metric==COST)){
            box(screen,left,y+h-height,w,height,0,bar==i?INK:bar>=0?dimColor(ACCENT):ACCENT);
            continue;
        }
        int prev=0;double running=0;
        for(int k=0;k<CATEGORIES;k++){
            running+=a->parts[metric][k];
            int stop=(int)round(height*running/sum);
            u16 color=bar>=0&&i!=bar?dimColor(colors[k]):colors[k];
            if(stop>prev)box(screen,left,y+h-stop,w,stop-prev,0,color);
            prev=stop;
        }
    }
}
static void drawReport(void){
    Model *m=&usage.models[selectedModel];
    Amount *a=bar<0?&m->total:&m->series[bar];
    char val[48],left[32],right[32],span[68],sub[96];
    bool money=metric==COST;
    chartDate(left,sizeof left,0,false);chartDate(right,sizeof right,usage.n-1,false);
    if(bar>=0)chartDate(span,sizeof span,bar,true);
    else if(usage.period)snprintf(span,sizeof span,"%s - %s",left,right);
    else COPY(span,"Past 24 hours");
    amountLabel(val,sizeof val,valueOf(a),money);
    text(&top,15,8,money?"Raw token cost":"Processed tokens",BODY,SOFT,175);
    rightText(&top,385,9,hosts[current].name,SMALL,MUTED,157);
    text(&top,13,24,money&&a->unpriced&&!a->cost?"Unpriced":val,HERO,INK,201);
    rightText(&top,385,30,m->name,BODY,INK,161);
    rightText(&top,385,49,span,SMALL,MUTED,175);
    if(*reportError)COPY(sub,"Refresh failed. Showing saved data");
    else if(busy()||usage.refreshing)COPY(sub,"Updating...");
    else if(a->unpriced&&money)COPY(sub,"Some records have no price");
    else if(usage.partial)COPY(sub,"Partial data. Check host access");
    else if(money)COPY(sub,"Estimated USD");
    else tokenLabel(sub,sizeof sub,a->tokens);
    text(&top,15,58,sub,SMALL,*reportError||usage.partial||a->unpriced?AMBER:MUTED,236);
    bars(m,14,82,372,70,false);
    if(m->total.tokens==0||(!m->total.cost&&money)){
        const char *empty=m->total.tokens==0?"No activity in this range":a->unpriced?"Pricing unavailable":"No cost recorded";
        centered(&top,16,96,368,40,empty,BODY,MUTED);
    }
    text(&top,15,159,left,SMALL,MUTED,88);
    centered(&top,122,157,156,17,usage.period?"Daily  /  UTC":"Hourly  /  UTC",SMALL,MUTED);
    rightText(&top,385,159,right,SMALL,MUTED,88);
    rule(&top,180);
    if(money&&a->noMix){
        centered(&top,12,181,376,54,"Cost breakdown unavailable from this host",BODY,MUTED);
        return;
    }
    for(int k=0;k<CATEGORIES;k++){
        int x=14+k*96;
        dot(&top,x+4,197,3,colors[k]);text(&top,x+13,190,partLabels[k],SMALL,SOFT,80);
        amountLabel(val,sizeof val,a->parts[metric][k],money);
        text(&top,x,208,money&&a->unpriced&&!a->cost?"-":val,LARGE,INK,90);
    }
}
static void resetLabel(char *dst,size_t cap,time_t t){
    if(!t){copy(dst,cap,"No reset time reported");return;}
    long mins=(long)ceil(difftime(t,time(NULL))/60);
    if(mins<=0)copy(dst,cap,"Reset due. Refresh with Y");
    else if(resetTime)dateLabel(dst,cap,t,"Resets %b %d at %H:%M UTC");
    else if(mins<60)snprintf(dst,cap,"Resets in %ldm",mins);
    else if(mins<1440)snprintf(dst,cap,"Resets in %ldh %ldm",mins/60,mins%60);
    else snprintf(dst,cap,"Resets in %ldd %ldh",mins/1440,(mins/60)%24);
}
static void drawLimits(void){
    Provider *p=&quotas.accounts[provider];
    heading(*p->name?p->name:"Provider limits");
    const char *info=usedMode?"Used":"Remaining";
    if(*limitsError||p->failed)info="Refresh failed. Data may be stale";
    else if(busy())info="Updating limits...";
    else if(quotas.partial||p->partial)info="Some limits unavailable";
    else if(p->zeroCap)info="Monthly spend cap is $0";
    text(&top,15,46,info,SMALL,*limitsError||p->failed?AMBER:MUTED,274);
    if(p->count>3){
        char page[28];snprintf(page,sizeof page,"%d / %d",limitPage+1,(p->count+2)/3);
        rightText(&top,385,46,page,SMALL,MUTED,85);
    }
    if(!p->count){
        const char *reason=p->needsAccess?"Access needed":p->zeroCap?"$0 spending limit":"No limits reported";
        const char *help=p->needsAccess?"Allow usage access in T3 on this machine":p->failed?"Press Y to retry":"Check the provider on your machine";
        centered(&top,12,105,376,26,reason,LARGE,INK);
        centered(&top,12,134,376,25,help,BODY,MUTED);return;
    }
    int visible=minInt(3,p->count-3*limitPage);
    int h=visible==3?57:visible==2?76:94;
    for(int i=0;i<visible;i++){
        Window *w=&p->windows[limitPage*3+i];
        int y=64+i*h+(visible==3?0:visible==2?7:28);
        int thick=visible==3?6:9;
        char percent[48],reset[52];double value=usedMode?w->used:100-w->used;
        u16 color=w->used>=95?RED:w->used>=80?AMBER:TEAL;
        snprintf(percent,sizeof percent,"%.0f%% %s",value,usedMode?"used":"left");
        resetLabel(reset,sizeof reset,w->resets);
        text(&top,15,y,w->label,BODY,INK,257);
        rightText(&top,385,y-1,percent,LARGE,color,106);
        int track=y+(visible==3?21:27),fill=(int)round(370*value/100);
        box(&top,15,track,370,thick,thick/2,RAISED);
        if(fill)box(&top,15,track,fill,thick,minInt(fill,thick)/2,color);
        text(&top,15,track+thick+4,reset,SMALL,MUTED,365);
    }
}
static void dashboard(void){
    if(hasReport()){
        if(metric==LIMITS)drawLimits();else drawReport();
        return;
    }
    heading(metricName[metric]);
    centered(&top,8,90,384,31,busy()?"Loading usage...":*usageError()?usageError():"No report",BODY,INK);
    centered(&top,8,128,384,22,busy()?"You can keep browsing":"Press Y to retry",SMALL,MUTED);
}
static void drawFilter(int i,int y,int h){
    int id=rowv[i].t;
    bool pick=sel==i;
    if(pick||i==pressRow)box(&bottom,8,y+1,303,h-2,8,i==pressRow?RAISED:SELECTED);
    if(pick)dot(&bottom,20,y+h/2,3,ACCENT);
    const char *name=metric==LIMITS?quotas.accounts[id].name:usage.models[id].name;
    text(&bottom,30,MID(y,h,BODY),name,BODY,pick?INK:SOFT,metric==LIMITS&&quotas.accounts[id].needsAccess?184:244);
    if(metric==LIMITS&&quotas.accounts[id].needsAccess)
        rightText(&bottom,296,MID(y,h,SMALL),"Access",SMALL,AMBER,68);
    else if(pick)chevron(&bottom,295,y+h/2,0,ACCENT);
}
static void drawUsageControls(void){
    box(&bottom,9,47,302,33,10,BG);
    for(int j=0;j<3;j++){
        int x=11+j*100;
        if(metric==j)box(&bottom,x,49,98,29,8,RAISED);
        centered(&bottom,x,49,98,29,metricName[j],BODY,j==metric?INK:MUTED);
    }
    if(metric!=LIMITS){
        for(int j=0;j<4;j++){
            int x=10+j*75;
            if(period==j)box(&bottom,x,86,74,29,9,SELECTED);
            centered(&bottom,x,86,74,29,rangeName[j],BODY,period==j?ACCENT:SOFT);
        }
        rule(&bottom,120);
    }
    if(bar>=0){
        bars(&usage.models[selectedModel],14,133,292,41,true);
        chevron(&bottom,22,195,2,SOFT);chevron(&bottom,298,195,0,SOFT);
        char date[48];chartDate(date,sizeof date,bar,true);
        centered(&bottom,34,182,252,25,date,BODY,INK);
        rule(&bottom,211);
        buttonHint(&bottom,15,226,"< >",usage.period?"Move by day":"Move by hour",170);
        buttonHint(&bottom,237,226,"B","Back",75);
        return;
    }
    rule(&bottom,216);
    if(metric!=LIMITS||quotas.accounts[provider].count)
        buttonHint(&bottom,11,228,"X",metric==LIMITS?usedMode?"Show left":"Show used":"Range",99);
    if(metric==LIMITS&&quotas.accounts[provider].count)
        buttonHint(&bottom,115,228,"A",quotas.accounts[provider].count>3?"Next page":resetTime?"Countdown":"Reset time",109);
    else if(metric!=LIMITS&&hasReport())buttonHint(&bottom,115,228,"A","Inspect",104);
    buttonHint(&bottom,237,228,"B","Back",77);
}
#undef colors
