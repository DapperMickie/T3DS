/* The wire format uses UTF-16 offsets. The keyboard, JSON parser and renderer
   keep UTF-8. Never treat a continuation byte as a character or copy half a
   scalar when a fixed-size display field ends. */
static unsigned utf8Read(const char *text,size_t remaining,size_t *bytes){
    const u8 *p=(const u8*)text;
    *bytes=0;
    if(!remaining||!*p)return 0;
    unsigned c=*p;*bytes=1;
    if(c<128)return c;
    if(c<0xc2||c>0xf4)return 0xfffd;
    unsigned n=c>=0xf0?4:c>=0xe0?3:2;
    if(n>remaining)return 0xfffd;
    c&=0x7f>>n;
    for(unsigned i=1;i<n;i++){
        if((p[i]&0xc0)!=0x80)return 0xfffd;
        c=(c<<6)|(p[i]&63);
    }
    if((n==3&&c<0x800)||(n==4&&c<0x10000)||(c>=0xd800&&c<=0xdfff)||c>0x10ffff)return 0xfffd;
    *bytes=n;
    return c;
}
#include "emoji.h"
static size_t utf16Length(const char *s){
    size_t units=0,bytes;
    while(*s){
        units+=utf8Read(s,(size_t)-1,&bytes)>0xffff?2:1;
        s+=bytes;
    }
    return units;
}
static void copyn(char *dst,size_t cap,const char *src,size_t len){
    if(!cap)return;
    size_t i=0,o=0;
    while(i<len&&src[i]&&o+1<cap){
        size_t bytes;
        unsigned cp=utf8Read(src+i,len-i,&bytes);
        if(cp==0xfffd&&bytes==1){
            if(len-i<4&&(u8)src[i]>=0xc2)break;
            dst[o++]='?';
        }else if(cp<32||cp==127)dst[o++]=' ';
        else{
            if((cp>=128||cp=='#'||cp=='*'||(cp>='0'&&cp<='9'))&&cap-o<=48)
                emojiMatch(src+i,len-i,&bytes);
            if(o+bytes>=cap)break;
            memmove(dst+o,src+i,bytes);o+=bytes;
        }
        i+=bytes;
    }
    dst[o]=0;
}
