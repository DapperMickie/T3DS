/* Composer pickers share a draft. Only the serialized suggestion is sent,
   never the provider catalog, absolute skill path, or source link. */
enum { INS_SKILL=1200,INS_COMMAND,INS_PATH,INS_MODEL,INS_QUERY,INS_MATCH,INS_MORE,
       INS_ALL,INS_ADD,INS_UNDO,INS_PROMPT,INS_SCAN,INS_IMPORT,INS_BREAK,INS_REPLACE };
static bool insertPage(int kind){return kind==INSERT_MENU||kind==INSERT_LIST||kind==INSERT_IMPORT;}
static Page *draftOwner(void){
    for(int j=depth-1;j>=0;j--)if(stack[j].kind==NEW_DRAFT||stack[j].kind==SEND_DRAFT)return &stack[j];
    return NULL;
}
static json_t *activeDraft(void){Page *p=draftOwner();return p?p->args:NULL;}
static bool setMessage(json_t *a,const char *s){
    if(strlen(s)>5600||utf16Length(s)>4000){strcpy(status,"Message too long. Attach a file instead");return false;}
    json_t *v=json_string(s);
    if(!v)return false;
    json_object_set_new(a,"undo",json_string(str(a,"message")));json_object_set_new(a,"message",v);
    return true;
}
static bool insertInto(json_t *a,int cut,const char *before,const char *s,const char *after){
    const char *old=str(a,"message");size_t len=strlen(old);
    if(cut<0||(size_t)cut>len){strcpy(status,"Draft changed. Try again");return false;}
    char *result=malloc(len+strlen(before)+strlen(s)+strlen(after)+1);
    if(!result){strcpy(status,"Low memory");return false;}
    memcpy(result,old,len-cut);result[len-cut]=0;
    strcat(result,before);strcat(result,s);strcat(result,after);
    bool ok=setMessage(a,result);free(result);return ok;
}
static const char *messageSeparator(json_t *a){
    const char *s=str(a,"message");size_t n=strlen(s);
    return n&&!strchr(" \t\r\n",s[n-1])?" ":"";
}
static const char *insertCwd(json_t *a){
    if(IS(a,"new")&&NUM(a,"checkout")==2&&*str(a,"worktreePath"))return str(a,"worktreePath");
    if(*str(a,"cwd"))return str(a,"cwd");
    if(!IS(a,"new"))return "";
    for(int i=0;i<nproj;i++)if(!strcmp(projs[i].id,str(a,"projectId"))&&projs[i].root)return json_string_value(projs[i].root);
    return "";
}
static const char *draftInstance(json_t *a){
    json_t *model=GET(a,"modelSelection");
    if(!model&&!strcmp(str(a,"threadId"),thread))model=GET(conversationInfo,"modelSelection");
    if(!model&&!IS(a,"new"))model=GET(GET(mobileById,str(a,"threadId")),"modelSelection");
    if(!model&&IS(a,"new")){
        size_t i;json_t *proj;
        EACH(mobileProjects,i,proj)if(!strcmp(str(proj,"id"),str(a,"projectId")))model=GET(proj,"defaultModelSelection");
    }
    return str(model,"instanceId");
}
static char *markdownFile(const char *path){
    const char *base=lastPart(path);size_t n=strlen(path);
    if(!n||!*base||n>3072||strpbrk(path,"\r\n"))return NULL;
    char *out=malloc(n*9+16);if(!out)return NULL;
    char *dst=out;*dst++='[';
    for(const char *p=base;*p;p++){
        if(*p=='['||*p==']'){memcpy(dst,*p=='['?"&#91;":"&#93;",5);dst+=5;}
        else{if(strchr("\\*_\x60~",*p))*dst++='\\';*dst++=*p;}
    }
    *dst++=']';*dst++='(';
    if(!strchr(path,'/')||strchr(path,':')){*dst++='.';*dst++='/';}
    for(const char *p=path;*p;p++){
        unsigned char c=(unsigned char)*p;
        if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||strchr("-_.!~*';,/=:@+$",c))*dst++=c;
        else{static const char hex[]="0123456789ABCDEF";*dst++='%';*dst++=hex[c>>4];*dst++=hex[c&15];}
    }
    *dst++=')';*dst=0;return out;
}
static bool decodePart(char *dst,size_t cap,const char *s,size_t n,bool query){
    size_t i=0,j=0;
    while(i<n&&j+1<cap){
        char ch=s[i++];
        if(ch=='%'){
            if(i+1>=n||hexDigit(s[i])<0||hexDigit(s[i+1])<0)return false;
            ch=(char)(hexDigit(s[i])*16+hexDigit(s[i+1]));i+=2;
        }else if(ch=='+'&&query)ch=' ';
        if(!ch)return false;
        dst[j++]=ch;
    }
    dst[j]=0;return i==n;
}
static bool linkedPrompt(const char *link,char *out,size_t cap){
    const char *q=strchr(link,'?');
    if(!q||(!strstr(link,"://")&&link[0]!='/'))return false;
    for(q++;*q&&*q!='#';){
        size_t n=strcspn(q,"&#");
        if(n>7&&!strncmp(q,"prompt=",7)){
            if(!decodePart(out,cap,q+7,n-7,true)||!auNonblank(out))return false;
            for(char *s=out;*s;){
                size_t bytes;unsigned c=utf8Read(s,(size_t)-1,&bytes);
                if(c==0xfffd||(c<32&&c!='\n'&&c!='\t'&&c!='\r')||(c>=127&&c<=159)||
                   c==0xad||c==0x61c||(c>=0x200b&&c<=0x200f)||(c>=0x202a&&c<=0x202e)||
                   (c>=0x2060&&c<=0x206f)||c==0xfeff||(c>=0xe0000&&c<=0xe007f))return false;
                s+=bytes;
            }
            return true;
        }
        q+=n;if(*q=='&')q++;
    }
    return false;
}
static void importPrompt(const char *source){
    char content[2049];
    if(!linkedPrompt(source,content,sizeof content)){strcpy(status,"Missing or unsafe prompt text");return;}
    showPage(INSERT_IMPORT,json_pack("{s:s}","prompt",content));
}
static int composerTrigger(const char *s,const char **query,int *cut){
    const char *end=s+strlen(s),*start=end;
    while(start>s&&!strchr(" \n\t\r",start[-1]))start--;
    if(end-start>256)return 0;
    *cut=(int)(end-start);*query=start;
    if(*start=='$'){*query=start+1;return INS_SKILL;}
    if(*start=='@'){*query=start+1;return INS_PATH;}
    if(!strncmp(start,"model:",6)){*query=start+6;return INS_MODEL;}
    if(!strncmp(start,"/skill:",7)){*query=start+7;return INS_SKILL;}
    if(start==s&&*start=='/'&&!strchr(start+1,'/')){*query=start+1;return INS_COMMAND;}
    return 0;
}
static void fetchSuggestions(Page *p){
    const char *cwd=insertCwd(activeDraft()),*inst=draftInstance(activeDraft());
    json_t *args;
    if(p->mode==INS_PATH){
        const char *q=str(p->local,"query");
        if(!*cwd){strcpy(p->error,"Open a checkout to search files");renderPage();return;}
        if(!*q)loadPage("projects.listEntries",json_pack("{s:s}","cwd",cwd));
        else loadPage("projects.searchEntries",json_pack("{s:s,s:s,s:i}","cwd",cwd,"query",q,"limit",120));
    }else if(*inst&&*cwd&&p->mode!=INS_MODEL){
        args=json_pack("{s:s,s:s,s:b,s:b,s:b,s:b}","cwd",cwd,"instanceId",inst,
              "workspaceSnapshotsOnDemand",1,"providerCatalogsOnDemand",1,"machineCatalog",1,"usageLimitsCommand",1);
        loadPage("server.refreshProviders",args);
    }else loadPage("server.getConfig",NULL);
}
static void suggest(int mode,const char *query,int cut){
    if(!activeDraft())return;
    json_t *state=json_pack("{s:s,s:i}","query",query,"cut",cut);
    int was=depth;showPage(INSERT_LIST,NULL);
    if(was==depth){json_decref(state);return;}
    Page *p=currentPage();p->mode=mode;json_decref(p->local);p->local=state;
    fetchSuggestions(p);
}
static void completeMessage(json_t *draft){
    const char *query;int cut;int mode=composerTrigger(str(draft,"message"),&query,&cut);
    if(mode)suggest(mode,query,cut);
}
/* On the quick Send/Start keyboard only intercept explicit incomplete
   references. A complete slash command keeps its usual direct delivery. */
