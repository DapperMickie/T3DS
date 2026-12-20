/* Four columns of ink and a spacer make a complete 80-column screen legible
   without dropping strokes by downsampling the proportional UI typeface. */
static const u32 terminalFont[]={
    0x0000000,0x4444404,0xaa00000,0xafaafa0,0x6a462ac,0x9284a49,0x4aa4ab5,0x4400000,
    0x2444442,0x4222224,0x00aea00,0x004e400,0x0000048,0x000e000,0x0000004,0x1122448,
    0x6999996,0x4c4444e,0x691248f,0xe11611e,0x226aaf2,0xf88e11e,0x688e996,0xf112244,
    0x6996996,0x6997116,0x0040040,0x0040048,0x1248421,0x00f0f00,0x8421248,0x6912404,
    0x699bb86,0x699f999,0xe99e99e,0x7888887,0xe99999e,0xf88e88f,0xf88e888,0x788b997,
    0x999f999,0xe44444e,0x7111196,0x99acaa9,0x888888f,0x9ff9999,0x9ddbb99,0x6999996,
    0xe99e888,0x69999a5,0xe99eaa9,0x788611e,0xe444444,0x9999996,0x9999a44,0x9999ff9,
    0x9996999,0x9996222,0xf12488f,0xe88888e,0x8844221,0xe22222e,0x4a00000,0x000000f,
    0x8400000,0x0061797,0x88e999e,0x0078887,0x1179997,0x0069f87,0x348e444,0x0079716,
    0x88e9999,0x40c444e,0x20222a4,0x889aca9,0xc44444e,0x00aff99,0x00e9999,0x0069996,
    0x00e99e8,0x0079971,0x00b8888,0x007861e,0x44e4443,0x0099997,0x0099944,0x0099ff6,
    0x0099699,0x0099716,0x00f124f,0x3448443,0x4444444,0xc44244c,0x005a000
};
static u16 termColor(VTermColor c){
    if(VTERM_COLOR_IS_DEFAULT_FG(&c))return RGB(221,226,240);
    if(VTERM_COLOR_IS_DEFAULT_BG(&c))return BG;
    if(VTERM_COLOR_IS_INDEXED(&c)&&c.indexed.idx<16){
        static const u16 palette[]={RGB(32,34,41),RED,GREEN,AMBER,RGB(124,159,255),RGB(209,140,246),TEAL,SOFT,
            MUTED,RGB(255,154,166),RGB(130,236,163),RGB(251,218,122),ACCENT,RGB(232,176,255),RGB(130,227,233),INK};
        return palette[c.indexed.idx];
    }
    vterm_screen_convert_color_to_rgb(term.screen,&c);
    return RGB(c.rgb.red,c.rgb.green,c.rgb.blue);
}
static void termGlyph(int x,int y,int w,int h,unsigned ch,u16 fg,bool bold,bool italic){
    if(!ch||ch==' '||ch==UINT32_MAX)return;
    if(ch>=0x2580&&ch<=0x2593){
        if(ch==0x2580)box(&top,x,y,w,h/2,0,fg);
        else if(ch<=0x2588){int l=((int)ch-0x2580)*h/8;box(&top,x,y+h-l,w,l,0,fg);}
        else if(ch<=0x258f)box(&top,x,y,maxInt(1,(0x2590-(int)ch)*w/8),h,0,fg);
        else if(ch==0x2590)box(&top,x+w/2,y,w-w/2,h,0,fg);
        else for(int i=0;i<w;i++)for(int j=0;j<h;j++)blend(&top,x+i,y+j,fg,(ch-0x2590)*64);
        return;
    }
    if(ch>=0x2500&&ch<=0x257f){
        int l=x+w/2,t=y+h/2;
        bool a=ch==0x2500||ch==0x2501||ch==0x2550,b=ch==0x2502||ch==0x2503||ch==0x2551;
        if(!b)box(&top,(ch==0x250c||ch==0x2514||ch==0x251c)?l:x,t,
                  (ch==0x2510||ch==0x2518||ch==0x2524)?w/2+1:(ch==0x250c||ch==0x2514||ch==0x251c)?w-w/2:w,1,0,fg);
        if(!a)box(&top,l,(ch==0x250c||ch==0x2510||ch==0x252c)?t:y,1,
                  (ch==0x2514||ch==0x2518||ch==0x2534)?h/2+1:(ch==0x250c||ch==0x2510||ch==0x252c)?h-h/2:h,0,fg);
        return;
    }
    if(w==5&&ch>=32&&ch<127){
        u32 bits=terminalFont[ch-32];
        for(int r=0;r<7;r++)for(int c=0;c<4;c++)if(bits&(1u<<(27-4*r-c))){
            int col=x+c+(italic&&r<3);
            blend(&top,col,y+1+r,fg,255);
            if(bold&&col<x+4)blend(&top,col+1,y+1+r,fg,100);
        }
        return;
    }
    Glyph *g=glyph(SMALL,ch);if(!g||!g->w||!g->h||!g->a)return;
    int dw=minInt(w,g->w),dh=minInt(h,g->h);
    for(int j=0;j<dh;j++)for(int i=0;i<dw;i++){
        int col=x+(w-dw)/2+i+(italic&&j<dh/3);
        if(col>=x+w)continue;
        int a=g->a[j*g->h/dh*g->w+i*g->w/dw];
        blend(&top,col,y+(h-dh)/2+j,fg,a);
        if(bold&&col<x+w-1)blend(&top,col+1,y+(h-dh)/2+j,fg,a/2);
    }
}
static void termDraw(void){
    termFit();
    VTermPos cur;vterm_state_get_cursorpos(vterm_obtain_state(term.vt),&cur);
    const int w=term.zoom?8:5,h=term.zoom?13:9,sy=240-h*termHeight();
    json_t *v=GET(currentPage()->data,"snapshot");
    bool live=*terminalSubscription&&!strcmp(str(v,"status"),"running");
    char label[80];
    if(!term.follow)snprintf(label,sizeof label,"Row %d   Col %d",term.y+1,term.x+1);
    else snprintf(label,sizeof label,"%s  %d x %d",term.clamped?"Clipped":term.alt?"Alt screen":term.keyboard?"Live keys":
                  live?"Live":*terminalSubscription?str(v,"status"):"Y to reconnect",term.cols,term.rows);
    dot(&top,11,sy/2,3,live?TEAL:AMBER);
    text(&top,21,MID(0,sy,SMALL),orText(str(v,"label"),str(v,"terminalId")),SMALL,INK,175);
    rightText(&top,391,MID(0,sy,SMALL),label,SMALL,term.follow?SOFT:ACCENT,186);
    rule(&top,sy-1);
    for(int r=0;r<termHeight();r++)for(int c=0;c<termWidth();c++){
        int x=c*w,y=sy+r*h,px=term.x+c,py=term.y+r;
        VTermScreenCell cell={0};
        if(!termCell(px,py,&cell))continue;
        u16 fg=termColor(cell.fg),bg=termColor(cell.bg);
        if(cell.attrs.reverse){u16 swap=fg;fg=bg;bg=swap;}
        bool cursor=live&&term.cursor&&cur.col==px&&cur.row==py;
        int width=cell.width==2?2*w:w;
        if(cursor&&term.shape<2){bg=ACCENT;fg=BG;}
        if(bg!=BG)box(&top,x,y,width,h,0,bg);
        if(!cell.attrs.conceal&&cell.chars[0]!=UINT32_MAX){
            for(int j=0;j<VTERM_MAX_CHARS_PER_CELL&&cell.chars[j];j++)
                termGlyph(x,y,width,h,cell.chars[j],fg,cell.attrs.bold,cell.attrs.italic);
            if(cell.attrs.underline)box(&top,x,y+h-1,width,1,0,fg);
            if(cell.attrs.strike)box(&top,x,y+h/2,width,1,0,fg);
        }
        if(cursor&&term.shape==2)box(&top,x,y+h-2,w,2,0,ACCENT);
        if(cursor&&term.shape==3)box(&top,x,y,2,h,0,ACCENT);
        if(cell.width==2)c++;
    }
}
static void termKeyboard(void){
    box(&bottom,0,0,320,240,0,DRAWER);
    const char *tools[]={"B   Done","X   Paste",term.fn?"Y   ABC":"Y   Fn",term.zoom?"Zoom -":"Zoom +"};
    const char *mods[]={"Ctrl","Alt","Shift","R Tab","Delete","L Esc","F11","F12","Space","A Enter"};
    for(int i=0;i<54;i++){
        int x,y,w,h;char t[16];const char *key;
        bool hot=term.touch&&term.hot==i;
        if(i<40){
            x=i%10*32;y=34+i/10*32;w=32;h=32;
            if(!term.fn){t[0]=(term.mods&VTERM_MOD_SHIFT?termShift:termBase)[i];t[1]=0;key=t;}
            else if(i<10){snprintf(t,sizeof t,"F%d",i+1);key=t;}
            else if(i<20)key=termSpecial[i-10];
            else{t[0]=termSymbols[i-20];t[1]=0;key=t;}
        }else if(i<50){
            x=i%5*64;y=i<45?162:200;w=64;h=38;key=mods[i-40];
            hot|=i==40?(term.mods&VTERM_MOD_CTRL)!=0:i==41?(term.mods&VTERM_MOD_ALT)!=0:
                 i==42?(term.mods&VTERM_MOD_SHIFT)!=0:i==49;
        }else{
            x=(i-50)*80;y=0;w=80;h=34;key=tools[i-50];
            hot|=i==52&&term.fn;
        }
        box(&bottom,x+2,y+2,w-4,h-4,6,hot?ACCENT:i>=50?PANEL:i>=40?SELECTED:RAISED);
        centered(&bottom,x+1,y+1,w-2,h-2,key,i<40&&!term.fn?BODY:SMALL,hot?BG:i>=50?SOFT:INK);
    }
    if(*status){box(&bottom,4,0,312,34,7,SELECTED);centered(&bottom,7,0,306,34,status,SMALL,AMBER);}
}
