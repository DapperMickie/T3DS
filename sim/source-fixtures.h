/* Stateless offline examples. Every result is owned by the caller. */
#include "pr-create-fixtures.h"
static json_t *simSourceReply(const char *tag,json_t *args){
    json_t *create=simPrCreateReply(tag,args);if(create)return create;
    const char *cwd=str(args,"cwd");
    if(!strcmp(tag,"t3_thread_read"))
        return json_pack("{s:{s:s,s:s,s:n,s:s},s:[]}","thread","threadId",str(args,"threadId"),
                         "branch","feature/sidebar","worktreePath","status","idle","items");
    if(!strcmp(tag,"vcs.refreshStatus"))
        return json_pack("{s:b,s:b,s:b,s:s,s:i,s:i,s:b,s:{s:s,s:i,s:i,s:i,s:[{s:s,s:i,s:i},{s:s,s:i,s:i}]}}",
            "isRepo",1,"hasPrimaryRemote",1,"isDefaultRef",0,"refName","feature/sidebar","aheadCount",2,"behindCount",1,
            "hasWorkingTreeChanges",1,"workingTree","rootPath",cwd,"fileCount",2,"insertions",5,"deletions",1,
            "files","path","src/sidebar.ts","insertions",2,"deletions",1,"path","docs/navigation.md","insertions",3,"deletions",0);
    if(!strcmp(tag,"vcs.listRefs")){
        const char *names[]={"feature/sidebar","main","fix/cache","origin/release"};
        json_t *refs=json_array();
        for(int i=0;i<4;i++){
            if(*str(args,"query")&&!strcasestr(names[i],str(args,"query")))continue;
            json_array_append_new(refs,json_pack("{s:s,s:b,s:b,s:b,s:o}","name",names[i],"current",i==0,
                "isDefault",i==1,"isRemote",i==3,"worktreePath",i==0?json_string(cwd):i==2?json_string("/sample/cache"):json_null()));
        }
        int total=(int)json_array_size(refs);
        return json_pack("{s:b,s:b,s:o,s:n,s:i}","isRepo",1,"hasPrimaryRemote",1,"refs",refs,"nextCursor","totalCount",total);
    }
    if(!strcmp(tag,"review.getBranchCommits"))
        return json_pack("{s:[{s:s,s:s,s:s}],s:b}","commits","sha","c0ffee1234567890abcdef1234567890abcdef12",
                         "subject","Keep the active thread visible","committedAt","2026-09-10T12:00:00Z","truncated",0);
    if(!strcmp(tag,"review.getDiffPreview")){
        const char *kind=GET(args,"commitSha")?"commit":str(args,"sourceKind");
        bool docs=!strcmp(str(GET(args,"file"),"path"),"docs/navigation.md");
        const char *patch=docs?"--- /dev/null\n+++ b/docs/navigation.md\n@@ -0,0 +1,3 @@\n+# Navigation\n+Press A to open.\n+Press B to return.\n":
            "--- a/src/sidebar.ts\n+++ b/src/sidebar.ts\n@@ -1 +1,2 @@\n-scrollTo(0);\n+const row = selectedThread();\n+scrollTo(row);\n";
        return json_pack("{s:s,s:[{s:s,s:s,s:s,s:b,s:[{s:s,s:n,s:s,s:i,s:i}]}]}","cwd",cwd,"sources",
            "kind",kind,"title",GET(args,"commitSha")?"Keep the active thread visible":kind,
            "diff",GET(args,"file")?patch:"","truncated",0,"files","path",docs?"docs/navigation.md":"src/sidebar.ts",
            "previousPath","changeType",docs?"new":"change","additions",docs?3:2,"deletions",docs?0:1);
    }
    if(!strcmp(tag,"vcs.createWorktree"))
        return json_pack("{s:{s:s,s:s}}","worktree","path","/sample/new-checkout","refName",str(args,"newRefName"));
    if(!strcmp(tag,"vcs.createRef")||!strcmp(tag,"vcs.switchRef"))
        return json_pack("{s:s}","refName",str(args,"refName"));
    if(!strcmp(tag,"vcs.pull"))return json_pack("{s:s,s:s}","status","pulled","refName","feature/sidebar");
    if(!strcmp(tag,"git.runStackedAction")){
        bool push=!strcmp(str(args,"action"),"push");
        json_t *event=json_pack("{s:s,s:s,s:{s:{s:s},s:{s:s},s:{s:s},s:{s:s}}}","kind","action_finished",
            "actionId",str(args,"actionId"),"result","toast","title",push?"Branch pushed":"Changes committed",
            "commit","status",push?"skipped_not_requested":"created","push","status",!strcmp(str(args,"action"),"commit")?
            "skipped_not_requested":"pushed","branch","status","skipped_not_requested");
        if(json_is_true(GET(args,"featureBranch")))
            json_object_set_new(GET(event,"result"),"branch",json_pack("{s:s,s:s}","status","created","name","feature/navigation"));
        return event;
    }
    if(!strcmp(tag,"orchestration.dispatchCommand")&&!strcmp(str(args,"type"),"thread.metadata.update"))
        return json_pack("{s:i}","sequence",1);
    return NULL;
}
