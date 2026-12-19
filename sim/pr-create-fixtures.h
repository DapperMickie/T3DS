/* Route both simResponse and the git progress stream through this first. */
static json_t *simPrCreateReply(const char *tag,json_t *args){
    if(!strcmp(tag,"vcs.refreshStatus")&&!strcmp(str(args,"cwd"),"/sample/cache"))
        return json_pack("{s:b,s:b,s:b,s:s,s:i,s:i,s:b,s:{s:[]}}","isRepo",1,"hasPrimaryRemote",1,
            "isDefaultRef",0,"refName","fix/cache","aheadCount",1,"behindCount",0,"hasWorkingTreeChanges",0,"workingTree","files");
    if(strcmp(tag,"git.runStackedAction")||strcmp(str(args,"action"),"create_pr"))return NULL;
    const char *head=!strcmp(str(args,"cwd"),"/sample/cache")?"fix/cache":"feature/sidebar";
    if(strcmp(head,str(args,"expectedBranch"))||!*str(args,"actionId")||!*str(args,"cwd"))
        return json_pack("{s:s,s:s}","kind","action_failed","actionId",str(args,"actionId"));
    return json_pack("{s:s,s:s,s:{s:s,s:{s:s},s:{s:s},s:{s:s},s:{s:s,s:s,s:s,s:s,s:i,s:s},s:{s:s,s:{s:s}}}}",
        "kind","action_finished","actionId",str(args,"actionId"),"result","action","create_pr",
        "branch","status","skipped_not_requested","commit","status","skipped_not_requested","push","status","pushed",
        "pr","status","created","headBranch",head,"baseBranch","main","title","Improve navigation","number",129,
        "url","https://example.invalid/studio/atlas/pull/129","toast","title","Pull request created","cta","kind","none");
}
