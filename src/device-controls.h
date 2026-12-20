/* Map only the visible device rectangle. Touch gestures capture their
   origin, so dragging onto a button never accidentally presses it. */
typedef struct {int x,y,w,h;} DeviceRect;
static DeviceRect deviceRect(void){
    if(!preview.ready||!preview.fw||!preview.fh)return (DeviceRect){0};
    int w=minInt(182,maxInt(1,preview.fw*203/preview.fh));
    int h=minInt(203,maxInt(1,preview.fh*182/preview.fw));
    return (DeviceRect){(196-w)/2,30+(203-h)/2,w,h};
}
static int devicePosition(int v,int size){return maxInt(0,minInt(10000,(2*v+1)*5000/size));}
static void deviceButton(const char *ios,const char *android){
    deviceSend(4,deviceBus.ios?json_pack("{s:s}","button",ios):json_pack("{s:s}","type",android));
}
static bool iosKey(const char *phase,int key){return deviceSend(6,json_pack("{s:s,s:i}","type",phase,"usage",key));}
static void deviceKey(int usage,int keycode){
    if(deviceBus.ios){if(iosKey("down",usage))iosKey("up",usage);}
    else deviceSend(0,json_pack("{s:s,s:i}","type","key","keycode",keycode));
}
static int iosTextUsage(char ch,bool *shift){
    static const char plain[]="1234567890",symbols[]="!@#$%^&*()";
    static const char normal[]="-=[]\\#;'\x60,./",upper[]="_+{}|~:\"\x7e<>?";
    if(!ch)return -1;
    *shift=false;
    if(ch>='a'&&ch<='z')return 4+ch-'a';
    if(ch>='A'&&ch<='Z'){*shift=true;return 4+ch-'A';}
    if(ch==' ')return 44;
    if(ch=='\n'||ch=='\r')return 40;
    const char *hit=strchr(plain,ch);if(hit)return 30+(int)(hit-plain);
    hit=strchr(symbols,ch);if(hit){*shift=true;return 30+(int)(hit-symbols);}
    hit=strchr(normal,ch);if(hit)return 45+(int)(hit-normal);
    if(ch=='~'){*shift=true;return 53;}
    hit=strchr(upper,ch);if(hit){*shift=true;return 45+(int)(hit-upper);}
    return -1;
}
static void deviceType(void){
    if(!deviceReady()||!keyboardButton("Text for the focused device field","","Type"))return;
    if(deviceBus.ios){
        bool shift=false;
        for(char *p=entry;*p;p++)if(iosTextUsage(*p,&shift)<0){
            browserHint("Use US keyboard characters");memset(entry,0,sizeof entry);return;
        }
        size_t n=strlen(entry);
        if(n<sizeof deviceBus.typing){memcpy(deviceBus.typing,entry,n+1);deviceBus.index=0;}
        else browserHint("Use a shorter message");
    }else{
        const char *s=entry;
        while(*s){
            size_t n=strlen(s);if(n>300)n=300;
            while(n&&((unsigned char)s[n]&0xc0)==0x80)n--;
            if(!n||!deviceSend(0,json_pack("{s:s,s:o}","type","text","text",json_stringn(s,n))))break;
            s+=n;
        }
    }
    memset(entry,0,sizeof entry);
}
static void deviceControl(int i){
    if(i==6){previousPage();return;}
    if(i==5){reloadPage();return;}
    if(!deviceReady()){browserHint("Waiting for device control");return;}
    if(i==0)deviceType();
    if(i==1)deviceButton("home","home");
    if(i==2)deviceButton("app_switcher","recents");
    if(i==3)deviceKey(40,66);
    if(i==4)deviceKey(42,67);
    if(i==7){if(deviceBus.ios)deviceKey(41,111);else deviceButton("back","back");}
}
static bool deviceInput(u32 k){
    if(k&KEY_B){previousPage();return true;}
    if(k&KEY_Y){reloadPage();return true;}
    if(deviceBus.typing[0]){
        if(!deviceReady()){memset(deviceBus.typing,0,sizeof deviceBus.typing);return true;}
        bool shift;int usage=iosTextUsage(deviceBus.typing[deviceBus.index++],&shift);
        if(usage>0){
            if(shift)iosKey("down",225);
            deviceKey(usage,0);
            if(shift)iosKey("up",225);
        }
        if(!deviceBus.typing[deviceBus.index]){memset(deviceBus.typing,0,sizeof deviceBus.typing);deviceBus.index=0;}
        return true;
    }
    DeviceRect r=deviceRect();
    if(k&KEY_TOUCH){
        touchPosition t;hidTouchRead(&t);
        deviceBus.tx=t.px;deviceBus.ty=t.py;deviceBus.pad=true;
        if(t.px>=r.x&&t.px<r.x+r.w&&t.py>=r.y&&t.py<r.y+r.h)
            deviceTouch("begin",devicePosition(t.px-r.x,r.w),devicePosition(t.py-r.y,r.h));
        return true;
    }
    if(deviceBus.pad){
        if(hidKeysHeld()&KEY_TOUCH){
            if(!deviceBus.pressed||!r.w||!r.h||osGetTime()<deviceBus.lastMotion+24)return false;
            touchPosition t;hidTouchRead(&t);int x=devicePosition(t.px-r.x,r.w),y=devicePosition(t.py-r.y,r.h);
            if(x==deviceBus.px&&y==deviceBus.py)return false;
            deviceTouch("move",x,y);deviceBus.lastMotion=osGetTime();return true;
        }
        deviceBus.pad=false;
        if(deviceBus.pressed)deviceTouch("end",deviceBus.px,deviceBus.py);
        else if(deviceBus.tx>=196&&deviceBus.tx<312&&deviceBus.ty>=30&&(deviceBus.ty-30)%29<26){
            int i=(deviceBus.ty-30)/29;
            if(i<7)deviceControl(i);
        }
        return true;
    }
    if(k&KEY_X)deviceControl(0);
    else if(k&KEY_A)deviceControl(3);
    else if(k&KEY_L)deviceControl(7);
    else if(k&KEY_R)deviceControl(1);
    else if(k&KEY_DLEFT)deviceKey(80,21);
    else if(k&KEY_DRIGHT)deviceKey(79,22);
    else if(k&KEY_DUP)deviceKey(82,19);
    else if(k&KEY_DDOWN)deviceKey(81,20);
    else if(k&KEY_ZL)deviceControl(4);
    else if(k&KEY_ZR)deviceControl(2);
    return k!=0;
}
static void devicePanel(void){
    box(&bottom,0,0,320,240,0,DRAWER);
    DeviceRect r=deviceRect();
    const char *stateName=deviceBus.failed?"Control failed":deviceBus.unavailable?"Input unavailable":deviceBus.typing[0]?"Typing…":
          deviceReady()?"Control":"Connecting…";
    text(&bottom,10,7,deviceBus.ios?"iOS":"Android",BODY,INK,120);
    rightText(&bottom,310,8,stateName,SMALL,deviceReady()?TEAL:SOFT,185);
    if(preview.ready)for(int y=0;y<r.h;y++)for(int x=0;x<r.w;x++){
        int tx=(400-preview.fw)/2+(2*x+1)*preview.fw/(2*r.w);
        int ty=(240-preview.fh)/2+(2*y+1)*preview.fh/(2*r.h);
        bottom.frameBuffer[(x+r.x)*240+239-y-r.y]=preview.pixels[tx*240+239-ty];
    }
    if(deviceBus.pressed){
        int x=deviceBus.px*preview.fw/10000+(400-preview.fw)/2,y=deviceBus.py*preview.fh/10000+(240-preview.fh)/2;
        dot(&top,x,y,6,BG);dot(&top,x,y,4,ACCENT);
    }
    const char *keys[]={"X   Type","R   Home","ZR   Apps","A   Enter","ZL   Delete","Y   Reload","B   Exit"};
    for(int i=0;i<7;i++)browserButton(196,30+29*i,116,26,keys[i],deviceReady()||i>4,i==0&&deviceReady());
    if(*preview.hint){box(&bottom,8,183,184,35,6,BG);centered(&bottom,10,183,180,35,preview.hint,SMALL,INK);}
}
