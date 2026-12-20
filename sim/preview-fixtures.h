/* Fake peer for the real browser controller. No URL, keystroke or click
   ever leaves the simulator. The demo content is drawn in preview-draw.h. */
static struct {
    int click,scroll,keys,wheels,history,resize,inputs,n;
    bool selected[3];
    char text[96],type[24];
} sampleWeb;
static void simBrowserControl(const char *owner,bool can){
    json_t *packet=json_pack("{s:s,s:s,s:b,s:I}","type","control","controller",owner,
                             "canOperate",can,"generation",preview.generation+1);
    browserPacket(packet);json_decref(packet);
}
static void simulateBrowserInput(json_t *packet){
    const char *type=str(packet,"type");
    COPY(sampleWeb.type,type);sampleWeb.n++;
    if(!strcmp(type,"takeControl"))simBrowserControl("you",true);
    else if(!strcmp(type,"releaseControl"))simBrowserControl("unclaimed",true);
    else if(!strcmp(type,"mouse")&&!strcmp(str(packet,"action"),"up")){
        sampleWeb.click++;
        int y=preview.y*240/preview.vh+sampleWeb.scroll;
        if(y>=84&&y<204)sampleWeb.selected[(y-84)/40]^=true;
    }else if(!strcmp(type,"wheel")){
        sampleWeb.wheels++;sampleWeb.scroll+=(int)json_integer_value(GET(packet,"deltaY"))*240/preview.vh;
        if(sampleWeb.scroll<0)sampleWeb.scroll=0;
        if(sampleWeb.scroll>110)sampleWeb.scroll=110;
    }else if(!strcmp(type,"viewport")){
        json_t *setting=json_object_get(packet,"setting");sampleWeb.resize++;
        json_object_set_new(setting,"type",json_string("viewport"));browserPacket(setting);
    }else if(!strcmp(type,"text")){
        sampleWeb.inputs++;COPY(sampleWeb.text,str(packet,"text"));sampleWeb.scroll=75;
    }else if(!strcmp(type,"dialog")){
        COPY(sampleWeb.text,str(packet,"promptText"));
    }else if(!strcmp(type,"key")&&!strcmp(str(packet,"action"),"down")){
        sampleWeb.keys++;
        if(!strcmp(str(packet,"key"),"Backspace")&&*sampleWeb.text){
            size_t end=strlen(sampleWeb.text)-1;
            while(end&&((u8)sampleWeb.text[end]&0xc0)==0x80)end--;
            sampleWeb.text[end]=0;
        }
    }else if(!strcmp(type,"history"))sampleWeb.history+=json_integer_value(GET(packet,"delta"));
    else if(!strcmp(type,"reload"))sampleWeb.scroll=0;
    preview.dirty=true;
}
static void previewFixture(void){
    if(!preview.device){
        memset(&sampleWeb,0,sizeof sampleWeb);
        sampleWeb.selected[0]=true;
        json_t *v=json_pack("{s:s,s:i,s:i}","type","viewport","width",400,"height",240);
        browserPacket(v);json_decref(v);
        simBrowserControl(preview.interactive?"you":"unclaimed",preview.interactive);
        preview.fw=400;preview.fh=240;preview.ready=true;return;
    }
    int w=112,h=240;
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        u16 color=0x1084;
        if(y<20)color=0x2127;
        if(y>=8&&y<12&&x>=9&&x<70)color=0x9cff;
        if(y>30&&y<91&&x>=8&&x<w-8){
            color=0x2890+((x*14/w)<<11)+((90-y)/3<<5);
            if(x<40&&y>65&&y<69)color=0xffff;
        }
        if(y>=102&&x>=8&&x<w-8){
            int col=(x-8)%104,row=(y-102)%34;
            if(col<19&&row<19)color=0x4db8;
            else if(col>=25&&col<84&&row<5)color=0xe73c;
            else if(col>=25&&col<64&&row>=11&&row<14)color=0x8410;
        }
        preview.pixels[(x+(400-w)/2)*240+239-y-(240-h)/2]=color;
    }
    preview.fw=w;preview.fh=h;preview.ready=true;
}
