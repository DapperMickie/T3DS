/* The mobile API uses HTTP for bounded history and PR patches. Only send
   requests to the configured tailnet machine. Reject redirects and large
   responses; a path never comes from an arbitrary link in a message. */
#ifndef T3DS_SIM
static bool appendComponent(char *dst,size_t cap,const char *s){
    size_t i=strlen(dst);
    static const char hex[]="0123456789ABCDEF";
    for(;*s;s++){
        unsigned char c=(unsigned char)*s;
        if(i+3>=cap)return false;
        if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||strchr("-_.~",c))dst[i++]=c;
        else{dst[i++]='%';dst[i++]=hex[c>>4];dst[i++]=hex[c&15];}
    }
    dst[i]=0;return true;
}
static json_t *document(const char *route,json_t *args){
    if(!liveKeys[current][0]){strcpy(status,"Add live.cfg to connect this view");return NULL;}
    char path[16384],header[19200];
    bool patch=!strcmp(route,"patch");
    if(patch)strcpy(path,"/api/pull-requests/diff");
    else {
        strcpy(path,"/api/orchestration/threads/");
        if(!appendComponent(path,sizeof path,str(args,"threadId")))return NULL;
        strcat(path,"/history?view=conversation&cursor=");
        if(!appendComponent(path,sizeof path,str(args,"cursor"))){strcpy(status,"History cursor too large");return NULL;}
    }
    char *body=patch?json_dumps(args,JSON_COMPACT):NULL;
    if(patch&&!body)return NULL;
    Host *h=&hosts[current];
    int n=snprintf(header,sizeof header,
        "%s %s HTTP/1.1\r\nHost: %s:%u\r\nAuthorization: Bearer %s\r\n"
        "x-t3-orchestration-protocol: 2\r\nContent-Type: application/json\r\n"
        "Accept: application/json\r\nContent-Length: %u\r\nConnection: close\r\n\r\n",
        patch?"POST":"GET",path,h->ip,h->port,liveKeys[current],body?(unsigned)strlen(body):0);
    pendingLabel=patch?"Loading changes":"Loading history";
    pendingSince=osGetTime();cancelled=pendingVisible=false;cancellable=true;
    ts3ds_conn *conn=NULL;
    bool ok=n>0&&n<(int)sizeof header&&ts3ds_dial_tcp(node,h->ip,h->port,&conn)==TS3DS_OK&&
        transfer(conn,header,n,true)&&(!body||transfer(conn,body,strlen(body),true));
    free(body);
    char *data=NULL;size_t used=0;u64 until=osGetTime()+30000;
    while(ok&&!data&&used<16384&&osGetTime()<until&&keepWaiting()){
        ts3ds_poll(node);
        ssize_t got=ts3ds_conn_read(conn,wire+used,4096);
        if(got==TS3DS_ERR_AGAIN){svcSleepThread(3000000);continue;}
        if(got<=0)break;
        used+=got;wire[used]=0;data=strstr(wire,"\r\n\r\n");
    }
    json_t *out=NULL;
    const char *why="Could not read from T3";
    if(data){
        *data=0;data+=4;
        int code=atoi(wire+9);
        char *cl=strcasestr(wire,"\r\ncontent-length:");
        size_t length=cl?strtoul(cl+strlen("\r\ncontent-length:"),NULL,10):0;
        size_t have=used-(data-wire);
        if(code==403||code==401)why="Check this device's T3 permissions";
        else if(code!=200)why="This document is unavailable";
        else if(length>4*1024*1024)why="Document exceeds 4 MB";
        else if(length&&length>=have){
            char *buf=length<=sizeof wire-24000?data:malloc(length);
            if(buf&&buf!=data)memcpy(buf,data,have);
            if(buf&&transfer(conn,buf+have,length-have,false))out=json_loadb(buf,length,0,NULL);
            if(buf!=data)free(buf);
        }
    }
    if(conn)ts3ds_conn_close(conn);
    pendingLabel=NULL;
    if(!out)COPY(status,cancelled?"Cancelled":why);
    return out;
}
#endif
