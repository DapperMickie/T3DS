/* One read-only activity row. Keep only the operation name and identity,
   never command arguments, output, private reasoning or a tool transcript. */
enum { ACT_COMMAND,ACT_EDIT,ACT_SEARCH,ACT_BROWSER,ACT_TASK,ACT_AGENT,ACT_TOOL };
typedef struct {char id[THREAD_CAP],label[48];int kind;} Activity;
static Activity work[8];
static int workCount;
static void clearActivity(void){workCount=0;}
static bool plainCommand(char *out,size_t cap,const char *s){
    size_t n=strlen(s);
    if(!n||n>=cap||!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_",*s))return false;
    if(strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.")!=n)return false;
    if(n>4&&!strcasecmp(s+n-4,".exe"))n-=4;
    if(n<1||n>40)return false;
    memcpy(out,s,n);out[n]=0;return true;
}
static void commandLabel(char *out,size_t cap,const char *s){
    copy(out,cap,"command");
    /* Unwrap common shell invocations and stop at the first program. */
    for(int pass=0;pass<3;pass++){
        s+=strspn(s," \t\r\n'\"&");
        size_t n=strcspn(s," \t\r\n'\";|&()>\x60");
        if(!n||n>=256)return;
        char word[256];memcpy(word,s,n);word[n]=0;
        const char *base=word;
        for(char *p=word;*p;p++)if(*p=='/'||*p=='\\')base=p+1;
        if(!plainCommand(out,cap,base))return;
        if(strcasecmp(out,"powershell")&&strcasecmp(out,"pwsh")&&strcasecmp(out,"cmd")&&
           strcasecmp(out,"bash")&&strcasecmp(out,"sh")&&strcasecmp(out,"zsh"))return;
        s+=n;bool wrapper=false;
        for(int flag=0;flag<8;flag++){
            s+=strspn(s," \t'\"");
            n=strcspn(s," \t\r\n'\"");
            if((n==2&&(!strncasecmp(s,"-c",2)||!strncasecmp(s,"/c",2)))||
               (n==3&&!strncasecmp(s,"-lc",3))||(n==8&&!strncasecmp(s,"-Command",8))){
                s+=n;wrapper=true;break;
            }
            if(!n||(*s!='-'&&*s!='/'))return;
            s+=n;
        }
        if(!wrapper)return;
    }
}
static bool updateActivity(json_t *item){
    const char *id=str(item,"id"),*type=str(item,"type"),*status=str(item,"status");
    if(!*id||strlen(id)>=THREAD_CAP)return false;
    int pos=0;while(pos<workCount&&strcmp(work[pos].id,id))pos++;
    if(strcmp(status,"running")&&strcmp(status,"pending")&&strcmp(status,"waiting")){
        if(pos==workCount)return false;
        workCount--;memmove(work+pos,work+pos+1,(workCount-pos)*sizeof *work);return true;
    }
    Activity a={0};
    COPY(a.id,id);
    if(!strcmp(type,"command_execution")){
        a.kind=ACT_COMMAND;commandLabel(a.label,sizeof a.label,str(item,"input"));
    }else if(!strcmp(type,"file_change")){
        a.kind=ACT_EDIT;strcpy(a.label,"Editing files");
    }else if(!strcmp(type,"file_search")){
        a.kind=ACT_SEARCH;strcpy(a.label,"Searching files");
    }else if(!strcmp(type,"web_search")){
        a.kind=ACT_BROWSER;strcpy(a.label,"Searching the web");
    }else if(!strcmp(type,"todo_list")||!strcmp(type,"proposed_plan")){
        a.kind=ACT_TASK;strcpy(a.label,"Updating plan");
    }else if(!strcmp(type,"subagent")){
        a.kind=ACT_AGENT;strcpy(a.label,"Working with an agent");
    }else if(!strcmp(type,"dynamic_tool")){
        a.kind=ACT_TOOL;
        const char *name=str(item,"toolName"),*tail;
        while((tail=strstr(name,"__")))name=tail+2;
        if(!plainCommand(a.label,sizeof a.label,name))strcpy(a.label,"tool");
    }else return false;
    if(pos<workCount&&a.kind==work[pos].kind&&!strcmp(work[pos].label,a.label))return false;
    if(pos==8){memmove(work,work+1,7*sizeof *work);workCount--;pos--;}
    work[pos]=a;
    if(pos==workCount)workCount++;
    return true;
}
