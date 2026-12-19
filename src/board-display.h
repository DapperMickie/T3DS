static u16 ticketColor(json_t *v){
    const char *s=issues()?str(GET(v,"state"),"category"):str(v,"state");
    if(IS(v,"isDraft"))return MUTED;
    if(!strcmp(s,"merged"))return ACCENT;
    if(!strcmp(s,"closed"))return issues()?ACCENT:RED;
    return TEAL;
}
static int ticketIcon(json_t *v){
    if(issues())return !strcmp(str(GET(v,"state"),"category"),"closed")?IC_CIRCLE_CHECK:IC_CIRCLE_DOT;
    if(!strcmp(str(v,"state"),"merged"))return IC_GIT_MERGE;
    if(!strcmp(str(v,"state"),"closed"))return IC_GIT_PULL_REQUEST_CLOSED;
    return IS(v,"isDraft")?IC_GIT_PULL_REQUEST_DRAFT:IC_GIT_PULL_REQUEST;
}
static void drawTicketRow(int i,int y,int h){
    bool selected=i==sel;
    u16 fill=i==pressRow?RAISED:selected?SELECTED:DRAWER;
    if(fill!=DRAWER)box(&bottom,6,y+1,307,h-2,9,fill);
    if(rowv[i].kind==R_NEXT){
        text(&bottom,32,MID(y,h,BODY),waiting()?"Loading more...":"Load more",BODY,ACCENT,262);return;
    }
    json_t *v=ticketAt(i);char label[256];
    icon(&bottom,22,y+h/2,ticketIcon(v),20,ticketColor(v));
    expandEmoji(label,sizeof label,str(v,"title"));
    text(&bottom,39,y+4,label,BODY,selected?INK:SOFT,258);
    itemLabel(label,sizeof label,v);
    text(&bottom,39,y+23,label,SMALL,selected?SOFT:MUTED,230);
    if(!issues()){
        const char *state=str(v,"checksState");
        if(*state)dot(&bottom,294,y+28,3,!strcmp(state,"passing")?TEAL:!strcmp(state,"failing")?RED:AMBER);
    }else if(NUM(v,"commentCount")){
        snprintf(label,sizeof label,"%d",NUM(v,"commentCount"));rightText(&bottom,300,y+23,label,SMALL,MUTED,34);
    }
}
static void ticketStat(int x,int w,const char *label,const char *value,u16 color){
    text(&top,x,154,label,SMALL,MUTED,w);
    text(&top,x,174,*value?value:"-",BODY,color,w);
}
static void ticketPreview(json_t *v){
    char label[256],detail[180],date[40];
    itemLabel(label,sizeof label,v);
    const char *state=itemState(v);
    int w=minInt(110,24+textW(state,SMALL));
    box(&top,385-w,48,w,21,10,PANEL);
    centered(&top,385-w,48,w,21,state,SMALL,ticketColor(v));
    text(&top,15,51,label,BODY,ACCENT,358-w);
    expandEmoji(label,sizeof label,str(v,"title"));
    size_t cut=0,space=0,n=strlen(label);
    for(int width=0;cut<n;){
        TextUnit unit=textUnit(label+cut,LARGE);
        width+=unit.advance;
        if(width>368*16)break;
        if(label[cut]==' ')space=cut;
        cut+=unit.bytes;
    }
    int y=104;
    if(cut<n&&cut){
        if(space>cut/2)cut=space;
        char tail=label[cut];label[cut]=0;text(&top,15,75,label,LARGE,INK,370);
        label[cut]=tail;text(&top,15,96,label+cut+(tail==' '),LARGE,INK,370);y=123;
    }else text(&top,15,77,label,LARGE,INK,370);
    const char *user=str(GET(v,"author"),"login");
    snprintf(detail,sizeof detail,"%s%s",*user?"@":"",*user?user:"Unknown author");
    int end=text(&top,15,y,detail,SMALL,SOFT,120);
    if(!issues()){
        snprintf(detail,sizeof detail,"%s  ->  %s",str(v,"headBranch"),str(v,"baseBranch"));
        text(&top,end+13,y,detail,SMALL,MUTED,286-end);
    }
    time_t updated=stamp(str(v,"updatedAt"));
    if(updated){
        dateLabel(date,sizeof date,updated,"%b %d");
        rightText(&top,384,y,date,SMALL,MUTED,80);
    }
    box(&top,15,144,370,1,0,LINE);
    if(issues()){
        const char *assigned=str(json_array_get(GET(v,"assignees"),0),"login");
        const char *tag=str(json_array_get(GET(v,"labels"),0),"name");
        ticketStat(15,130,"Assigned to",*assigned?assigned:"Unassigned",INK);
        ticketStat(157,114,"Label",tag,ACCENT);
        snprintf(detail,sizeof detail,"%d",NUM(v,"commentCount"));
        ticketStat(292,90,"Comments",detail,INK);
    }else{
        const char *checks=str(v,"checksState"),*review=str(v,"reviewDecision");
        u16 tone=!strcmp(checks,"passing")?TEAL:!strcmp(checks,"failing")?RED:*checks?AMBER:MUTED;
        ticketStat(15,85,"Checks",checks,tone);
        const char *name=!strcmp(review,"review-required")?"Requested":!strcmp(review,"changes-requested")?"Changes requested":
                         !strcmp(review,"approved")?"Approved":review;
        ticketStat(112,145,"Review",name,!strcmp(review,"approved")?TEAL:INK);
        if(GET(v,"additions")&&GET(v,"deletions")){
            text(&top,266,154,"Changes",SMALL,MUTED,118);
            snprintf(detail,sizeof detail,"+%d",NUM(v,"additions"));
            int next=text(&top,266,174,detail,BODY,TEAL,54);
            snprintf(detail,sizeof detail,"-%d",NUM(v,"deletions"));text(&top,next+9,174,detail,BODY,RED,385-next-9);
        }else ticketStat(266,116,"Merge",str(v,"mergeability"),INK);
    }
}
static void drawBoard(void){
    TicketList *b=board();
    char s[120];
    snprintf(s,sizeof s,"%s   %zu",ticketTitle(),json_array_size(tickets()));
    heading(s);
    if(!nrows||rowv[sel].kind==R_NEXT){
        const char *name=waiting()?"Loading...":*b->error?"Could not load list":nrows?"More results":"No matches";
        centered(&top,14,81,372,31,name,LARGE,INK);
        centered(&top,14,119,372,22,*b->error?b->error:waiting()?"B returns to your thread":
            nrows?"Press A to keep browsing":"Press X to adjust filters",BODY,MUTED);
    }else{
        ticketPreview(ticketAt(sel));
    }
    box(&top,0,204,400,36,0,BG);rule(&top,204);
    int errors=(int)json_array_size(GET(b->response,"errors"));
    if(*b->error&&nrows)text(&top,15,215,b->error,SMALL,RED,370);
    else if(waiting())text(&top,15,215,"Updating...",SMALL,ACCENT,368);
    else{
        const char *q=str(ticketFilter(),"query");
        if(*q)text(&top,15,215,q,SMALL,ACCENT,215);
        else buttonHint(&top,15,222,"ZL","Search",120);
        if(b->partial||errors){
            snprintf(s,sizeof s,b->partial?"Limit reached. Filter results":"%d project%s unavailable",errors,errors==1?"":"s");
            rightText(&top,384,215,s,SMALL,AMBER,162);
        }else if(issues())buttonHint(&top,263,222,"ZR","New issue",122);
        else buttonHint(&top,263,222,"ZR","New PR",122);
    }
}
static void drawBoardControls(void){
    const char *name=stateLabel[filterState()];
    box(&bottom,8,45,109,28,8,PANEL);chevron(&bottom,19,59,2,MUTED);chevron(&bottom,106,59,0,MUTED);
    centered(&bottom,26,45,73,28,name,BODY,INK);
    box(&bottom,123,45,71,28,8,PANEL);
    bool filtered=json_object_size(ticketFilter())>3||filterWho();
    icon(&bottom,136,59,IC_FILTER,16,filtered?ACCENT:SOFT);
    centered(&bottom,144,45,48,28,filtered?"On":"Filters",SMALL,filtered?ACCENT:SOFT);
    box(&bottom,200,45,72,28,8,PANEL);icon(&bottom,213,59,IC_SEARCH,16,SOFT);
    centered(&bottom,222,45,47,28,"Search",SMALL,SOFT);
    box(&bottom,278,45,34,28,8,SELECTED);plus(&bottom,295,59,ACCENT);
    rule(&bottom,216);buttonHint(&bottom,12,228,"A","Open",92);
    buttonHint(&bottom,114,228,"X","Filters",100);
    buttonHint(&bottom,235,228,"B","Back",80);
}
