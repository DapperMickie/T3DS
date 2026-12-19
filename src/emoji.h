/* Asset format documented in assets/generate.py. Read bytewise on ARM so
   alias indices need no alignment. The renderer never edits source strings. */
extern const u8 t3dsAtlas[];
static unsigned atlas16(const u8 *p){return p[0]|(unsigned)p[1]<<8;}
static unsigned atlas32(unsigned offset){
    const u8 *p=t3dsAtlas+offset;
    return atlas16(p)|(atlas16(p+2)<<16);
}
static const char *atlasKey(unsigned i){return (const char*)t3dsAtlas+atlas32(16+i*4);}
static int atlasFind(const char *text,bool alias){
    int lo=alias?(int)atlas32(0):0,hi=lo+(int)atlas32(alias?4:0);
    while(lo<hi){
        int i=lo+(hi-lo)/2;
        const char *key=atlasKey(i);
        int cmp=strcmp(text,key);
        if(cmp<0)hi=i;
        else if(cmp>0)lo=i+1;
        else return alias?(int)atlas16((const u8*)key+strlen(key)+1):i;
    }
    return -1;
}
/* Longest match, including skin tones, keycaps, regional indicator pairs,
   tags and joined sequences. Presentation selectors have no bitmap. */
static int emojiMatch(const char *s,size_t cap,size_t *consumed){
    if(!cap||!*s)return -1;
    if((u8)*s<128&&(!(strchr("0123456789*#",*s))||cap<2||(u8)s[1]<0xe0))return -1;
    size_t n=0,keyLen=0;
    int index=-1;
    char key[48];
    bool join=false;
    while(n<cap&&s[n]){
        size_t bytes;
        unsigned cp=utf8Read(s+n,cap-n,&bytes);
        if(cp==0xfe0e)return -1;
        if(cp==0xfe0f){
            n+=bytes;if(index>=0)*consumed=n;continue;
        }
        if(n&&!join&&cp!=0x200d&&cp!=0x20e3&&
           !(cp>=0x1f3fb&&cp<=0x1f3ff)&&!(cp>=0x1f1e6&&cp<=0x1f1ff)&&
           !(cp>=0xe0020&&cp<=0xe007f))break;
        if(keyLen+bytes>=sizeof key)break;
        memcpy(key+keyLen,s+n,bytes);keyLen+=bytes;key[keyLen]=0;
        n+=bytes;join=cp==0x200d;
        if(!join){
            int found=atlasFind(key,false);
            if(found>=0){index=found;*consumed=n;}
        }
    }
    return index;
}
/* GitHub-style shortcodes belong only in rendered issue and PR prose.
   Preserve URLs, code spans, command text and stored edit buffers. */
static void expandEmoji(char *out,size_t cap,const char *s){
    size_t used=0;bool code=false;
    while(*s&&used+1<cap){
        if(*s=='\x60')code=!code;
        if(!code&&*s==':'&&s[1]&&(!used||strchr(" \r\n\t([!.,;>:",out[used-1]))){
            char alias[80];size_t n=0;
            while(n<sizeof alias-1&&s[n+1]&&s[n+1]!=':'&&(u8)s[n+1]>32)n++;
            if(n&&s[n+1]==':'){
                memcpy(alias,s+1,n);alias[n]=0;
                int index=atlasFind(alias,true);
                if(index>=0){
                    const char *emoji=atlasKey(index);
                    size_t bytes=strlen(emoji);
                    if(used+bytes>=cap)break;
                    memcpy(out+used,emoji,bytes);used+=bytes;s+=n+2;continue;
                }
            }
        }
        size_t bytes;utf8Read(s,(size_t)-1,&bytes);
        if((u8)*s>=0x80)emojiMatch(s,(size_t)-1,&bytes);
        if(used+bytes>=cap)break;
        memcpy(out+used,s,bytes);used+=bytes;s+=bytes;
    }
    if(cap)out[used]=0;
}
