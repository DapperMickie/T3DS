/* One bounded response at a time. Authenticated requests only go to fixed
   T3 account and speech endpoints. Assets use their own short-lived paths. */
typedef struct {
    unsigned char *data;
    size_t size,limit,capacity,left,used;
    bool chunked,complete,headers,trailers;
    int crlf;
    char line[8192],mime[80];
#ifndef T3DS_SIM
    ts3ds_conn *conn;
    char *request;
    size_t sent,total;
    u64 deadline;
#endif
} MediaBody;
static void mediaDiscard(MediaBody *b){
#ifndef T3DS_SIM
    if(b->conn)ts3ds_conn_close(b->conn);
    if(b->request){memset(b->request,0,b->total);free(b->request);}
#endif
    free(b->data);memset(b,0,sizeof *b);
}
static bool assetPathAllowed(const char *path){
    const char prefix[]="/api/assets/";
    if(!path||strncmp(path,prefix,sizeof prefix-1)||strlen(path)>16384)return false;
    const char *token=path+sizeof prefix-1;
    size_t n=strspn(token,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.");
    if(!n||*token=='.'||token[n]!='/')return false;
    const char *name=token+n+1;
    if(!*name||strpbrk(name,"/\\?#")||!strcmp(name,".")||!strcmp(name,".."))return false;
    for(const char *p=name;*p;p++)if((unsigned char)*p<=32||(unsigned char)*p>=127)return false;
    return true;
}
#ifndef T3DS_WEB
static bool mediaBytes(MediaBody *b,const unsigned char *in,size_t n){
    if(n>b->limit-b->size)return false;
    if(b->size+n>b->capacity){
        size_t next=b->capacity?b->capacity*2:8192;
        if(next<b->size+n)next=b->size+n;
        if(next>b->limit)next=b->limit;
        void *grown=realloc(b->data,next+1);
        if(!grown)return false;
        b->data=grown;b->capacity=next;
    }
    if(n){memcpy(b->data+b->size,in,n);b->size+=n;b->data[b->size]=0;}
    return true;
}
static bool mediaNumber(size_t *out,const char *s,int base,size_t max){
    size_t value=0;bool any=false;
    while(*s){
        int digit=hexDigit(*s);
        if(digit<0||digit>=base)break;
        if((size_t)digit>max||value>(max-digit)/(size_t)base)return false;
        value=value*base+digit;s++;any=true;
    }
    while(*s==' '||*s=='\t')s++;
    if(!any||(*s&&!(base==16&&*s==';')))return false;
    *out=value;return true;
}
static bool mediaHeaders(MediaBody *b){
    if(strncmp(b->line,"HTTP/1.1 200 ",13)&&strncmp(b->line,"HTTP/1.0 200 ",13))return false;
    bool length=false;
    for(char *p=strstr(b->line,"\r\n")+2;*p&&*p!='\r';){
        char *end=strstr(p,"\r\n");if(!end)return false;
        *end=0;
        char *value=strchr(p,':');if(!value)return false;
        *value++=0;value+=strspn(value," \t");
        if(!strcasecmp(p,"Content-Length")){
            if(length||!mediaNumber(&b->left,value,10,b->limit)||!b->left)return false;
            length=true;
        }else if(!strcasecmp(p,"Transfer-Encoding")){
            if(b->chunked||strcasecmp(value,"chunked"))return false;
            b->chunked=true;
        }else if(!strcasecmp(p,"Content-Encoding")&&strcasecmp(value,"identity"))return false;
        else if(!strcasecmp(p,"Content-Type")){
            value[strcspn(value,"; \t")]=0;COPY(b->mime,value);
        }
        p=end+2;
    }
    b->used=0;b->headers=true;return b->chunked!=length;
}
/* Handles arbitrary TCP boundaries, including the CR and LF after each
   chunk. Reject ambiguous framing, redirects and truncated responses. */
static bool mediaFeed(MediaBody *b,const unsigned char *in,size_t n){
    while(n){
        if(b->complete)return false;
        if(!b->headers){
            if(b->used>=sizeof b->line-1||!*in)return false;
            b->line[b->used++]=(char)*in++;n--;
            if(b->used>=4&&!memcmp(b->line+b->used-4,"\r\n\r\n",4)){
                b->line[b->used]=0;if(!mediaHeaders(b))return false;
            }
        }else if(b->left){
            size_t take=n<b->left?n:b->left;
            if(!mediaBytes(b,in,take))return false;
            in+=take;n-=take;b->left-=take;
            if(!b->left){if(b->chunked)b->crlf=2;else b->complete=true;}
        }else if(b->crlf){
            if(*in++!=(b->crlf==2?'\r':'\n'))return false;
            n--;b->crlf--;
        }else{
            if(b->used>=sizeof b->line-1||!*in)return false;
            b->line[b->used++]=(char)*in++;n--;
            if(b->used>=2&&b->line[b->used-1]=='\n'){
                if(b->line[b->used-2]!='\r')return false;
                b->line[b->used-2]=0;b->used=0;
                if(b->trailers){if(!*b->line)b->complete=true;}
                else{
                    if(!mediaNumber(&b->left,b->line,16,b->limit-b->size))return false;
                    if(!b->left)b->trailers=true;
                }
            }
        }
    }
    return true;
}
#endif
#ifndef T3DS_SIM
static bool mediaStart(MediaBody *b,const char *path,const char *post,size_t limit){
    mediaDiscard(b);
    Host *h=&hosts[current];
    const char *authKey=liveKeys[current];
    const char audioPrefix[]="/api/voice/synthesis/audio?token=";
    bool session=!post&&!strcmp(path,"/api/auth/session"),synthesis=false;
    for(int i=0;i<4;i++){
        if(!post&&!strcmp(path,voiceCatalogs[i]))session=true;
        if(post&&!strcmp(path,voiceStreams[i]))synthesis=true;
    }
    if(post||session){
        if(!*authKey||strpbrk(authKey,"\r\n"))return false;
        if(!session&&!synthesis&&strcmp(path,"/api/voice/synthesis/local/models/download")&&
           strcmp(path,"/api/voice/synthesis/local/models/cancel")&&strcmp(path,"/api/voice/synthesis/local/models/remove")&&
           strcmp(path,"/api/auth/clients/revoke")&&strcmp(path,"/api/auth/pairing-links/revoke")&&
           strcmp(path,"/api/auth/connect-devices/approve")&&strcmp(path,"/api/auth/connect-devices/revoke"))return false;
    }else if(!assetPathAllowed(path)){
        if(strncmp(path,audioPrefix,sizeof audioPrefix-1)||!path[sizeof audioPrefix-1]||
           strlen(path)>4096||strpbrk(path," \r\n\t#"))return false;
    }
    if(strpbrk(h->ip," \r\n\t"))return false;
    size_t payload=post?strlen(post):0,cap=strlen(path)+payload+2048;
    b->request=malloc(cap);if(!b->request)return false;
    int n=snprintf(b->request,cap,"%s %s HTTP/1.1\r\nHost: %s:%u\r\nConnection: close\r\nAccept-Encoding: identity\r\n",
                   post?"POST":"GET",path,h->ip,h->port);
    if(n<0||(size_t)n>=cap)goto fail;
    int m=post?snprintf(b->request+n,cap-n,"Authorization: Bearer %s\r\nx-t3-orchestration-protocol: 2\r\nContent-Type: application/json\r\nContent-Length: %u\r\n\r\n%s",
                   authKey,(unsigned)payload,post):session?snprintf(b->request+n,cap-n,"Authorization: Bearer %s\r\nAccept: application/json\r\n\r\n",authKey):snprintf(b->request+n,cap-n,"\r\n");
    if(m<0||(size_t)m>=cap-n)goto fail;
    b->total=n+m;b->limit=limit;b->deadline=osGetTime()+45000;
    if(ts3ds_dial_tcp(node,h->ip,h->port,&b->conn)!=TS3DS_OK)goto fail;
    return true;
fail:
    mediaDiscard(b);return false;
}
static bool mediaStep(MediaBody *b){
    if(b->complete)return true;
    if(!b->conn||osGetTime()>b->deadline)return false;
    if(b->sent<b->total){
        ssize_t n=ts3ds_conn_write(b->conn,b->request+b->sent,b->total-b->sent);
        if(n==TS3DS_ERR_AGAIN)return true;
        if(n<=0)return false;
        b->sent+=n;
        if(b->sent==b->total){memset(b->request,0,b->total);free(b->request);b->request=NULL;}
        return true;
    }
    unsigned char buffer[8192];size_t budget=65536;
    while(budget&&!b->complete){
        ssize_t n=ts3ds_conn_read(b->conn,buffer,budget>sizeof buffer?sizeof buffer:budget);
        if(n==TS3DS_ERR_AGAIN)return true;
        if(n<=0||!mediaFeed(b,buffer,n))return false;
        b->deadline=osGetTime()+45000;budget-=n;
    }
    if(b->complete){ts3ds_conn_close(b->conn);b->conn=NULL;}
    return true;
}
#endif
