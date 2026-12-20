/* This allowlist is intentionally scalar. Don't serialize the full server
   configuration back to the host or show credentials from arbitrary fields. */
typedef struct {int section;const char *key,*name,*values;} HostField;
enum { HS_RUNS, HS_ORG, HS_GIT, HS_ENV, HS_SERVICES };
static const char *const hostSections[]={"Threads & runs","Sidebar & sharing","Source control","Machine","Agents & services"};
static const HostField hostFields[]={
    {HS_RUNS,"responseStreamingMode","Stream replies","turn|paragraph"},
    {HS_RUNS,"defaultRuntimeMode","Run permissions","approval-required|auto-accept-edits|auto|full-access"},
    {HS_RUNS,"autoResumeLimitedThreads","Resume after limits",NULL},
    {HS_RUNS,"snoozeLimitedThreads","Snooze on limits",NULL},
    {HS_RUNS,"keepAwakeWhileAgentsWork","Keep host awake",NULL},
    {HS_RUNS,"continueThreadsAfterServerUpdate","Continue after updates",NULL},
    {HS_RUNS,"promptSuggestionsEnabled","Prompt suggestions",NULL},
    {HS_RUNS,"compactIdleThreads","Compact idle threads",NULL},
    {HS_ORG,"sidebarAutoSettleAfterDays","Auto-settle after","days"},
    {HS_ORG,"sidebarAutoSettleOnMerge","Settle on merge",NULL},
    {HS_ORG,"sidebarAutoSettleKeepPullRequests","Keep threads with PRs",NULL},
    {HS_ORG,"threadGroupsEnabled","Thread groups",NULL},
    {HS_ORG,"guestSharingEnabled","Guest sharing",NULL},
    {HS_ORG,"hideTaggedThreads","Hide tagged threads",NULL},
    {HS_GIT,"defaultThreadEnvMode","New thread checkout","default|local|worktree"},
    {HS_GIT,"newWorktreesStartFromOrigin","Start from origin",NULL},
    {HS_GIT,"worktreeSubmodules","Submodules","default|none|top-level|recursive"},
    {HS_GIT,"fastWorktreeCheckout","Fast checkout",NULL},
    {HS_GIT,"worktreesDirectory","Worktrees folder","text"},
    {HS_GIT,"ghqCloneLayout","Nested clone folders",NULL},
    {HS_GIT,"branchNamingMode","Branch names","static|semantic|custom"},
    {HS_GIT,"branchNamePrefix","Branch prefix","text"},
    {HS_GIT,"branchNameInstructions","Branch instructions","text"},
    {HS_GIT,"pullRequestMergeMethod","Merge method","default|merge|squash|rebase|fast-forward"},
    {HS_GIT,"removeAgentCreditsOnMerge","Remove agent credits",NULL},
    {HS_GIT,"reviewGuidesEnabled","Review guides",NULL},
    {HS_GIT,"reviewGuideInstructions","Review instructions","text"},
    {HS_ENV,"environmentName","Environment name","text"},
    {HS_ENV,"backgroundActivityProfile","Background activity","balanced|performance|battery-saver"},
    {HS_ENV,"addProjectBaseDirectory","Project base folder","text"},
    {HS_ENV,"threadTitleInstructions","Title instructions","text"},
    {HS_ENV,"enableProviderUpdateChecks","Provider update checks",NULL},
    {HS_SERVICES,"workflowsEnabled","Workflows",NULL},
    {HS_SERVICES,"mcpGatewayEnabled","MCP gateway",NULL},
    {HS_SERVICES,"enableDeviceSupport","Device support",NULL},
    {HS_SERVICES,"enableAgentDeviceAccess","Agent device control",NULL},
    {HS_SERVICES,"enableAgentBrowserAccess","Agent browser control",NULL}
};
static const char *hostValue(json_t *v){
    if(json_is_boolean(v))return onOff(json_is_true(v));
    if(json_is_integer(v)){static char value[24];snprintf(value,sizeof value,"%d days",(int)json_integer_value(v));return value;}
    return orText(json_string_value(v),"Default");
}
static json_t *hostData(void){
    Page *p=parentKind(HOST_GENERAL);return p?p->data:NULL;
}
static void hostRows(Page *p){
    if(p->kind==HOST_GENERAL){
        rowName(p,"Host settings","");
        if(p->data)for(int i=0;i<5;i++)option(AC_SECTION,i,hostSections[i],NULL,NULL);
    }else if(p->kind==HOST_CATEGORY){
        int section=NUM(p->args,"section");rowName(p,hostSections[section],"");
        for(size_t i=0;i<sizeof hostFields/sizeof *hostFields;i++){
            const HostField *f=&hostFields[i];json_t *v=GET(hostData(),f->key);
            if(f->section!=section||!v||(!f->values&&!json_is_boolean(v)))continue;
            option(AC_FIELD,(int)i,f->name,hostValue(v),NULL);
        }
        if(!optionCount)action(AC_BACK,"No supported settings");
    }else{
        const HostField *f=&hostFields[NUM(p->args,"field")];const char *opts=f->values;
        rowName(p,f->name,"");
        action(AC_BACK,"Cancel");
        if(!opts)action(AC_VALUE,IS(hostData(),f->key)?"Turn off":"Turn on");
        else if(!strcmp(opts,"text")||!strcmp(opts,"days")){
            action(AC_VALUE,!strcmp(opts,"days")?"Set days (1–90)":"Edit value");
            action(AC_RESET,!strcmp(opts,"days")?"Disable auto-settle":"Clear value");
        }else{
            int i=0;
            while(*opts){
                char value[32];size_t n=strcspn(opts,"|");
                copyn(value,sizeof value,opts,n);option(AC_VALUE,i++,value,NULL,NULL);
                opts+=n+!!opts[n];
            }
        }
    }
}
static void hostText(Page *p){
    Option *o=selectedOption();
    if(!o)return;
    if(p->kind==HOST_GENERAL)note(hostSections[o->arg],EMPHASIS);
    else if(p->kind==HOST_SETTING||o->code==AC_FIELD){
        const HostField *f=&hostFields[p->kind==HOST_SETTING?NUM(p->args,"field"):o->arg];
        note(f->name,EMPHASIS);gap();note(hostValue(GET(hostData(),f->key)),PLAIN);
    }
    gap();note(hostRight("settings:write")?"Changes apply on this machine for all clients. Review each change before saving.":
        "View only. Pair with Settings access to edit.",FADED);
}
static void hostPick(Page *p,int code,int arg){
    if(code==AC_SECTION){showPage(HOST_CATEGORY,json_pack("{s:i}","section",arg));return;}
    if(!hostRight("settings:write")){strcpy(status,"Requires settings:write");return;}
    if(code==AC_FIELD){showPage(HOST_SETTING,json_pack("{s:i}","field",arg));return;}
    const HostField *f=&hostFields[NUM(p->args,"field")];
    json_t *v=NULL,*old=GET(hostData(),f->key);
    if(!f->values)v=json_boolean(!json_is_true(old));
    else if(!strcmp(f->values,"text")){
        if(code==AC_RESET)v=json_string("");
        else{
            if(json_string_length(old)>512){strcpy(status,"Long setting. Edit on the host");return;}
            if(!keyboard(f->name,json_string_value(old)?json_string_value(old):""))return;
            v=json_string(entry);
        }
    }else if(!strcmp(f->values,"days")){
        if(code==AC_RESET)v=json_null();
        else{
            if(!keyboard("Days before settling (1 to 90)",""))return;
            int n=(int)strtol(entry,NULL,10);
            if(strlen(entry)>2||entry[strspn(entry,"0123456789")]||n<1||n>90){strcpy(status,"Enter 1 to 90 days");return;}
            v=json_integer(n);
        }
    }else{
        const char *choice=options[sel].label;v=!strcmp(choice,"default")?json_null():json_string(choice);
    }
    if(!v||json_equal(v,old)){json_decref(v);previousPage();return;}
    char summary[2304];snprintf(summary,sizeof summary,"%s\n\n%s",f->name,hostValue(v));
    json_t *data=json_pack("{s:{s:o}}","patch",f->key,v);
    confirmWrite("server.updateSettings",data,"Change host setting",hosts[current].name,summary,false);
}
