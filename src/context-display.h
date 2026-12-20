/* Give the selected action a clear target. The bottom screen stays free for
   the actual choices, with no tooltip covering the next row. */
static const char *actionDescription(int code,json_t *a){
    switch(code){
    case W_APPROVALS:return "Review a request, grant permission or answer a question from the agent.";
    case W_SETTINGS:return "Change the provider, model, permissions and interaction mode for this thread.";
    case W_QUEUE:return "Edit, reorder or remove messages waiting for the current turn to finish.";
    case W_AREA:return "See files, Git changes, terminal sessions, browser tabs and connected devices.";
    case W_SEND:return "Attach a file, dictate a reply, or choose whether to queue, steer or restart.";
    case W_READER:return "Read a message, view its attachments, open a published app or play it aloud.";
    case W_HUB:return "Set a goal, inspect agents and background work, start a side chat or move to a linked machine.";
    case W_CUSTOM_TIME:return "Choose a duration or enter the exact date and time to bring this conversation back.";
    case W_ARRANGE:return "Move this thread up or down, change its group, or add a tag.";
    case W_ORGANIZE:return "Rename, fork, pin, snooze or settle this thread.";
    case W_HISTORY:return "Read older replies without losing your place in the live conversation.";
    case W_PLAN:return "Follow the agent's steps and see what is still in progress.";
    case W_STOP:return "Review before interrupting work on the host. A stopped turn can leave partial changes.";
    case W_NEW_OPTIONS:return "Start with a model, permissions, a workspace and any files you want to send.";
    case W_NEW:return "Type your first message. Start uses the project defaults and asks for approval.";
    case W_FILES:return "Browse the checkout, search by name or text, and review line edits before saving.";
    case W_DIFF:return "Inspect changes line by line, choose files for a commit, then push or pull.";
    case W_BRANCH:return "Compare branches, switch checkouts or create a separate worktree.";
    case W_TERMINAL:return "See live output from this thread's shells. Review a command before sending it.";
    case W_BROWSE:return "Watch a tab or control it with the touchscreen. New tabs fit the 3DS display.";
    case W_DEVICES:return "Discover devices, connect one to the thread or watch its screen.";
    case W_PROJECT_SETTINGS:return "Rename, pin or archive this project and change automatic pulls.";
    case W_NEW_PR:return "Review the checkout, commits and any push before opening a pull request.";
    case W_PR:return "See pull requests for this project. Check the build or review a diff.";
    case W_ISSUES:return "Browse this project's issues and start work in a new thread.";
    case W_ADD:return "Open an existing folder on the host, create a project or clone a repository.";
    case W_FIND:return "Search projects and conversations, including older threads outside this page.";
    case W_ARCHIVE:return *str(a,"threadId")?"Move this thread out of the sidebar. You can restore it later.":
          "Browse threads that were put away and restore them to the sidebar.";
    case W_WORKFLOWS:return "Inspect workflow runs and respond when a run is waiting for input.";
    case W_TASKS:return "Review scheduled work, edit its timing and prompt, or pause a task.";
    case W_RENAME:return "Give this thread a new title on all your devices.";
    case W_FORK:return "Start a new thread from the latest stable point in this conversation.";
    case W_PIN:return IS(a,"pinned")?"Remove the pin and return to normal ordering.":"Keep this thread near the top of the list.";
    case W_SNOOZE:return IS(a,"snoozed")?"Return this thread to the active list now.":"Move this thread to Snoozed until the selected time.";
    case W_CHANGE:return IS(a,"settled")?"Bring this thread back to Active.":"Move this thread to Settled. The conversation remains available.";
    case W_ASK:return "Mark this conversation as unread on the connected machine.";
    default:return "Press A to continue. B returns to the previous screen.";
    }
}
static void drawContext(Page *p){
    json_t *a=p->args;Option *o=&options[sel];
    const char *pid=str(a,"projectId"),*name=*pid?projectName(pid):hosts[current].name;
    bool th=*str(a,"threadId")!=0,open=IS(a,"open");
    bool attention=th&&(open?pendingCount()>0:IS(a,"waiting"));
    const char *status=open?state:str(a,"status");
    const char *badge=attention?"Needs you":IS(a,"snoozed")?"Snoozed":
                      IS(a,"settled")?"Settled":th?statusLabel(status):*pid?"Project":"Environment";
    u16 col=statusColor(status,attention);
    heading(p->name);
    avatar(&top,15,51,26,name);text(&top,51,56,name,BODY,SOFT,211);
    rightText(&top,384,56,badge,BODY,col?col:MUTED,116);
    text(&top,15,85,str(a,"title"),LARGE,INK,370);
    char info[110];
    if(th){
        snprintf(info,sizeof info,"%s    /    %d items",*str(a,"model")?str(a,"model"):"Conversation",NUM(a,"items"));
        text(&top,15,112,info,BODY,MUTED,239);
        time_t updated=json_integer_value(GET(a,"updated"));
        if(updated>0){dateLabel(info,sizeof info,updated,"%b %d  %H:%M");rightText(&top,385,112,info,SMALL,MUTED,125);}
    }else text(&top,15,112,*str(a,"cwd")?str(a,"cwd"):"All projects on this machine",BODY,MUTED,370);
    box(&top,10,145,380,86,12,PANEL);
    text(&top,22,155,o->label,BODY,ACCENT,300);
    if(*o->value)rightText(&top,377,155,o->value,SMALL,SOFT,90);
    inspector.first=inspector.length=0;
    wrapLog(&inspector,actionDescription(o->code,a),PLAIN,354);
    for(int i=0;i<inspector.length&&i<3;i++)text(&top,22,177+i*16,inspector.text[i],BODY,SOFT,357);
}
