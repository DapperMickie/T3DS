/* T3's active sort keys use a descending base-26 timestamp. A manual
   order expires when the thread returns from a more recent run. */
#define ORDER_CAP 128
static int64_t orderTime(const char *s){
    int64_t seconds=stamp(s);
    if(seconds<=0)return 0;
    int frac=0;
    if(strlen(s)>20&&s[19]=='.'){
        for(int i=20;i<23;i++){
            frac*=10;
            if(*s&&s[i]>='0'&&s[i]<='9')frac+=s[i]-'0';
            else{for(;i<22;i++)frac*=10;break;}
        }
    }
    return seconds*1000+frac;
}
static void orderAt(char *out,int64_t stampMs){
    int64_t value=141167095653375LL-stampMs;
    for(int k=10;k>=1;k--){out[k]='a'+(int)(value%26);value/=26;}
    out[0]='0';out[11]='n';out[12]=0;
}
static void setReturnOrder(json_t *v){
    const char *manual=str(v,"activeOrderKey");
    int64_t changed=orderTime(str(v,"activeOrderAt")),anchor=0;
    const char *fields[]={"createdAt","unsettledAt","latestRunRequestedAt","latestRunCompletedAt"};
    for(int j=0;j<4;j++){
        int64_t t=orderTime(str(v,fields[j]));
        if(t>anchor)anchor=t;
    }
    char key[16];
    if(*manual&&changed&&anchor<=changed){
        orderAt(key,changed+60000);
        putString(v,"returnKey",strcmp(key,manual)<0?manual:key);
    }else{
        orderAt(key,anchor?anchor:orderTime(str(v,"updatedAt")));
        putString(v,"returnKey",key);
    }
}
static const char *rowOrderKey(json_t *t){
    return str(t,IS(t,"pinned")?"pinOrderKey":"returnKey");
}
static int inboxOrder(const void *x,const void *y){
    json_t *a=*(json_t* const*)x,*b=*(json_t* const*)y;
    if(IS(a,"pinned")!=IS(b,"pinned"))return IS(b,"pinned")?1:-1;
    int n=strcmp(orText(rowOrderKey(a),"~"),orText(rowOrderKey(b),"~"));
    if(!n)n=strcmp(str(b,"updatedAt"),str(a,"updatedAt"));
    return n?n:strcmp(str(a,"threadId"),str(b,"threadId"));
}
static bool validPlace(const char *s){
    if(!*s)return true;
    if(*s=='0')s++;
    size_t n=strlen(s);
    return n&&n<ORDER_CAP-3&&s[n-1]!='a'&&strspn(s,"abcdefghijklmnopqrstuvwxyz")==n;
}
/* Leave room on either side of the new key. Never send an inverted pair
   or rewrite unrelated threads when a legacy host supplies no order keys. */
static bool placeBetween(char out[ORDER_CAP],const char *before,const char *after){
    if(!validPlace(before)||!validPlace(after)||(*after&&strcmp(before,after)>=0))return false;
    const char *a=before,*b=after;
    int n=0;
    if(*a=='0'||*b=='0'){
        out[n++]='0';
        if(*a=='0')a++;
        b=*b=='0'?b+1:"";
    }
    while(n<ORDER_CAP-1){
        int l=*a?*a-'a':0,r=*b?*b-'a':26;
        if(l==r){out[n++]=(char)('a'+l);if(*a)a++;b++;continue;}
        if(r-l>1){out[n++]=(char)('a'+(l+r+1)/2);break;}
        if(*b&&b[1]){out[n++]=*b;break;}
        out[n++]=(char)('a'+l);if(*a)a++;b="";
    }
    out[n]=0;
    return validPlace(out)&&strcmp(before,out)<0&&(!*after||strcmp(out,after)<0);
}
