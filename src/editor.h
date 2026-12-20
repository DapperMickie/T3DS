/* Line editing keeps byte ranges outside the selected line untouched.
   Never write a partial or out-of-workspace read back as the whole file. */
enum { E_OPEN=910,E_LINE,E_REPLACE,E_BEFORE,E_AFTER,E_REMOVE,E_BLANK,E_REVIEW,E_NEXT,E_PREV,E_JUMP,E_NEW,E_UNDO };
#define EDIT_BYTES 262144
static bool editableFile(json_t *file){
    json_t *body=GET(file,"contents");size_t n=json_string_length(body);
    return body&&json_is_string(body)&&!IS(file,"readOnly")&&!IS(file,"truncated")&&
        n<=EDIT_BYTES&&(!GET(file,"byteLength")||n==(size_t)NUM(file,"byteLength"))&&
        !strstr(json_string_value(body),"\xef\xbf\xbd")&&!strchr(json_string_value(body),'\x1b');
}
static bool editorScreen(int kind){return kind==FILE_EDITOR||kind==FILE_LINE;}
static void editorOpen(Page *p){
    if(!editableFile(p->data))return;
    json_t *d=json_pack("{s:O,s:O,s:[]}","original",GET(p->data,"contents"),"contents",GET(p->data,"contents"),"changes");
    if(!d)return;
    tpShow(FILE_EDITOR,0,json_incref(p->args),d);
}
static const char *lineStart(const char *text,int index){
    for(int i=0;i<index;i++){
        text=strchr(text,'\n');if(!text)return NULL;
        text++;
    }
    return text;
}
static size_t lineLength(const char *s){
    size_t n=strcspn(s,"\n");return n&&s[n-1]=='\r'?n-1:n;
}
static void editorRows(Page *p){
    Page *edit=parentKind(FILE_EDITOR);if(!edit||!edit->data)return;
    const char *body=str(edit->data,"contents"),*s=lineStart(body,p->index);
    if(p->kind==FILE_LINE){
        rowName(p,"Change line","");
        if(s&&lineLength(s)<=512)action(E_REPLACE,"Replace text");
        action(E_BEFORE,"Insert above");action(E_AFTER,"Insert below");
        action(E_BLANK,"Insert blank line");action(E_REMOVE,"Remove line");
        return;
    }
    bool prompt=IS(edit->args,"taskPrompt");
    rowName(p,prompt?"Edit prompt":"Edit file",prompt?"Apply":"Review");
    if(json_array_size(GET(edit->data,"changes"))){
        action(E_REVIEW,prompt?"Apply to draft":"Review changes");
        if(GET(edit->data,"undo"))action(E_UNDO,"Undo last change");
    }
    action(E_JUMP,"Go to line");
    if(p->index)action(E_PREV,"Previous lines");
    for(int i=0;s&&i<80;i++){
        char sample[128],n[16];copyn(sample,sizeof sample,s,lineLength(s));
        snprintf(n,sizeof n,"%d",p->index+i+1);
        option(E_LINE,p->index+i,sample[0]?sample:"(blank)",n,NULL);
        s=strchr(s,'\n');if(s)s++;
    }
    if(s)action(E_NEXT,"More lines");
}
static void editorText(Page *p){
    Page *edit=parentKind(FILE_EDITOR);if(!edit||!edit->data)return;
    note(str(edit->args,"relativePath"),EMPHASIS);
    int line=p->kind==FILE_LINE?p->index:optionCount&&options[sel].code==E_LINE?options[sel].arg:-1;
    json_t *changes=GET(edit->data,"changes");
    if(line<0){
        countPair("Unsaved changes",json_array_size(changes));
        note(IS(edit->args,"taskPrompt")?"A edits a line. X applies your edits to the task draft. B discards them.":
             "A edits a line. X reviews your changes before writing. B leaves the editor and discards unsaved changes.",FADED);
        return;
    }
    const char *s=lineStart(str(edit->data,"contents"),line>2?line-2:0);
    for(int i=line>2?line-2:0;s&&i<=line+3;i++){
        char prefix[24],sample[1200];snprintf(prefix,sizeof prefix,"%d   ",i+1);
        strcpy(sample,prefix);copyn(sample+strlen(prefix),sizeof sample-strlen(prefix),s,lineLength(s));
        note(sample,i==line?EMPHASIS:CODE_LINE);
        s=strchr(s,'\n');if(s)s++;
    }
    if(p->kind==FILE_LINE&&lineLength(lineStart(str(edit->data,"contents"),line))>512)
        note("This line is longer than the 3DS keyboard limit.",FADED);
}
static void editLine(Page *p,int code){
    Page *edit=parentKind(FILE_EDITOR);if(!edit)return;
    json_t *d=edit->data,*changes=GET(d,"changes");
    if(json_array_size(changes)>=32){strcpy(status,"Save the current changes first");return;}
    const char *body=str(d,"contents"),*s=lineStart(body,p->index);if(!s)return;
    size_t len=lineLength(s),m=strlen(body);
    const char *after=strchr(s,'\n');
    const char *eol=(after?(after>s&&after[-1]=='\r'):(strstr(body,"\r\n")!=NULL))?"\r\n":"\n";
    const char *begin=s,*end=s+len;
    char initial[513]={0};
    if(code==E_REPLACE){
        if(len>=sizeof initial)return;
        memcpy(initial,s,len);
    }
    const char *before="",*middle="",*suffix="";
    bool insert=code==E_AFTER||code==E_BEFORE||code==E_BLANK;
    if(code==E_REMOVE){
        if(len>1024){strcpy(status,"Line too long to review safely");return;}
        if(after)end=after+1;
        else if(begin>body){begin--;if(begin>body&&begin[-1]=='\r')begin--;}
    }else{
        if(code!=E_BLANK){
            if(!keyboard(code==E_REPLACE?"Replace line":"Insert line",initial))return;
            if(strpbrk(entry,"\r\n")){strcpy(status,"Enter one line at a time");return;}
            middle=entry;
        }
        if(code==E_AFTER){begin=end=s+len;before=eol;}
        if(code==E_BEFORE||code==E_BLANK){end=begin;suffix=eol;}
    }
    size_t size=m-(end-begin)+strlen(before)+strlen(middle)+strlen(suffix);
    if(size>EDIT_BYTES){strcpy(status,"File exceeds 256 KiB");return;}
    char *result=malloc(size+1);if(!result){strcpy(status,"Out of memory");return;}
    memcpy(result,body,begin-body);
    snprintf(result+(begin-body),size+1-(begin-body),"%s%s%s%s",before,middle,suffix,end);
    json_t *value=json_stringn(result,size);free(result);
    if(!value){strcpy(status,"Could not edit this line");return;}
    if(!json_equal(value,GET(d,"contents"))){
        json_t *change=json_pack("{s:i,s:s#,s:s,s:b,s:b}","line",p->index+1+(code==E_AFTER),
            "old",s,(int)(insert?0:len),"new",middle,"insert",insert,"remove",code==E_REMOVE);
        if(!change||json_array_append_new(changes,change)){json_decref(value);return;}
        json_object_set(d,"undo",GET(d,"contents"));
        json_object_set_new(d,"contents",value);
    }else json_decref(value);
    int chosen=p->index+(code==E_AFTER);
    if(!lineStart(str(d,"contents"),chosen)&&chosen>0)chosen--;
    edit->index=chosen/80*80;previousPage();
    for(int j=0;j<optionCount;j++)if(options[j].code==E_LINE&&options[j].arg==chosen)sel=j;
    ensureVisible();
}
static void flowReview(Page *p,const char *summary);
static void reviewFile(Page *p){
    json_t *changes=GET(p->data,"changes"),*change;size_t i;
    if(json_equal(GET(p->data,"original"),GET(p->data,"contents"))){strcpy(status,"No changes to save");return;}
    if(IS(p->args,"taskPrompt")){
        Page *task=parentKind(SCHEDULE_EDIT);if(!task)return;
        json_object_set(task->args,"prompt",GET(p->data,"contents"));previousPage();return;
    }
    size_t n=1;
    EACH(changes,i,change)n+=strlen(str(change,"old"))+strlen(str(change,"new"))+40;
    char *summary=calloc(n,1);if(!summary)return;
    EACH(changes,i,change){
        char line[32];snprintf(line,sizeof line,"Line %d\n",NUM(change,"line"));tpAppend(summary,n,line);
        if(!IS(change,"insert")){tpAppend(summary,n,"- ");tpAppend(summary,n,str(change,"old"));tpAppend(summary,n,"\n");}
        if(!IS(change,"remove")){tpAppend(summary,n,"+ ");tpAppend(summary,n,str(change,"new"));tpAppend(summary,n,"\n");}
    }
    if(parentKind(FLOW_DOCUMENT)){flowReview(p,summary);free(summary);return;}
    json_t *args=json_pack("{s:s,s:s,s:O}","cwd",str(p->args,"cwd"),"relativePath",str(p->args,"relativePath"),"contents",GET(p->data,"contents"));
    bool create=json_is_false(GET(parentKind(FILE_TEXT)->data,"exists"));
    confirmWrite("projects.writeFile",args,create?"Create file":"Save file",str(p->args,"relativePath"),summary,false);
    free(summary);
}
static void editorPick(Page *p,int code,int arg){
    if(p->kind==FILE_LINE){editLine(p,code);return;}
    if(code==-1||code==E_REVIEW){reviewFile(p);return;}
    if(code==E_UNDO){
        json_t *changes=GET(p->data,"changes");
        if(GET(p->data,"undo")){
            json_object_set(p->data,"contents",GET(p->data,"undo"));
            json_object_del(p->data,"undo");json_array_remove(changes,json_array_size(changes)-1);
            if(!lineStart(str(p->data,"contents"),p->index))p->index=0;
        }
    }else if(code==E_LINE){
        int was=depth;showPage(FILE_LINE,NULL);
        if(depth>was){currentPage()->index=arg;renderPage();}
        return;
    }else if(code==E_JUMP){
        if(!keyboard("Go to line",""))return;
        int n=(int)strtol(entry,NULL,10);
        if(n<1||n>EDIT_BYTES+1||!lineStart(str(p->data,"contents"),n-1)){strcpy(status,"Choose a line in this file");return;}
        p->index=(n-1)/80*80;renderPage();
        for(int j=0;j<optionCount;j++)if(options[j].code==E_LINE&&options[j].arg==n-1)sel=j;
        return;
    }else p->index+=code==E_NEXT?80:-80;
    p->scroll=sel=listY=0;
}
/* T3 exposes plain reads and writes. Compare the current file after the user
   confirms. This narrows the race, but cannot provide server-side atomic CAS. */
static void confirmFile(Page *p){
    json_t *args=json_pack("{s:s,s:s,s:b}","cwd",str(p->args,"cwd"),"relativePath",str(p->args,"relativePath"),"allowMissing",1);
    p->mode=2;request("projects.readFile",args,false);renderPage();
}
static void checkFile(Page *p,const Remote *r){
    Page *source=parentKind(FILE_TEXT);
    if(!source||r->error[0]||!editableFile(r->value)||
       json_is_false(GET(source->data,"exists"))!=json_is_false(GET(r->value,"exists"))||
       !json_equal(GET(source->data,"contents"),GET(r->value,"contents"))){
        p->mode=1;sel=0;
        COPY(p->error,r->error[0]?"Could not verify the file. Nothing saved.":"File changed on the host. Nothing saved.");
    }else{
        p->mode=3;request("projects.writeFile",json_incref(p->args),true);
    }
    renderPage();
}
static void editorSaved(void){
    Page *file=parentKind(FILE_TEXT);if(!file)return;
    while(currentPage()!=file)popPage();
    sel=listY=file->scroll=0;reloadPage();strcpy(status,"File saved");
}