static bool quickCompletion(int projectIndex){
    const char *query;int cut;int mode=composerTrigger(entry,&query,&cut);
    bool completing=mode&&(mode!=INS_COMMAND||!*query);
    if(!completing&&!prefs.review&&(projectIndex>=0||prefs.delivery<2))return false;
    if(projectIndex<0)replyOptions();
    else{
        Proj *pr=&projs[projectIndex];
        json_t *a=json_pack("{s:s,s:s}","projectId",pr->id,"title",pr->title);
        if(pr->root)json_object_set(a,"cwd",pr->root);
        startComposer(a,true);json_decref(a);
    }
    json_t *draft=activeDraft();if(!draft)return true;
    if(insertInto(draft,0,messageSeparator(draft),entry,"")&&completing)completeMessage(draft);
    else renderPage();
    return true;
}
static const char *insTitle(int mode){
    return mode==INS_SKILL?"Skills":mode==INS_COMMAND?"Commands":mode==INS_MODEL?"Model mentions":"File references";
}
static void suggestItem(Page *p,json_t *list,json_t *seen,json_t *v,int kind,const char *instance){
    const char *name=str(v,"name"),*info=orText(str(v,"shortDescription"),str(v,"description")),*q=str(p->local,"query");
    if(kind==INS_SKILL&&(!IS(v,"enabled")||json_is_false(GET(v,"userInvocable"))))return;
    if(kind==INS_PATH)name=str(v,"path");
    if(kind==INS_MODEL){name=orText(str(v,"slug"),str(v,"id"));info=str(v,"name");}
    if(!*name||(kind==INS_MODEL&&!*instance)||strlen(name)>1900)return;
    const char *label=orText(str(v,"displayName"),name);
    int score=!*q||!strncasecmp(name,q,strlen(q))?0:strcasestr(name,q)||strcasestr(label,q)?1:
       strcasestr(info,q)||strcasestr(instance,q)?2:3;
    if(score>2)return;
    char token[2300];char *path=NULL;
    if(kind==INS_PATH){path=markdownFile(name);if(!path)return;}
    else if(kind==INS_MODEL){
        if(snprintf(token,sizeof token,"model:%s/%s",instance,name)>=(int)sizeof token)return;
    }else snprintf(token,sizeof token,"%s%s",kind==INS_SKILL?"$":*name=='/'?"":"/",name);
    const char *value=path?path:token;
    if(!GET(seen,value)){
        json_t *result=json_pack("{s:s,s:s,s:s,s:s,s:i}","text",value,"label",label,"info",info,
            "source",kind==INS_PATH?"File":instance,"score",score);
        json_array_append_new(list,result);json_object_set_new(seen,value,json_true());
    }
    free(path);
}
static void gatherInserts(Page *p){
    json_t *state=pageState(p),*list=json_array(),*seen=json_object(),*v,*provider,*snap;
    const char *id=draftInstance(activeDraft()),*cwd=insertCwd(activeDraft());size_t i,j,k;
    if(p->mode==INS_PATH){
        EACH(GET(p->data,"entries"),i,v)if(strcmp(str(v,"kind"),"directory"))suggestItem(p,list,seen,v,INS_PATH,"");
    }else{
        json_t *providers=GET(p->data,"providers");
        EACH(providers,i,provider){
            const char *instance=str(provider,"instanceId");
            if(p->mode!=INS_MODEL&&*id&&strcmp(id,instance))continue;
            json_t *sources[2]={NULL,provider};
            EACH(GET(provider,"workspaceSnapshots"),j,snap)if(!strcmp(str(snap,"cwd"),cwd)){sources[0]=snap;break;}
            for(int j=0;j<2;j++){
                if(!sources[j])continue;
                if(p->mode==INS_COMMAND)EACH(GET(sources[j],"slashCommands"),k,v)suggestItem(p,list,seen,v,INS_COMMAND,instance);
                if(p->mode==INS_SKILL||p->mode==INS_COMMAND)EACH(GET(sources[j],"skills"),k,v)suggestItem(p,list,seen,v,INS_SKILL,instance);
                if(p->mode==INS_MODEL)EACH(GET(sources[j],"models"),k,v)suggestItem(p,list,seen,v,INS_MODEL,instance);
            }
        }
    }
    json_decref(seen);
    json_t *ranked=json_array();for(int score=0;score<3;score++)EACH(list,i,v)if(NUM(v,"score")==score)json_array_append(ranked,v);
    json_decref(list);json_object_set_new(state,"results",ranked);
    if(p->data)json_object_set(state,"snapshot",p->data);
}
static void insertRows(Page *p){
    if(p->kind==INSERT_MENU){
        rowName(p,"Compose","");
        option(INS_SKILL,0,"Skills","$",NULL);option(INS_COMMAND,0,"Slash commands","/",NULL);
        option(INS_PATH,0,"File reference","@",NULL);option(INS_MODEL,0,"Model mention","model:",NULL);
        action(INS_ADD,"Add a paragraph");action(INS_BREAK,"Line break");
        if(GET(p->args,"undo"))action(INS_UNDO,"Undo last edit");
        action(INS_PROMPT,"Paste prompt link");action(INS_SCAN,"Scan prompt QR");return;
    }
    if(p->kind==INSERT_IMPORT){
        rowName(p,"Check imported prompt","");action(W_BACK,"Cancel");action(INS_IMPORT,"Add text to draft");return;
    }
    rowName(p,insTitle(p->mode),"Search");
    if(p->data&&GET(p->local,"snapshot")!=p->data)gatherInserts(p);
    json_t *items=GET(p->local,"results"),*item;int count=(int)json_array_size(items);
    const char *query=str(p->local,"query");
    option(INS_QUERY,0,"Search",*query?query:"All",NULL);
    if(*query)action(INS_ALL,"Clear search");
    if(p->index>0)option(INS_MORE,-1,"Previous page",NULL,NULL);
    for(int i=p->index;i<count&&i<p->index+50;i++){
        item=json_array_get(items,i);
        option(INS_MATCH,i,str(item,"label"),str(item,"source"),str(item,"info"));
    }
    if(p->index+50<count)option(INS_MORE,1,"More results",NULL,NULL);
}
static void insertText(Page *p){
    if(p->kind==INSERT_IMPORT){
        note("Check before adding",EMPHASIS);note("Only the visible prompt is imported. This draft keeps its target and permissions.",FADED);
        gap();note(str(p->args,"prompt"),PLAIN);return;
    }
    if(p->kind==INSERT_MENU){
        note("Write a message",EMPHASIS);gap();
        note("End a draft with $skill, /command, @file or model: to search when the keyboard closes.",PLAIN);
        gap();note(str(p->args,"message"),FADED);return;
    }
    Option *o=selectedOption();json_t *list=GET(p->local,"results");
    if(o&&o->code==INS_MATCH){
        json_t *v=json_array_get(list,o->arg);
        note(str(v,"label"),EMPHASIS);note(str(v,"source"),FADED);gap();note(str(v,"info"),PLAIN);
        gap();note(str(v,"text"),ADDED);
    }else{
        int count=(int)json_array_size(list);countPair("Matches",count);gap();
        note(count?"Select a suggestion to insert it in the draft. X changes your search.":"Try a different search or check the provider on this machine.",FADED);
    }
}
static void finishInsert(void){
    while(depth&&insertPage(currentPage()->kind))popPage();
    if(!depth)return;
    sel=0;listY=0;currentPage()->scroll=0;renderPage();
}
static void insertPick(Page *p,int code,int arg){
    json_t *a=activeDraft();if(!a)return;
    if(code>=INS_SKILL&&code<=INS_MODEL){suggest(code,"",0);return;}
    if(code==W_BACK){previousPage();return;}
    if(code==INS_QUERY||code==-1||code==INS_ALL){
        if(code!=INS_ALL&&!keyboard("Search",str(p->local,"query")))return;
        if(code!=INS_ALL&&strlen(entry)>256){strcpy(status,"Shorten the search");return;}
        putString(p->local,"query",code==INS_ALL?"":entry);p->index=0;sel=listY=0;
        if(p->mode==INS_PATH){json_decref(p->data);p->data=NULL;json_object_del(p->local,"results");
            json_object_del(p->local,"snapshot");fetchSuggestions(p);}
        else gatherInserts(p);
        return;
    }
    if(code==INS_MORE){p->index=maxInt(0,p->index+50*arg);sel=listY=0;return;}
    if(code==INS_MATCH){
        json_t *v=json_array_get(GET(p->local,"results"),arg);int cut=NUM(p->local,"cut");
        if(*str(v,"text")&&insertInto(a,cut,cut?"":messageSeparator(a),str(v,"text")," "))finishInsert();
    }else if(code==INS_UNDO){
        if(GET(a,"undo"))json_object_set(a,"message",GET(a,"undo"));
        json_object_del(a,"undo");finishInsert();
    }else if(code==INS_ADD||code==INS_BREAK){
        if(code==INS_ADD&&!typeMessage("New paragraph","","Done"))return;
        if(insertInto(a,0,*str(a,"message")&&code==INS_ADD?"\n\n":"",code==INS_ADD?entry:"\n",""))finishInsert();
    }else if(code==INS_PROMPT||code==INS_SCAN){
        if(code==INS_PROMPT){if(!keyboard("T3 prompt link",""))return;}
#ifdef T3DS_SIM
        else strcpy(entry,"https://demo.invalid/new?prompt=Check+the+search+results.");
#else
        else if(!scanPairingQr(entry,sizeof entry))return;
#endif
        importPrompt(entry);memset(entry,0,sizeof entry);
    }else if(code==INS_IMPORT&&insertInto(a,0,*str(a,"message")?"\n":"",str(p->args,"prompt"),""))finishInsert();
}
