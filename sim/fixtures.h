/* Synthetic workspace for scripted controls and the interactive shell. */
static int simulatedWrites;
static json_t *lastWrite;
static const char *requestTitles[]={"🚀 Show weekly usage on mobile","Handle missing fonts on startup",":sparkles: New project picker",
    "Retry a dropped connection","Move shortcuts into settings","Preserve the active thread"};
static const char *issueTitles[]={"🐛 Restore position after refresh","Show remaining limits per account","🇳🇱 Support Dutch dictation",
    "Add offline project search","Improve contrast in the sidebar","Fix duplicate notifications"};
static json_t *sampleCard(int i,bool issue){
    int project=i%3;
    const char *repo[]={"studio/atlas","team/t3ds","studio/notes"};
    const char *names[]={"Atlas","T3DS","Field Notes"};
    const char *logins[]={"nina","alex","maya"};
    char pid[16],key[16],url[96];snprintf(pid,sizeof pid,"p%d",project);
    snprintf(key,sizeof key,"#%d",128-i);
    snprintf(url,sizeof url,"https://example.invalid/%s/%s/%d",repo[project],issue?"issues":"pull",128-i);
    json_t *v=json_pack("{s:s,s:s,s:s,s:s,s:s,s:s,s:{s:s},s:[{s:s}]}",
        "projectId",pid,"projectTitle",names[project],"title",issue?issueTitles[i]:requestTitles[i],
        "host","example.invalid","url",url,"updatedAt","2026-09-10T09:30:00Z","author","login",logins[project],
        "labels","name",i%2?"bug":"mobile");
    json_t *extras=issue?
        json_pack("{s:s,s:s,s:s,s:s,s:{s:s,s:s},s:i,s:[{s:s}]}","tracker","github","scope",repo[project],
            "key",key+1,"displayKey",key,"state","name",i==5?"Closed":"Open","category",i==5?"closed":"open",
            "commentCount",i+1,"assignees","login","maya"):
        json_pack("{s:s,s:i,s:s,s:s,s:s,s:s,s:s,s:i,s:i,s:b,s:s,s:s}","repository",repo[project],
            "number",128-i,"state",i==5?"merged":"open","headBranch",i?"fix/client":"feature/usage","baseBranch","main",
            "checksState",i==1?"failing":i==3?"pending":"passing","reviewDecision",i?"approved":"review-required",
            "additions",76-i,"deletions",18+i,"isDraft",i==2,"mergeability","mergeable","headSha","ca1ba256fc8c");
    assert(extras&&v);json_object_update(v,extras);json_decref(extras);return v;
}
static json_t *sampleReactions(void){
    return json_pack("[{s:s,s:i,s:b},{s:s,s:i,s:b},{s:s,s:i,s:b}]",
        "content","thumbs-up","count",4,"viewerHasReacted",1,
        "content","heart","count",2,"viewerHasReacted",0,
        "content","rocket","count",1,"viewerHasReacted",0);
}
static json_t *sampleDiscussion(void){
    json_t *v=json_pack("{s:[{s:s,s:s,s:{s:s},s:s,s:s},{s:s,s:{s:s},s:s,s:s}],s:[{s:s,s:s,s:i,s:[{s:{s:s},s:s}]}],s:[]}",
        "comments","id","a","kind","issue-comment","author","login","nina","createdAt","2026-09-10T08:15:00Z",
        "body","👩🏽‍💻 Can we keep the selection when a new message arrives?",
        "id","b","author","login","maya","createdAt","2026-09-10T08:32:00Z","body",":sparkles: Yes, including when changing tabs.",
        "reviewThreads","id","review-1","path","src/chart.c","line",12,"comments","author","login","alex",
        "body","How does this work when there are no buckets?","commits");
    json_object_set_new(v,"reactions",sampleReactions());
    json_object_set_new(json_array_get(GET(v,"comments"),0),"reactions",sampleReactions());
    return v;
}
static json_t *sampleChecks(void){
    return json_pack("{s:[{s:s,s:s,s:s,s:b},{s:s,s:s,s:s}]}","checks","name","Build for ARM","status","success",
        "description","Compiled without warnings.","required",1,"name","Smoke tests","status","success","description","All tests passed.");
}
static json_t *sampleListing(json_t *args,bool issue){
    json_t *rows=json_array(),*scopes=json_array();
    const char *filter=str(args,"state"),*q=str(args,"query");
    for(int i=0;i<6;i++){
        json_t *v=sampleCard(i,issue);
        if(issue&&i<3)json_array_append_new(scopes,json_pack("{s:s,s:s,s:s,s:s}","projectId",str(v,"projectId"),
                             "host",str(v,"host"),"scope",str(v,"scope"),"tracker","github"));
        if((!strcmp(filter,"all")||!strcmp(filter,issue?str(GET(v,"state"),"category"):str(v,"state")))&&
            (!*q||strcasestr(str(v,"title"),q))&&(!*str(args,"projectId")||!strcmp(str(v,"projectId"),str(args,"projectId")))&&
            (!strcmp(str(args,"involvement"),"all")||i%2==0))
            json_array_append(rows,v);
        json_decref(v);
    }
    return json_pack("{s:o,s:o,s:{},s:[]}","entries",rows,"scopes",scopes,"nextCursors","errors");
}
#include "account-fixtures.h"
#include "machine-fixtures.h"
#include "automation-fixtures.h"
static json_t *simFiles;
static int simFileWrites;
static json_t *simResponse(const char *tag,json_t *args){
    json_t *accounts=simAccountReply(tag,args);if(accounts)return accounts;
    if(!strcmp(tag,"server.getConfig")||!strcmp(tag,"server.refreshProviders")){
        const char *inst=str(args,"instanceId");if(!*inst)inst="codex";
        return simAccounts(json_pack("{s:[{s:s,s:s,s:s,s:b,s:[{s:s,s:s}],s:[{s:s,s:s}],s:[{s:s,s:s,s:s,s:b},{s:s,s:s,s:b},{s:s,s:b,s:b}]}]}",
            "providers","instanceId",inst,"driver","codex","displayName","Codex","enabled",1,
            "models","slug","gpt-5.5","name","GPT-5.5",
            "slashCommands","name","compact","description","Summarize this conversation and free up context.",
            "skills","name","code-review","displayName","Code review","description","Check a change for regressions and missing tests.", "enabled",1,
            "name","design","description","Review the layout and interaction.","enabled",1,
            "name","hidden","enabled",1,"userInvocable",0));
    }
    if(!strcmp(tag,"assets.createUrl"))return json_pack("{s:s}","relativeUrl","/api/assets/fixture-token/demo.png");
    if(!strcmp(tag,"mcpApps.toolInfo"))return json_pack("{s:b,s:b,s:s,s:{s:s,s:{s:s}}}","callable",1,"readOnly",1,"title","Load project summary","tool","description","Shows the current state of this sample project.","inputSchema","type","object");
    if(!strcmp(tag,"mcpApps.callTool"))return json_pack("{s:[{s:s,s:s}]}","content","type","text","text","All checks passed.");
    if(!strcmp(tag,"mcpApps.readResource"))return json_pack("{s:[{s:s,s:s}]}","contents","mimeType","text/html","text","<p>Preview</p>");
    json_t *r=simWorkReply(tag,args);
    if(!r)r=simMachineReply(tag,args);
    if(!r)r=simAutomationReply(tag,args);
    if(!r)r=simThreadReply(tag,args);
    if(!r)r=simSourceReply(tag,args);
    if(r)return r;
    bool issue=!strncmp(tag,"issues.",7);
    if(!strcmp(tag,"issues.list")||!strcmp(tag,"pullRequests.list"))return sampleListing(args,issue);
    if(!strcmp(tag,"issues.detail")||!strcmp(tag,"pullRequests.detail")){
        int n=128-(issue?atoi(str(args,"key")):(int)json_integer_value(GET(args,"number")));
        json_t *v=sampleCard(n>=0&&n<6?n:0,issue);
        json_t *caps=json_loads("{\"comment\":true,\"edit\":{\"changeRequest\":true},\"review\":{\"inlineComment\":true,\"reply\":true,\"resolve\":true},"
            "\"diff\":true,\"actions\":[\"ready\",\"draft\",\"merge\",\"close\"],\"mergeMethods\":[\"squash\",\"merge\"],\"labels\":true,"
            "\"assignees\":true,\"reactions\":true,\"viewedFiles\":\"host\"}",0,NULL);
        if(issue)json_object_set_new(caps,"edit",json_true());
        json_object_set_new(v,"capabilities",caps);
        json_object_set_new(v,"viewerPermissions",json_loads("{\"comment\":true,\"setState\":true,\"edit\":true,\"labels\":true,"
            "\"assignees\":true,\"resolve\":true,\"requestReviewers\":true,\"verdicts\":[\"comment\",\"approve\",\"request-changes\"],"
            "\"actions\":[\"ready\",\"draft\",\"merge\",\"close\"]}",0,NULL));
        json_object_set_new(v,"writable",json_true());
        json_object_set_new(v,"mergeCapabilities",json_pack("{s:b,s:b}","merge",1,"squash",1));
        json_object_set_new(v,"changedFiles",json_integer(2));
        json_object_set_new(v,"states",json_pack("[{s:s},{s:s}]","name","Open","name","Closed"));
        json_object_set_new(v,"body",json_string(issue?"After refreshing the list I lose my place. Keep the selected row visible, even when a new thread appears above it.":"The usage view now groups readings by day and keeps the selected model when switching between cost and tokens."));
        json_t *others=issue?sampleDiscussion():sampleChecks();json_object_update(v,others);json_decref(others);
        return v;
    }
    if(!strcmp(tag,"pullRequests.activity"))return sampleDiscussion();
    if(!strcmp(tag,"pullRequests.checks"))return sampleChecks();
    if(strstr(tag,".linkedThreads")||strstr(tag,"ArchivedShellSnapshot"))
        return json_pack("{s:[{s:s,s:s,s:s}]}","threads","id","t0","projectId","p0","title","Polish the mobile sidebar");
    if(strstr(tag,"Candidates"))return json_pack("{s:[{s:s,s:s,s:s,s:s}]}","candidates","id","1","kind","user","name","mobile","login","maya");
    if(!strcmp(tag,"issues.candidates"))return json_pack("{s:[{s:s},{s:s}],s:[{s:s,s:s}]}","labels","name","mobile","name","bug",
        "assignees","id","a","login","maya");
    if(!strcmp(tag,"projects.listEntries")||!strcmp(tag,"projects.searchEntries"))
        return json_pack("{s:[{s:s,s:s},{s:s,s:s}]}","entries","path",*str(args,"directoryPath")?"src/app.c":"src",
                         "kind",*str(args,"directoryPath")?"file":"directory","path","README.md","kind","file");
    if(!strcmp(tag,"projects.readFile")||!strcmp(tag,"projects.writeFile")){
        if(!simFiles)simFiles=json_loads("{\"README.md\":\"# Atlas\\n\\nA small project for testing a handheld interface.\\n\\nUse the D-pad and A to browse files.\",\"src/app.c\":\"int main(void){\\r\\n    return 0;\\r\\n}\\r\\n\"}",0,NULL);
        const char *path=str(args,"relativePath");
        if(!strcmp(tag,"projects.writeFile")){
            simFileWrites++;json_object_set(simFiles,path,GET(args,"contents"));
            return json_pack("{s:s}","relativePath",path);
        }
        return json_pack("{s:s,s:s,s:b,s:b}","relativePath",path,"contents",str(simFiles,path),
                        "exists",GET(simFiles,path)!=NULL,"truncated",0);
    }
    if(!strcmp(tag,"projects.searchContents"))return json_pack("{s:[{s:s,s:i,s:s}]}","matches","path","README.md",
        "lineNumber",1,"lineContent","# Atlas");
    if(!strcmp(tag,"issues.create"))return json_pack("{s:s}","key","128");
    json_decref(lastWrite);lastWrite=json_incref(args);simulatedWrites++;
    return json_object();
}
static json_t *document(const char *route,json_t *args){
    (void)args;
    if(!strcmp(route,"history"))return json_pack("{s:[{s:{s:s,s:s,s:s}}]}","items","item",
            "type","assistant_message","id","older","text","An earlier response is here.");
    return json_pack("{s:s}","patch","diff --git a/src/chart.c b/src/chart.c\n--- a/src/chart.c\n+++ b/src/chart.c\n"
        "@@ -11,2 +11,3 @@\n-    draw(days);\n+    if (days > 0)\n+        draw(days);\n }\n"
        "diff --git a/README.md b/README.md\n@@ -1 +1 @@\n-Weekly\n+Daily and weekly\n");
}
