/* Webhook tokens are intentionally absent from rows, diagnostics and the
   confirmation text. The user must explicitly reveal the endpoint. */
static void hookRows(Page *p){
    json_t *s=GET(p->args,"schedule"),*sig=GET(s,"signature"),*dedupe=GET(s,"dedupe"),*item;
    if(p->kind==TASK_HOOK){
        rowName(p,"Webhook settings","");
        char amount[32];
        snprintf(amount,sizeof amount,"%d min",NUM(s,"maxDeliveryAgeMinutes"));
        option(AU_MAX_AGE,0,"Delivery age",NUM(s,"maxDeliveryAgeMinutes")?amount:"Any",NULL);
        snprintf(amount,sizeof amount,"%d",(int)json_array_size(GET(s,"filters")));
        option(AU_FILTERS,0,"Request filters",amount,NULL);
        option(AU_REPLAY,0,"Ignore duplicates","Edit",orText(str(dedupe,"replayKey"),"Off"));
        option(AU_COALESCE,0,"Group events","Edit",orText(str(dedupe,"coalesceKey"),"Off"));
        if(*str(dedupe,"coalesceKey")){
            snprintf(amount,sizeof amount,"%d sec",NUM(dedupe,"coalesceWindowSeconds")?NUM(dedupe,"coalesceWindowSeconds"):120);
            option(AU_WINDOW,0,"Group for",amount,NULL);
        }
        option(AU_VERIFY,0,"Verify signature",onOff(json_is_object(sig)),NULL);
        if(json_is_object(sig)){
            option(AU_HEADER,0,"Header","Edit",str(sig,"header"));
            option(AU_ENCODING,0,"Encoding",str(sig,"encoding"),NULL);
            option(AU_PREFIX,0,"Prefix",orText(str(sig,"prefix"),"None"),NULL);
            option(AU_SECRET,0,"Signing secret",*str(sig,"secret")?"Replaced":IS(GET(p->args,"webhook"),"hasSecret")?"Stored":"Required",NULL);
        }
        action(AU_KEEP,"Done");
    }else if(p->kind==TASK_FILTERS){
        rowName(p,"Request filters","");size_t i;
        EACH(GET(s,"filters"),i,item)option(AU_FILTER,i,str(item,"path"),str(item,"op"),str(item,"value"));
        if(json_array_size(GET(s,"filters"))<16)option(AU_FILTER,-1,"Add condition","+",NULL);
        action(AU_KEEP,"Done");
    }else{
        json_t *f=p->args;int k=taskIndex(str(f,"op"),hookOps,5);
        rowName(p,"Filter event","");
        option(AU_PATH,0,"Field","Edit",str(f,"path"));
        option(AU_OP,0,"Condition",hookNames[k],NULL);
        if(k!=4)option(AU_COMPARE,0,k==3?"Values":"Value","Edit",str(f,"value"));
        action(AU_KEEP,"Apply condition");
        if(p->index>=0)action(AU_DROP,"Remove condition");
    }
}
static void hookText(Page *p){
    Option *o=selectedOption();if(!o)return;
    note(o->label,EMPHASIS);gap();
    switch(o->code){
    case AU_MAX_AGE:note("Ignore events held offline longer than this many minutes. Use 0 for no limit.",PLAIN);break;
    case AU_REPLAY:case AU_COALESCE:
        note("Choose a key such as {{body.id}} or {{headers.x-event}}. Enter - to clear it.",PLAIN);
        note(o->code==AU_REPLAY?"Repeated keys are skipped.":"Events with the same key can share one run.",FADED);break;
    case AU_WINDOW:note("Group matching events for 10 to 3600 seconds.",PLAIN);break;
    case AU_SECRET:case AU_VERIFY:case AU_PREFIX:case AU_ENCODING:case AU_HEADER:
        note("The host checks a signed request before running the prompt.",PLAIN);
        note("The secret stays out of previews. Disabling verification leaves the private URL as the only check. Use - for no prefix.",FADED);break;
    case AU_OP:case AU_PATH:case AU_COMPARE:case AU_FILTER:
        note("Use a request field like body.action, headers.x-event or query.source. Separate choices with commas for One of.",PLAIN);
        if(p->kind==TASK_FILTER){
            gap();pair("Field",str(p->args,"path"));pair("Condition",str(p->args,"op"));pair("Value",str(p->args,"value"));
        }
        break;
    default:note("Every condition must match. These changes apply when you save the task.",PLAIN);break;
    }
}
static json_t *hookValues(const char *text){
    json_t *a=json_array();const char *b=text;
    while(b){
        const char *comma=strchr(b,','),*end=comma?comma:b+strlen(b);
        while(b<end&&(*b==' '||*b=='\t'))b++;
        while(end>b&&(end[-1]==' '||end[-1]=='\t'))end--;
        if(b==end||json_array_append_new(a,json_stringn(b,end-b))){json_decref(a);return NULL;}
        b=comma?comma+1:NULL;
    }
    return a;
}
static void hookFilterPick(Page *p,int code,int step){
    json_t *f=p->args;int op=taskIndex(str(f,"op"),hookOps,5);
    if(code==AU_OP){putString(f,"op",hookOps[(op+5+step)%5]);return;}
    if(code==AU_PATH||code==AU_COMPARE){
        const char *key=code==AU_PATH?"path":"value";
        if(singleEntry(code==AU_PATH?"Field, e.g. body.action":op==3?"Comma-separated choices":"Match this value",str(f,key),512))
            putString(f,key,entry);
        return;
    }
    Page *list=parentKind(TASK_FILTERS);if(!list)return;
    json_t *items=GET(GET(list->args,"schedule"),"filters");
    if(code==AU_KEEP){
        const char *path=str(f,"path"),*val=str(f,"value");
        if((strncmp(path,"body.",5)&&strncmp(path,"headers.",8)&&strncmp(path,"query.",6)&&
            strcmp(path,"body")&&strcmp(path,"headers")&&strcmp(path,"query"))||strchr(path,' ')){
            strcpy(status,"Use body, headers or query as the root");return;
        }
        json_t *out=json_pack("{s:s,s:s}","path",path,"op",hookOps[op]);
        if(op==3){
            json_t *values=hookValues(val);
            if(!values){json_decref(out);strcpy(status,"Enter at least one choice");return;}
            json_object_set_new(out,"value",values);
        }else if(op!=4)putString(out,"value",val);
        if(p->index<0)json_array_append_new(items,out);else json_array_set_new(items,p->index,out);
        previousPage();
    }else if(code==AU_DROP&&p->index>=0){json_array_remove(items,p->index);previousPage();}
}
static void hookPick(Page *p,int code,int arg,int delta){
    int step=delta?delta:1;
    if(p->kind==TASK_FILTER){hookFilterPick(p,code,step);return;}
    json_t *s=GET(p->args,"schedule"),*sig=GET(s,"signature"),*dedupe=GET(s,"dedupe");
    switch(code){
    case AU_KEEP:previousPage();break;
    case AU_FILTERS:
        if(!GET(s,"filters"))json_object_set_new(s,"filters",json_array());
        showPage(TASK_FILTERS,json_incref(p->args));break;
    case AU_FILTER:{
        json_t *it=json_array_get(GET(s,"filters"),arg);
        json_t *f=it?json_copy(it):json_pack("{s:s,s:s,s:s}","path","body.action","op","equals","value","");
        if(json_is_array(GET(f,"value"))){
            char list[513]={0};size_t j;json_t *el;
            EACH(GET(f,"value"),j,el){
                if(!json_is_string(el)||strlen(list)+json_string_length(el)+2>=sizeof list){
                    json_decref(f);strcpy(status,"List too long to edit here");return;
                }
                if(j)strcat(list,", ");
                strcat(list,json_string_value(el));
            }
            putString(f,"value",list);
        }
        int old=depth;showPage(TASK_FILTER,f);
        if(depth>old){currentPage()->index=arg;renderPage();}break;
    }
    case AU_MAX_AGE:case AU_WINDOW:{
        bool age=code==AU_MAX_AGE;
        char value[24];snprintf(value,sizeof value,"%d",age?NUM(s,"maxDeliveryAgeMinutes"):
             NUM(dedupe,"coalesceWindowSeconds")?NUM(dedupe,"coalesceWindowSeconds"):120);
        if(!keyboard(age?"Maximum minutes, 0 to 1440":"Seconds, 10 to 3600",value))return;
        if(!*entry||strlen(entry)>4||strspn(entry,"0123456789")!=strlen(entry)||
           (age?atoi(entry)>1440:atoi(entry)<10||atoi(entry)>3600)){strcpy(status,"Choose a value within the range");return;}
        if(age)json_object_set_new(s,"maxDeliveryAgeMinutes",atoi(entry)?json_integer(atoi(entry)):json_null());
        else putInt(dedupe,"coalesceWindowSeconds",atoi(entry));
        break;
    }
    case AU_REPLAY:case AU_COALESCE:{
        const char *key=code==AU_REPLAY?"replayKey":"coalesceKey";
        if(!singleEntry("Event key such as {{body.id}}, - to clear",str(dedupe,key),512))break;
        if(!dedupe){dedupe=json_object();json_object_set_new(s,"dedupe",dedupe);}
        if(!strcmp(entry,"-")){
            json_object_del(dedupe,key);
            if(code==AU_COALESCE)json_object_del(dedupe,"coalesceWindowSeconds");
        }else if(strstr(entry,"{{")&&strstr(entry,"}}"))putString(dedupe,key,entry);
        else strcpy(status,"Use a request placeholder such as {{body.id}}");
        break;
    }
    case AU_VERIFY:
        json_object_set_new(s,"signature",json_is_object(sig)?json_null():
            json_pack("{s:s,s:s,s:s}","header","x-hub-signature-256","encoding","hex","prefix","sha256="));break;
    case AU_ENCODING:putString(sig,"encoding",!strcmp(str(sig,"encoding"),"hex")?"base64":"hex");break;
    case AU_HEADER:case AU_PREFIX:{
        const char *key=code==AU_HEADER?"header":"prefix";
        if(singleEntry(code==AU_HEADER?"Signature header":"Prefix or - for none",str(sig,key),256))
            putString(sig,key,code==AU_PREFIX&&!strcmp(entry,"-")?"":entry);
        break;
    }
    case AU_SECRET:
        if(privateInput("New signing secret"))putString(sig,"secret",entry);
        wipeBytes(entry,sizeof entry);break;
    }
}
