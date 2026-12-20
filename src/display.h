/* Shared primitives for the 400 x 240 and 320 x 240 screens. */
static void centered(PrintConsole *c,int x,int y,int w,int h,const char *s,int size,u16 color){
    text(c,x+(w-minInt(w,textW(s,size)))/2,MID(y,h,size),s,size,color,w);
}
static void rightText(PrintConsole *c,int x,int y,const char *s,int size,u16 color,int w){
    text(c,x-minInt(w,textW(s,size)),y,s,size,color,w);
}
static void rule(PrintConsole *c,int y){box(c,0,y,c==&top?400:320,1,0,LINE);}
static void dot(PrintConsole *c,int x,int y,int r,u16 color){box(c,x-r,y-r,2*r,2*r,r,color);}
static void buttonHint(PrintConsole *c,int x,int cy,const char *key,const char *name,int maxw){
    int w=maxInt(16,textW(key,SMALL)+8);
    box(c,x,cy-8,w,16,5,RAISED);
    centered(c,x,cy-8,w,16,key,SMALL,INK);
    text(c,x+w+5,MID(cy-9,18,SMALL),name,SMALL,SOFT,maxw-w-5);
}
static void hostBadge(void){
    if(!count)return;
    int w=minInt(132,textW(hosts[current].name,SMALL)+29);
    box(&top,386-w,9,w,22,11,PANEL);
    dot(&top,397-w,20,3,(*session||ws||(hosts[current].paired&&nproj))?TEAL:MUTED);
    text(&top,405-w,MID(9,22,SMALL),hosts[current].name,SMALL,SOFT,w-26);
}
static void heading(const char *s){
    text(&top,14,MID(0,40,LARGE),s,LARGE,INK,230);
    hostBadge();rule(&top,39);
}
static void avatar(PrintConsole *c,int x,int y,int w,const char *name){
    const u16 tones[]={ACCENT,TEAL,RGB(251,156,98),RGB(239,135,191),RGB(91,196,253),RGB(250,204,82)};
    unsigned hash=0;for(const char *s=name;*s;s++)hash=hash*31+(unsigned char)*s;
    box(c,x,y,w,w,w/3,tones[hash%6]);
    char letter[48]="?";
    if(*name)copyn(letter,sizeof letter,name,textUnit(name,BODY).bytes);
    if(letter[0]>='a'&&letter[0]<='z')letter[0]-=32;
    centered(c,x,y,w,w,letter,w>29?LARGE:BODY,BG);
}
static void scrollBar(PrintConsole *c,int y,int h,int pos,int total){
    if(total<=h)return;
    int thumb=maxInt(13,h*h/total);
    box(c,c==&top?395:315,y+(h-thumb)*pos/(total-h),3,thumb,1,RAISED);
}
static void drawRich(Log *log,int line,int y){
    const char *s=log->text[line];const u8 *style=log->ink[line];
    int x=*style&MK_QUOTE?25:16;
    if(*style&MK_BLOCK)box(&top,11,y-1,378,CHAT_LH,0,RAISED);
    if(*style&MK_QUOTE)box(&top,14,y-1,2,CHAT_LH,0,ACCENT);
    int baseline=sheetFlip>1?y+(lineH(BODY)-8)/2:y;
    int pen=16*x;
    while(*s){
        TextUnit u=textUnit(s,BODY);int px=pen/16,right=(pen+u.advance+15)/16;
        u8 flags=*style;
        u16 color=(flags&MK_LINK)?ACCENT:(flags&MK_CODE)?TEAL:(flags&MK_BOLD)?INK:
            (flags&MK_EM)?ACCENT:(flags&MK_QUOTE)?MUTED:SOFT;
        if(flags&MK_CODE)box(&top,px,y,right-px,CHAT_LH-1,0,RAISED);
        if(u.emoji>=0)drawEmoji(&top,px,baseline,u.emoji,BODY);
        else{
            blit(&top,px+u.glyph->left,baseline,u.glyph,color);
            if(flags&MK_BOLD)blit(&top,px+1+u.glyph->left,baseline,u.glyph,color);
        }
        if(flags&MK_LINK)box(&top,px,y+CHAT_LH-2,right-px,1,0,ACCENT);
        if(flags&MK_STRIKE)box(&top,px,y+CHAT_LH/2,right-px,1,0,color);
        pen+=u.advance;style+=u.bytes;s+=u.bytes;
    }
}
static void drawLog(Log *log){
    int first=log->first,last=minInt(log->length,first+CHAT_VIS);
    clipTop=CHAT_TOP-2;
    int bubbleX=0;
    for(int i=first;i<last;i++){
        int y=CHAT_TOP+(i-first)*CHAT_LH;
        const char *s=log->text[i];
        if(log->kind[i]==INLINE_IMAGE){
            int slot=log->ink[i][0],offset=log->ink[i][1]*CHAT_LH,w=thumbs[slot].w;
            int left=log->ink[i][2]?385-w:14;
            for(int j=0;j<CHAT_LH&&offset+j<thumbs[slot].h&&j+y<240;j++)
                for(int x=0;x<w;x++)top.frameBuffer[(left+x)*240+239-j-y]=thumbs[slot].pixels[(offset+j)*THUMB_W+x];
            continue;
        }
        if(log->kind[i]==RICH){drawRich(log,i,y);continue;}
        if(log->kind[i]==ACTIVITY){
            if(workCount){
                const Activity *a=&work[workCount-1];
                static const int ids[]={IC_TERMINAL2,IC_PENCIL,IC_SEARCH,IC_WORLD,IC_LIST_NUMBERS,IC_ROBOT,IC_CODE};
                icon(&top,22,y+8,ids[a->kind],16,MUTED);
                int x=38;
                if(a->kind==ACT_COMMAND||a->kind==ACT_TOOL)x=text(&top,x,y,"Running",BODY,MUTED,90)+4;
                text(&top,x,y,a->label,BODY,SOFT,354-x);
                if(workCount>1){
                    char count[16];snprintf(count,sizeof count,"+%d",workCount-1);
                    rightText(&top,383,y+1,count,SMALL,MUTED,25);
                }
            }
            continue;
        }
        if(log->kind[i]==USER_NAME){
            rightText(&top,386,y,"You",SMALL,MUTED,90);continue;
        }
        if(log->kind[i]==AGENT_NAME){
            dot(&top,18,y+7,3,ACCENT);text(&top,28,y,s,SMALL,ACCENT,100);continue;
        }
        if(log->kind[i]==USER_LINE){
            if(i==first||log->kind[i-1]!=USER_LINE){
                int start=i,end=i,width=0;
                while(start>0&&log->kind[start-1]==USER_LINE)start--;
                while(end<log->length&&log->kind[end]==USER_LINE)end++;
                for(int j=start;j<end;j++)width=maxInt(width,textW(log->text[j],BODY));
                width=minInt(BUBBLE_W,width)+22;bubbleX=391-width;
                int y0=CHAT_TOP+(start-first)*CHAT_LH-3;
                int y1=CHAT_TOP+(end-first)*CHAT_LH+2;
                box(&top,bubbleX,maxInt(y0,clipTop-12),width,minInt(y1,252)-maxInt(y0,clipTop-12),10,BUBBLE);
            }
            text(&top,bubbleX+11,y,s,BODY,INK,BUBBLE_W);continue;
        }
        if(log->kind[i]>=EMPHASIS){
            u16 color=log->kind[i]==ADDED?TEAL:log->kind[i]==REMOVED?RED:
                      log->kind[i]==FADED?MUTED:log->kind[i]==EMPHASIS?ACCENT:SOFT;
            text(&top,14,y,s,BODY,color,CHAT_W);continue;
        }
        bool heading=!detail&&*s=='#'&&s[strspn(s,"#")]==' ';
        if(heading){while(*s=='#')s++;while(*s==' ')s++;}
        char buf[128];int n=0;
        for(;*s&&n<127;s++){
            if(!detail&&s[0]=='*'&&s[1]=='*'){s++;continue;}
            buf[n++]=*s;
        }
        buf[n]=0;
        text(&top,14,y,buf,BODY,heading?INK:SOFT,CHAT_W);
        if(heading)text(&top,15,y,buf,BODY,INK,CHAT_W);
    }
    clipTop=0;
    if(log->length>CHAT_VIS){
        int track=240-CHAT_TOP-6;
        scrollBar(&top,CHAT_TOP,track,first*track/CHAT_VIS,log->length*track/CHAT_VIS);
    }
}
static void drawConversation(void){
    bool offline=liveKeys[current][0]&&(!ws||!*feed.request);
    const char *caption=feed.retryAt?"Reconnecting":offline?"Y reconnects":pendingCount()?"Needs you":
        feed.needSnapshot||(ws&&!feed.haveSnapshot)?"Syncing":feed.writing?"Writing":statusLabel(state);
    int w=minInt(118,textW(caption,SMALL)+28);
    if(*caption){
        box(&top,388-w,9,w,23,11,PANEL);
        u16 mark=offline?RED:statusColor(state,pendingCount()>0);
        dot(&top,399-w,20,3,mark?mark:TEAL);
        text(&top,407-w,MID(9,23,SMALL),caption,SMALL,SOFT,w-24);
    }else w=0;
    text(&top,14,2,title,LARGE,INK,364-w);
    char sub[136];snprintf(sub,sizeof sub,"%s  /  %s",projectTitle,hosts[current].name);
    bool newText=feed.unread&&chat.first<lastLine(&chat);
    text(&top,14,23,newText?"New messages   /   Tap the down arrow":sub,SMALL,newText?ACCENT:MUTED,364-w);rule(&top,40);
    if(chat.length)drawLog(&chat);
    else{
        const char *msg=received?"No messages yet":offline||*status?"Conversation unavailable":"Opening conversation...";
        centered(&top,12,100,376,25,msg,LARGE,INK);
        centered(&top,12,130,376,20,received?"Press X to write a message":*status?"Press Y to reconnect":"",BODY,MUTED);
    }
}
static void countStrip(const int n[4],const char **labels){
    const u16 tones[]={TEAL,ACCENT,AMBER,RGB(124,130,148)};
    int total=0;for(int i=0;i<4;i++)total+=n[i];
    int width=368,x=16;
    for(int i=0;i<4;i++){
        int w=total?width*n[i]/total:0;
        if(w)box(&top,x,130,maxInt(1,w-2),6,minInt(3,w/2),tones[i]);
        x+=w;
        char num[12];snprintf(num,sizeof num,"%d",n[i]);
        int tx=16+i*94;
        text(&top,tx,145,num,LARGE,INK,86);
        text(&top,tx,169,labels[i],SMALL,tones[i],88);
    }
    if(!total)box(&top,16,130,368,6,3,RAISED);
}
static void drawPreview(void){
    heading(tab==STATUS_TAB?"Threads":"Projects");
    if(!nrows){
        centered(&top,10,83,380,28,*status?"Can't load projects":"No projects yet",LARGE,INK);
        centered(&top,10,117,380,20,"Press Y to refresh or SELECT to switch machines",BODY,MUTED);
        return;
    }
    Row r=rowv[sel];Proj *p=&projs[r.p];
    Thr *t=r.kind==R_THREAD?&p->t[r.t]:r.kind==R_INBOX?&inbox[r.t].th:NULL;
    char sub[96];
    if(t){
        const char *name=r.kind==R_INBOX?projectName(inbox[r.t].pid):p->title;
        avatar(&top,16,55,26,name);
        text(&top,51,59,name,BODY,SOFT,212);
        const char *label=t->waiting?"Needs you":t->settled?"Settled":statusLabel(t->status);
        u16 tone=statusColor(t->status,t->waiting);
        rightText(&top,384,59,label,BODY,tone?tone:MUTED,110);
        inspector.length=0;inspectText(*t->title?t->title:"Untitled thread");
        for(int i=0;i<inspector.length&&i<3;i++)text(&top,16,95+19*i,inspector.text[i],BODY,INK,368);
        snprintf(sub,sizeof sub,"%s    /    %d items",*t->model?t->model:"Thread",t->items);
        text(&top,16,164,sub,BODY,MUTED,244);
        if(t->updated){
            dateLabel(sub,sizeof sub,t->updated,"%b %d  %H:%M");
            rightText(&top,384,164,sub,BODY,MUTED,122);
        }
    }else if(tab==STATUS_TAB){
        const char *name=r.kind==R_GROUP?sections[r.t]:r.t>=2?sections[r.t-2]:r.t?"Older threads":"Newer threads";
        text(&top,16,54,name,HERO,INK,364);
        int all=0;for(int g=0;g<4;g++)all+=groupCount[g];
        if(r.kind==R_PAGE&&r.t>=2)snprintf(sub,sizeof sub,"Press A to show more threads");
        else if(sectionPages)snprintf(sub,sizeof sub,"%d %s on %s",all,all==1?"thread":"threads",hosts[current].name);
        else snprintf(sub,sizeof sub,"Across %d recent %s on this page",total,total==1?"thread":"threads");
        text(&top,16,95,sub,BODY,MUTED,367);
        countStrip(groupCount,sections);
    }else if(r.kind==R_PROJMORE){
        centered(&top,8,98,384,30,"Press A to load more projects",LARGE,INK);
    }else{
        avatar(&top,16,58,43,p->title);
        text(&top,72,54,*p->title?p->title:"Untitled project",LARGE,INK,310);
        if(p->loaded){
            snprintf(sub,sizeof sub,"%d recent %s",p->n,p->n==1?"thread":"threads");
            text(&top,72,83,sub,BODY,MUTED,305);
            int n[4]={0};
            for(int i=0;i<p->n;i++){
                Thr *th=&p->t[i];
                n[th->waiting?2:th->settled?3:working(th->status)?1:0]++;
            }
            const char *labels[]={"Active","Working","Needs you","Settled"};
            countStrip(n,labels);
        }else{
            text(&top,72,83,"Press A to see recent threads",BODY,MUTED,305);
            text(&top,16,148,"Press X to start a thread in this project",BODY,SOFT,368);
        }
    }
    rule(&top,198);
    buttonHint(&top,16,218,"Y","Refresh",100);
    buttonHint(&top,143,218,"ZL","Find",90);
    buttonHint(&top,259,218,"SELECT","Settings",132);
}
#include "context-display.h"
#include "qr-display.h"
#include "terminal-input.h"
#include "terminal-draw.h"
static void drawPanelTop(void){
    if(onPage()){
        Page *p=currentPage();
        if(p->kind==DISPLAY_QR){displayCode(p);return;}
        if(termPage()){termDraw();return;}
        if(optionCount&&(p->kind==CONTEXT||p->kind==WORK_AREA||p->kind==ORGANIZE)){drawContext(p);return;}
        heading(p->name);
        pageText();drawLog(&inspector);
        return;
    }
    if(detail){
        text(&top,14,9,str(json_array_get(GET(catalog,"tools"),toolSel),"name"),LARGE,INK,370);
        rule(&top,38);drawLog(&inspector);return;
    }
    if(panel==FIND){
        heading("Find");
        char s[188];snprintf(s,sizeof s,"%d result%s for \"%.120s\"",nrows,nrows==1?"":"s",searchTerm);
        text(&top,14,49,s,BODY,MUTED,368);
        if(nrows){
            Row r=rowv[sel];
            if(r.kind==R_FOUND){
                avatar(&top,16,92,42,projs[r.p].title);
                text(&top,72,91,projs[r.p].title,LARGE,INK,310);
                text(&top,72,118,"Open project",BODY,SOFT,310);
            }else{
                Inbox *a=&matches[r.t].item;
                text(&top,15,81,a->th.title,LARGE,INK,370);
                text(&top,15,109,projectName(a->pid),BODY,ACCENT,370);
                inspector.length=0;inspectText(matches[r.t].snippet);
                for(int i=0;i<inspector.length&&i<4;i++)text(&top,15,138+18*i,inspector.text[i],BODY,SOFT,368);
            }
        }else centered(&top,12,120,376,25,"Press X to try another search",BODY,SOFT);
        return;
    }
    if(panel==CATALOG){
        heading("MCP commands");
        if(!nrows)return;
        json_t *tool=json_array_get(GET(catalog,"tools"),rowv[sel].t);
        inspector.length=inspector.first=0;
        addText(&inspector,str(tool,"name"),PLAIN);addText(&inspector,"\n",PLAIN);
        addText(&inspector,str(tool,"description"),PLAIN);drawLog(&inspector);
        return;
    }
    if(panel==MACHINES){
        heading("Environments");
        if(!nrows||rowv[sel].kind==R_ADD_HOST){
            text(&top,16,56,"Pair a machine",LARGE,INK,370);
            text(&top,16,93,"Scan a T3 Code pairing QR over Tailscale.",BODY,SOFT,373);
            text(&top,16,118,"Start with t3 pair on your computer.",BODY,SOFT,373);
            rule(&top,180);
            buttonHint(&top,16,206,"A","Add environment",210);
            return;
        }
        Host *h=&hosts[rowv[sel].t];
        avatar(&top,16,63,38,h->name);
        text(&top,68,60,h->name,LARGE,INK,300);
        text(&top,68,88,h==&hosts[current]?"Current machine":"Select to switch",BODY,SOFT,300);
        char addr[64];snprintf(addr,sizeof addr,"%s:%u",h->ip,h->port);
        text(&top,16,133,addr,BODY,INK,362);
        text(&top,16,157,h->paired?"T3 Code pairing":liveKeys[rowv[sel].t][0]?"SD profile with live access":"MCP only. Add live.cfg for more views",BODY,MUTED,362);
        rule(&top,192);
        buttonHint(&top,16,214,">","Details",126);
        if(count<8)buttonHint(&top,180,214,"X","Add environment",200);
        return;
    }
    heading("Settings");
    int id=nrows?rowv[sel].t:0;
    const char *names[]={"","","Environments","Start tab","Usage range","Limits","Progress messages","Notifications","Display & input","Host & accounts","Advanced"};
    const char *help[]={"","","Switch machines or pair one by scanning a QR.","Choose the first tab when T3DS opens.",
        "Set the time range for Cost and Tokens.","Choose how to show provider limits.",
        "Show or hide short updates from the agent.","Incoming requests and run results.",
        "Theme, keyboard, voice and local drafts.","Providers, sessions and host options.","Inspect and run the host's MCP commands."};
    text(&top,16,51,names[id],LARGE,INK,212);
    rightText(&top,384,53,prefValue(id),BODY,ACCENT,139);
    text(&top,16,82,help[id],BODY,SOFT,368);
    rule(&top,113);
    const char *keys[]={"L / R","D-pad","Circle Pad","ZL / ZR","SELECT"};
    const char *actions[]={"Switch tabs","Move. Right opens actions","Scroll. Left and right page","Search / dictate in a thread","Close settings"};
    if(tab==USAGE_TAB){actions[1]="Change view and model";actions[2]="Inspect with A. B goes back";actions[3]="Change range or account";}
    if(tab>=PR_TAB){actions[1]="Move and filter by state";actions[2]="Scroll the top screen";actions[3]=tab==ISSUE_TAB?"Find / new issue":"Find / new PR";}
    for(int i=0;i<5;i++){
        text(&top,16,122+23*i,keys[i],BODY,ACCENT,94);
        text(&top,119,122+23*i,actions[i],BODY,INK,267);
    }
}
#include "dashboard.h"
#include "board-display.h"
static void drawTop(void){
    box(&top,0,0,400,240,0,BG);
    if(view==OVERLAY)drawPanelTop();
    else if(usageOpen())dashboard();
    else if(trackerOpen())drawBoard();
    else if(view==CHAT)drawConversation();
    else drawPreview();
    ClientAlert *a=findAlert(alerts.popup);
    if(a&&view!=OVERLAY&&!stopArmed){
        box(&top,5,4,390,32,12,RAISED);
        dot(&top,17,20,3,a->type==ALERT_DONE?TEAL:AMBER);
        text(&top,27,MID(4,32,SMALL),alertHead[a->type],SMALL,ACCENT,114);
        text(&top,146,MID(4,32,SMALL),a->title,SMALL,INK,235);
    }
}
#include "row-icons.h"
static void moreIcon(int x,int cy,u16 col){icon(&bottom,x,cy,IC_DOTS,20,col);}
static void toolbar(void){
    static const int ids[]={IC_FOLDER,IC_MESSAGE,IC_CHART_BAR,IC_GIT_PULL_REQUEST,IC_CIRCLE_DOT};
    for(int j=0;j<TAB_COUNT;j++){
        bool active=(view!=OVERLAY||(onPage()&&!environmentPage(currentPage())&&stack[0].kind<PREF_DEVICE)||panel==FIND)&&tab==j;
        int x=tabX[j],w=tabX[j+1]-x;
        if(active)box(&bottom,x,2,w-1,35,8,SELECTED);
        icon(&bottom,x+w/2,12,ids[j],16,active?ACCENT:SOFT);
        centered(&bottom,x,20,w-1,16,tabName[j],SMALL,active?INK:MUTED);
    }
    bool settings=view==OVERLAY&&(!onPage()||environmentPage(currentPage())||(depth&&stack[0].kind>=PREF_DEVICE))&&panel!=FIND;
    if(settings)box(&bottom,252,5,32,30,9,RAISED);
    icon(&bottom,268,20,IC_SETTINGS,20,settings?ACCENT:SOFT);
    if(activityUnread()){dot(&bottom,279,10,5,DRAWER);dot(&bottom,279,10,3,AMBER);}
    refreshIcon(&bottom,303,20,tab<=STATUS_TAB&&sidebarStale()?AMBER:
                (usageOpen()&&busy())||waiting()?ACCENT:SOFT);
    rule(&bottom,39);
}
static void drawRow(int i,int y,int h){
    Row r=rowv[i];Proj *p=&projs[r.p];
    bool focus=(focusVisible&&sel==i)||i==pressRow;
    u16 fill=i==pressRow?RAISED:PANEL;
    if(r.kind==R_FILTER){drawFilter(i,y,h);return;}
    if(r.kind==R_TICKET||r.kind==R_NEXT){drawTicketRow(i,y,h);return;}
    bool opened=(r.kind==R_THREAD&&!strcmp(p->t[r.t].id,thread))||
                (r.kind==R_INBOX&&!strcmp(inbox[r.t].th.id,thread))||
                (r.kind==R_TOOL&&detail&&toolSel==r.t)||(r.kind==R_HOST&&current==r.t);
    if(opened||focus)box(&bottom,6,y+1,307,h-2,9,opened?SELECTED:fill);
    if(opened)box(&bottom,8,y+8,3,h-16,1,ACCENT);
    if(focusVisible&&sel==i&&opened)box(&bottom,15,y+h-2,287,1,0,ACCENT);
    switch(r.kind){
    case R_PROJECT:
        avatar(&bottom,14,y+(h-22)/2,22,p->title);
        text(&bottom,45,MID(y,h,BODY),*p->title?p->title:"Untitled project",BODY,INK,166);
        moreIcon(228,y+h/2,MUTED);
        plus(&bottom,266,y+h/2,SOFT);
        chevron(&bottom,297,y+h/2,p->open?1:0,MUTED);break;
    case R_THREAD:case R_INBOX:{
        bool grouped=r.kind==R_INBOX;
        Thr *t=grouped?&inbox[r.t].th:&p->t[r.t];
        int x=grouped?30:42;
        u16 mark=statusColor(opened&&*state?state:t->status,opened&&received?pendingCount()>0:t->waiting);
        if(mark)dot(&bottom,x-11,y+h/2,3,mark);
        text(&bottom,x,grouped?y+3:MID(y,h,BODY),*t->title?t->title:"Untitled thread",
            BODY,opened||focus?INK:t->settled?MUTED:SOFT,274-x);
        moreIcon(295,y+h/2,focus?INK:MUTED);
        if(grouped)text(&bottom,x,y+20,projectName(inbox[r.t].pid),SMALL,MUTED,264);
        break;
    }
    case R_GROUP:{
        int n=groupCount[r.t];
        static const int ids[]={IC_MESSAGE,IC_CLOCK,IC_MOON,IC_CIRCLE_CHECK};
        icon(&bottom,23,y+h/2,ids[r.t],16,r.t==1?ACCENT:SOFT);
        int x=text(&bottom,39,MID(y,h,BODY),sections[r.t],BODY,INK,185)+10;
        char num[12];snprintf(num,sizeof num,"%d",n);
        int width=maxInt(25,textW(num,SMALL)+12);
        box(&bottom,x,y+6,width,18,8,focus?RAISED:PANEL);
        centered(&bottom,x,y+6,width,18,num,SMALL,SOFT);
        chevron(&bottom,296,y+h/2,folded[r.t]?0:1,MUTED);break;
    }
    case R_PAGE:
        if(r.t>=2){
            chevron(&bottom,23,y+h/2,1,ACCENT);
            text(&bottom,39,MID(y,h,BODY),"Show more",BODY,ACCENT,246);
        }else text(&bottom,18,MID(y,h,BODY),r.t?"Older threads":"Newer threads",BODY,ACCENT,280);
        break;
    case R_MORE:case R_PROJMORE:
        chevron(&bottom,r.kind==R_MORE?43:24,y+h/2,1,ACCENT);
        text(&bottom,r.kind==R_MORE?56:38,MID(y,h,BODY),r.kind==R_MORE?"Show more":"More projects",BODY,ACCENT,246);break;
    case R_EMPTY:
        text(&bottom,38,MID(y,h,SMALL),"No threads yet. Start one",SMALL,MUTED,252);break;
    case R_FOUND:
        avatar(&bottom,15,y+7,24,p->title);
        text(&bottom,50,MID(y,h,BODY),p->title,BODY,INK,222);chevron(&bottom,295,y+h/2,0,MUTED);break;
    case R_MATCH:{
        Inbox *a=&matches[r.t].item;
        text(&bottom,20,y+3,a->th.title,BODY,INK,280);
        text(&bottom,20,y+21,projectName(a->pid),SMALL,MUTED,264);break;
    }
    case R_OPTION:{
        Option *o=&options[r.t];
        int w=minInt(118,textW(o->value,SMALL));
        bool write=currentPage()->kind==CONFIRM&&r.t==1;
        int id=rowIcon(currentPage()->kind,o->code);
        int left=id<0?17:41;
        if(id>=0)icon(&bottom,24,y+h/2,id,16,focus?ACCENT:MUTED);
        text(&bottom,left,*o->sub?y+3:MID(y,h,BODY),o->label,BODY,write?AMBER:focus?INK:SOFT,288-w-left);
        if(*o->sub)text(&bottom,left,y+21,o->sub,SMALL,MUTED,302-left);
        if(w)rightText(&bottom,302,*o->sub?y+5:MID(y,h,SMALL),o->value,SMALL,ACCENT,118);
        else chevron(&bottom,296,y+h/2,0,MUTED);
        break;
    }
    case R_MENU:{
        const char *name[]={"","","Environments","Start tab","Usage range","Limits","Progress messages","Notifications","Display & input","Host & accounts","Advanced"};
        static const int ids[]={-1,-1,IC_SERVER,IC_FOLDER,IC_CALENDAR_CLOCK,IC_CHART_BAR,IC_MESSAGE_DOTS,IC_BELL_RINGING,IC_PALETTE,IC_USER_CIRCLE,IC_ADJUSTMENTS_HORIZONTAL};
        icon(&bottom,24,y+h/2,ids[r.t],16,focus?ACCENT:MUTED);
        text(&bottom,41,MID(y,h,BODY),name[r.t],BODY,INK,140);
        rightText(&bottom,279,MID(y,h,BODY),prefValue(r.t),BODY,MUTED,106);
        chevron(&bottom,295,y+h/2,0,MUTED);break;
    }
    case R_ADD_HOST:
        icon(&bottom,24,y+h/2,IC_PLUS,16,ACCENT);
        text(&bottom,41,MID(y,h,BODY),"Add environment",BODY,ACCENT,255);
        break;
    case R_HOST:
        icon(&bottom,25,y+h/2,IC_DEVICE_DESKTOP,16,opened?ACCENT:MUTED);
        text(&bottom,41,MID(y,h,BODY),hosts[r.t].name,BODY,INK,158);
        if(r.t==current)rightText(&bottom,252,MID(y,h,SMALL),"Current",SMALL,TEAL,74);
        moreIcon(289,y+h/2,MUTED);
        break;
    case R_TOOL:
        text(&bottom,20,MID(y,h,BODY),str(json_array_get(GET(catalog,"tools"),r.t),"name"),BODY,opened?INK:SOFT,280);break;
    }
}
static void drawList(void){
    int start=LIST_TOP,end=listBottom();
    clipTop=start;clipBottom=end;
    int y=start-listY;
    for(int i=0;i<nrows&&y<end;i++){
        int h=rowH(i);
        if(y+h>start)drawRow(i,y,h);
        y+=h;
    }
    if(!nrows){
        const char *empty=usageOpen()?busy()?"Loading...":metric==LIMITS?"No providers":"No models":
                          onPage()?saving()?"Saving...":waiting()?"Loading...":*currentPage()->error?"Press B to go back":"Nothing here yet":
                          trackerOpen()?waiting()?"Loading...":*board()->error?"Press Y to retry":"No matches":
                          view==OVERLAY?(panel==FIND?"No matches":"No commands loaded"):"No projects yet";
        centered(&bottom,10,start,300,end-start,empty,BODY,MUTED);
    }
    scrollBar(&bottom,start,end-start,listY,rowTop(nrows)+8);
    clipTop=0;clipBottom=240;
}
static void composer(void){
    bool run=working(state),armed=stopArmed>osGetTime();
    bool scrolled=chat.first<lastLine(&chat);
    int x=run?50:8,right=scrolled?162:202;
    rule(&bottom,196);
    if(run){
        box(&bottom,8,201,34,34,17,armed?RED:PANEL);
        icon(&bottom,25,218,IC_PLAYER_STOP_FILLED,16,armed?BG:RED);
    }
    if(scrolled){
        box(&bottom,167,201,35,34,16,feed.unread?ACCENT:RAISED);
        icon(&bottom,184,218,IC_ARROW_DOWN,20,feed.unread?BG:INK);
    }
    box(&bottom,x,201,right-x,34,16,PANEL);
    if(armed)centered(&bottom,x+4,201,right-8-x,34,"Tap stop again",SMALL,INK);
    else{
        bool create=newProjectAction();
        box(&bottom,x+9,210,17,17,6,RAISED);
        centered(&bottom,x+9,210,17,17,"X",SMALL,INK);
        text(&bottom,x+33,202,create?"New thread":"Reply",SMALL,INK,right-x-42);
        text(&bottom,x+33,217,create?projs[rowv[sel].p].title:title,SMALL,MUTED,right-x-42);
    }
    if(pendingCount()){
        box(&bottom,208,201,36,34,15,AMBER);
        icon(&bottom,226,218,IC_SHIELD_QUESTION,20,BG);
    }else{
        box(&bottom,208,201,36,34,15,PANEL);moreIcon(226,218,INK);
    }
    box(&bottom,250,201,62,34,16,SELECTED);
    icon(&bottom,264,218,IC_MICROPHONE,20,ACCENT);
    text(&bottom,276,MID(201,34,BODY),"Mic",BODY,INK,31);
}
static void drawBottom(void){
    box(&bottom,0,0,320,240,0,DRAWER);toolbar();
    if(view==OVERLAY){
        chevron(&bottom,17,59,2,MUTED);
        const char *headingText=onPage()?currentPage()->name:panel==HOME?"Settings":panel==FIND?"Find":panel==MACHINES?"Environments":"Advanced";
        text(&bottom,31,MID(40,38,LARGE),headingText,LARGE,INK,onPage()&&*currentPage()->shortcut?166:195);
        if(onPage()&&*currentPage()->shortcut){
            box(&bottom,205,44,106,29,9,SELECTED);
            buttonHint(&bottom,213,58,"X",currentPage()->shortcut,94);
        }else if(panel==MACHINES&&count<8){
            box(&bottom,216,44,96,29,9,SELECTED);buttonHint(&bottom,228,58,"X","Add",78);
        }else if(detail||panel==FIND){
            box(&bottom,240,44,72,29,10,ACCENT);
            centered(&bottom,240,44,72,29,panel==FIND?"X   Edit":"X   Run",BODY,BG);
        }
        drawList();rule(&bottom,216);
        bool pref=panel==HOME&&nrows&&rowv[sel].t>=START_TAB&&rowv[sel].t<=PROGRESS;
        if(!waiting()&&nrows)buttonHint(&bottom,15,228,"A",detail?"Run":panel==CATALOG?"Inspect":pref?"Change":onPage()?"Select":"Open",103);
        if(onPage()&&(inspector.length>CHAT_VIS||termPage()))buttonHint(&bottom,110,228,"Pad","Scroll",108);
        if(panel==MACHINES&&nrows&&rowv[sel].kind==R_HOST)buttonHint(&bottom,113,228,">","Details",105);
        if(!saving()&&(count||onPage()))buttonHint(&bottom,234,228,"B",waiting()?"Cancel":"Back",84);
    }else if(trackerOpen()){
        drawBoardControls();drawList();
    }else if(usageOpen()){
        drawUsageControls();
        if(bar<0)drawList();
    }else{
        drawList();
        if(view==CHAT)composer();
        else{
            rule(&bottom,216);
            const char *action="Open";
            if(nrows){
                Row r=rowv[sel];
                if((r.kind==R_PROJECT&&projs[r.p].open)||(r.kind==R_GROUP&&!folded[r.t]))action="Collapse";
                else if(r.kind==R_MORE||r.kind==R_PROJMORE)action="More";
            }
            buttonHint(&bottom,10,228,"A",action,87);
            buttonHint(&bottom,99,228,"X",tab==STATUS_TAB&&nrows&&rowv[sel].kind!=R_INBOX?"Projects":"New thread",109);
            buttonHint(&bottom,217,228,">","Actions",96);
        }
    }
    if(*status){
        int sy=listBottom()-32;
        box(&bottom,8,sy,304,28,12,RAISED);
        centered(&bottom,15,sy,290,28,status,SMALL,INK);
    }
}
#include "browser-controls.h"
#include "preview-draw.h"
#include "device-controls.h"
static void draw(void){
    if(cameraMode){drawViewfinder();return;}
    if(preview.active)previewDraw();
    else if(onPage()&&currentPage()->kind==READ_ASSET&&picture.ready)memcpy(top.frameBuffer,picture.pixels,sizeof picture.pixels);
    else drawTop();
    if(termPage()&&term.keyboard)termKeyboard();
    else if(preview.active&&preview.device&&preview.interactive)devicePanel();
    else if(preview.active&&!preview.device)browserPanel();else drawBottom();
}
#ifndef T3DS_SIM
static void showPending(const char *message,bool canCancel){
    u16 *front=top.frameBuffer,*touch=bottom.frameBuffer;
    top.frameBuffer=(u16*)gfxGetFramebuffer(GFX_TOP,GFX_LEFT,NULL,NULL);
    bottom.frameBuffer=(u16*)gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,NULL,NULL);
    if(front&&front!=top.frameBuffer)memcpy(top.frameBuffer,front,400*240*sizeof(u16));
    if(touch&&touch!=bottom.frameBuffer)memcpy(bottom.frameBuffer,touch,320*240*sizeof(u16));
    toolbar();
    box(&bottom,10,165,300,42,12,RAISED);
    dot(&bottom,26,186,3,ACCENT);
    text(&bottom,39,MID(165,42,BODY),message,BODY,INK,canCancel?167:258);
    if(canCancel)buttonHint(&bottom,219,186,"B","Cancel",86);
    gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();
}
static void notice(const char *s){
    top.frameBuffer=(u16*)gfxGetFramebuffer(GFX_TOP,GFX_LEFT,NULL,NULL);
    bottom.frameBuffer=(u16*)gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,NULL,NULL);
    box(&top,0,0,400,240,0,BG);box(&bottom,0,0,320,240,0,DRAWER);
    if(*thread)drawConversation();else centered(&top,10,79,380,80,"T3DS",HERO,INK);
    centered(&bottom,8,93,304,54,s,BODY,SOFT);
    gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();
}
#endif
