/* Keep manually provisioned MCP profiles intact. Only a paired device
   session is persisted. The one-time credential lives in RAM until we leave
   the pairing flow, and is never placed in a page, a log, or preferences. */
static void wipeBytes(void *dst,size_t n){
    volatile unsigned char *p=dst;
    while(n--)*p++=0;
}
static bool isTailAddress(const char *s){
    for(int i=0;i<4;i++){
        unsigned n=0;
        const char *part=s;
        while(*s>='0'&&*s<='9'){
            if(s-part==3)return false;
            n=n*10+(*s++-'0');
        }
        if(part==s||(s-part>1&&*part=='0')||n>255)return false;
        if((!i&&n!=100)||(i==1&&(n<64||n>127)))return false;
        if(i==3)return !*s;
        if(*s++!='.')return false;
    }
    return false;
}
static bool addressPort(const char *s,Host *h){
    const char *colon=strchr(s,':');
    if(!colon||colon==s||colon-s>=15+1||!colon[1])return false;
    char ip[16]={0};memcpy(ip,s,colon-s);
    if(!isTailAddress(ip))return false;
    unsigned port=0;
    for(const char *p=colon+1;*p;p++){
        if(*p<'0'||*p>'9'||port>6553)return false;
        port=10*port+(*p-'0');
    }
    if(!port||port>65535)return false;
    strcpy(h->ip,ip);h->port=port;return true;
}
static bool validCredential(const char *s,size_t cap){
    if(!*s)return false;
    for(size_t i=0;s[i];i++)
        if((unsigned char)s[i]<33||(unsigned char)s[i]>126||i+1>=cap)return false;
    return true;
}
static int hexDigit(char c){
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    if(c>='A'&&c<='F')return c-'A'+10;
    return -1;
}
static bool pairingParam(const char *params,const char *name,char *out,size_t cap){
    size_t k=strlen(name);
    while(params&&*params&&*params!='#'){
        const char *end=params+strcspn(params,"&#");
        if((size_t)(end-params)>k&&!memcmp(params,name,k)&&params[k]=='='){
            size_t n=0;
            for(const char *s=params+k+1;s<end;s++){
                int c=(unsigned char)*s;
                if(c=='%'){
                    if(end-s<3||hexDigit(s[1])<0||hexDigit(s[2])<0)return false;
                    c=16*hexDigit(s[1])+hexDigit(s[2]);s+=2;
                }else if(c=='+')c=' ';
                if(c<32||c==127||n+1>=cap)return false;
                out[n++]=(char)c;
            }
            out[n]=0;return n!=0;
        }
        params=*end=='&'?end+1:NULL;
    }
    return false;
}
typedef struct {
    Host host;
    char code[2049],bearer[1025],origin[144];
    bool pending;
    int rights;
} Pairing;
static Pairing pairing;
static void discardPairing(void){wipeBytes(&pairing,sizeof pairing);}
static bool readPairingLink(const char *link){
    /* Both the desktop /pair link and the hosted web and app wrappers. */
    char nested[2049]={0},host[2049]={0};
    bool ok=false;
    discardPairing();
    if(!strncasecmp(link,"t3code://pair?",14)){
        if(!pairingParam(link+14,"pairingUrl",nested,sizeof nested))goto end;
        link=nested;
    }
    if(strncasecmp(link,"http://",7)&&strncasecmp(link,"https://",8))goto end;
    const char *q=strchr(link,'?'),*hash=strchr(link,'#');
    if(q&&hash&&q>hash)q=NULL;
    if(!pairingParam(hash?hash+1:NULL,"token",pairing.code,sizeof pairing.code)&&
       !pairingParam(q?q+1:NULL,"token",pairing.code,sizeof pairing.code))goto end;
    if(!validCredential(pairing.code,sizeof pairing.code))goto end;
    if(q&&pairingParam(q+1,"host",host,sizeof host))link=host;
    else if(q&&strstr(q,"host="))goto end;
    bool secure=!strncasecmp(link,"https://",8);
    if(!secure&&strncasecmp(link,"http://",7))goto end;
    const char *start=link+(secure?8:7);
    size_t len=strcspn(start,"/?#");
    if(!len||len>=sizeof pairing.origin)goto end;
    if(start[len]=='/'&&start[len+1]&&start[len+1]!='?'&&start[len+1]!='#'&&
        (strncmp(start+len,"/pair",5)||!strchr("/?#",start[len+5])))goto end;
    for(size_t i=0;i<len;i++){
        char c=start[i];
        if(!(c>='0'&&c<='9')&&!(c>='a'&&c<='z')&&!(c>='A'&&c<='Z')&&!strchr(".-:[]",c))goto end;
    }
    memcpy(pairing.origin,start,len);pairing.origin[len]=0;
    if(!secure){
        char addr[150];
        snprintf(addr,sizeof addr,"%s%s",pairing.origin,strchr(pairing.origin,':')?"":":80");
        addressPort(addr,&pairing.host);
    }
    if(q){
        char label[144];
        if(pairingParam(q+1,"label",label,sizeof label))COPY(pairing.host.name,label);
    }
    ok=true;
end:
    wipeBytes(nested,sizeof nested);wipeBytes(host,sizeof host);
    if(!ok)discardPairing();
    return ok;
}
#include "mobile-http.h"
#ifndef T3DS_SIM
#define PAIRS_FILE DIR3 "paired.cfg"
static void loadPaired(void){
    FILE *f=fopen(PAIRS_FILE,"r");
    if(!f&&!rename(PAIRS_FILE ".bak",PAIRS_FILE))f=fopen(PAIRS_FILE,"r");
    if(!f)return;
    char line[1200],address[32],token[1025];
    while(count<8&&fgets(line,sizeof line,f)){
        Host h={.paired=true};
        long long expiry;
        if(sscanf(line,"%31s %lld %1024s %27[^\r\n]",address,&expiry,token,h.name)!=4||
           !addressPort(address,&h)||!validCredential(token,sizeof token))continue;
        h.expires=(time_t)expiry;
        strcpy(liveKeys[count],token);hosts[count++]=h;
    }
    wipeBytes(token,sizeof token);wipeBytes(line,sizeof line);fclose(f);
}
#endif
/* Write the whole new set before replacing the old one. A reboot between
   the two renames recovers the previous file. A failed save keeps the old
   environment and lets the user retry without exchanging the code twice. */
static bool savePaired(int replace,const Host *added,const char *token){
#ifdef T3DS_SIM
    (void)replace;(void)added;(void)token;return true;
#else
    FILE *f=fopen(PAIRS_FILE ".tmp","w");
    if(!f)return false;
    bool ok=true;
    for(int i=0;i<=count;i++){
        const Host *h=i==replace?added:i<count?&hosts[i]:NULL;
        if(!h||!h->paired)continue;
        const char *key=i==replace?token:liveKeys[i];
        if(fprintf(f,"%s:%u %lld %s %s\n",h->ip,h->port,(long long)h->expires,key,h->name)<0)ok=false;
    }
    if(fclose(f))ok=false;
    if(!ok){remove(PAIRS_FILE ".tmp");return false;}
    remove(PAIRS_FILE ".bak");
    bool hadFile=rename(PAIRS_FILE,PAIRS_FILE ".bak")==0;
    if(rename(PAIRS_FILE ".tmp",PAIRS_FILE)){
        if(hadFile)rename(PAIRS_FILE ".bak",PAIRS_FILE);
        remove(PAIRS_FILE ".tmp");return false;
    }
    if(hadFile)remove(PAIRS_FILE ".bak");
    return true;
#endif
}
enum { CAM_IDLE,CAM_PAIR,CAM_PROMPT,CAM_PHOTO };
static int cameraMode;
static void openViewfinder(int mode);
static void closeViewfinder(void);
static void drawViewfinder(void);
static void addEnvironment(void);
static void manageEnvironment(int host);
static void showEnvironments(void);
static void forgetMobileShell(void);
