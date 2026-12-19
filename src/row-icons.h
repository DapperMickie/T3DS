/* Action numbers are local to the page that created the menu. In particular
   project and machine actions overlap, so never select by action alone. */
static int rowIcon(int page,int code){
    switch(page){
    case CONTEXT:case WORK_AREA:case ORGANIZE:case PROJECT_ACTIONS:case PROJECT_OPTIONS:case PROJECT_ADD:case NEW_PROJECT_PATH:
    case FILES:case FILE_TEXT:case FILE_SEARCH:case HISTORY:case ARCHIVE:
        switch(code){
        case W_SEND:case W_OPEN:return IC_MESSAGE;
        case W_STOP:return IC_PLAYER_STOP_FILLED;
        case W_FIND:case W_FILE_SEARCH:return IC_SEARCH;
        case W_NEW:case W_NEW_OPTIONS:return IC_MESSAGE_PLUS;
        case W_ORGANIZE:case W_SETTINGS:case W_PROJECT_SETTINGS:return IC_SETTINGS;
        case W_RENAME:case W_EDIT:return IC_PENCIL;
        case W_DICTATE:return IC_MICROPHONE;
        case W_FILES:case W_AREA:return IC_FOLDER;
        case W_ENTRY:return IC_FOLDER_OPEN;
        case W_READ:case W_CONTENT:return IC_FILE_TEXT;
        case W_HISTORY:case W_EARLIER:case W_HISTORY_MORE:return IC_CLOCK;
        case W_PLAN:return IC_LIST_NUMBERS;
        case W_PR:case W_NEW_PR:return IC_GIT_PULL_REQUEST;
        case W_ISSUES:return IC_CIRCLE_DOT;
        case W_QUEUE:return IC_LIST_NUMBERS;
        case W_ASK:return IC_EYE_OFF;
        case W_APPROVALS:return IC_SHIELD_QUESTION;
        case W_OPTIONS:return IC_ADJUSTMENTS_HORIZONTAL;
        case W_FORK:case W_BRANCH:return IC_GIT_BRANCH;
        case W_TERMINAL:return IC_TERMINAL2;
        case W_BROWSE:return IC_WORLD;
        case W_DIFF:return IC_FILE_DIFF;
        case W_ADD:return IC_FOLDER_PLUS;
        case W_SNOOZE:return IC_MOON;
        case W_SETTLE:case W_CHANGE:return IC_CIRCLE_CHECK;
        case W_PIN:return IC_PIN;
        case W_DEVICES:return IC_DEVICE_MOBILE;
        case W_ENV:return IC_SERVER;
        case W_TASKS:return IC_CALENDAR_CLOCK;
        case W_WORKFLOWS:return IC_SITEMAP;
        case W_ARCHIVE:case W_UNARCHIVE:return IC_ARCHIVE;
        case W_BACK:case W_PREV:return IC_ARROW_LEFT;
        case PJ_FOLDER:case PJ_PATH:return IC_FOLDER;
        case PJ_MANAGED:return IC_FOLDER_PLUS;
        case PJ_TITLE:return IC_PENCIL;
        case PJ_URL:return IC_LINK;
        case PJ_CLONE:return IC_COPY;
        case PJ_PULL:return IC_REFRESH;
        case PJ_REVIEW:return IC_CHECK;
        }
        break;
    case OPTIONS:case MODELS:case THREAD_OPTIONS:case THREAD_PICKER:case THREAD_QUESTIONS:case QUEUE_PAGE:case APPROVALS:
        switch(code){
        case TP_MODEL:case TP_PROVIDER:return IC_ROBOT;
        case TP_RUNTIME:return IC_LOCK;
        case TP_SETTING:case TP_INTERACTION:return IC_ADJUSTMENTS_HORIZONTAL;
        case TP_REFRESH:return IC_REFRESH;
        case TP_SEARCH:return IC_SEARCH;
        case TP_MESSAGE:return IC_MESSAGE;
        case TP_STEER:return IC_SEND;
        case TP_REQUEST:return IC_MESSAGE_CIRCLE_QUESTION;
        case TP_EDIT:case TP_CUSTOM:return IC_PENCIL;
        case TP_UP:return IC_ARROW_UP;
        case TP_DOWN:return IC_ARROW_DOWN;
        case TP_CANCEL:return IC_TRASH;
        case TP_SUBMIT:case TP_SAVE:return IC_CHECK;
        case W_PREV:return IC_ARROW_LEFT;
        case W_MORE:return IC_ARROW_RIGHT;
        }
        break;
    case BRANCHES:case CHANGES:case LOCAL_DIFF:case LOCAL_COMMIT:case LOCAL_REFS:case LOCAL_TREE:
        switch(code){
        case SC_FILE:case SC_RANGE:return IC_FILE_DIFF;
        case SC_COMMIT:case SC_LOG:case SC_SEND:case SC_BOTH:return IC_GIT_COMMIT;
        case SC_NEW:case SC_REF:case SC_REFS:case SC_FEATURE:return IC_GIT_BRANCH;
        case SC_WORKTREE:return IC_FOLDER_PLUS;
        case SC_SWITCH:return IC_ARROWS_LEFT_RIGHT;
        case SC_PULL:return IC_ARROW_DOWN;
        case SC_PUSH:return IC_ARROW_UP;
        case SC_REFRESH:return IC_REFRESH;
        case SC_FILTER:return IC_FILTER;
        case SC_ALL:return IC_LIST_NUMBERS;
        case SC_MESSAGE:return IC_PENCIL;
        case SC_BACK:case SC_PREV:return IC_ARROW_LEFT;
        case SC_NEXT:return IC_ARROW_RIGHT;
        }
        break;
    case PR_CREATE:case PR_PROJECT:case PR_BASE:case PR_ACTIONS:
        switch(code){
        case PC_PROJECT:return IC_FOLDER;
        case PC_CURRENT:case PC_TREE:case PC_TREES:return IC_GIT_BRANCH;
        case PC_LOG:return IC_GIT_COMMIT;
        case PC_REVIEW:return IC_GIT_PULL_REQUEST;
        }
        break;
    case WORKFLOWS:case SCHEDULES:case WORKFLOW_INFO:case TASK_INFO:case SCHEDULE_EDIT:case FLOW_QUESTION:
        switch(code){
        case AU_RUN:case AU_SUMMARY:return IC_SITEMAP;
        case AU_TASK:case AU_TIME:return IC_CALENDAR_CLOCK;
        case AU_ASK:return IC_MESSAGE_CIRCLE_QUESTION;
        case AU_REASON:case AU_PROMPT:case AU_TITLE:case AU_EDIT:return IC_PENCIL;
        case AU_RESUME:return IC_REFRESH;
        case AU_CANCEL:return IC_PLAYER_STOP_FILLED;
        case AU_ENABLE:return IC_ADJUSTMENTS_HORIZONTAL;
        case AU_SAVE:return IC_CHECK;
        }
        break;
    case ATTACHMENTS:case ATTACH_FILE:
        switch(code){
        case ATT_SD:return IC_FOLDER;
        case ATT_HOST:return IC_FILE_TEXT;
        case ATT_ADD:return IC_PAPERCLIP;
        case ATT_REMOVE:return IC_X;
        case ATT_REFRESH:return IC_REFRESH;
        case ATT_DONE:return page==ATTACHMENTS?IC_CHECK:IC_ARROW_LEFT;
        }
        break;
    case FILTERS:case ITEM:case DISCUSSION:case REVIEW:case NEW_ISSUE:case EDIT_ITEM:case PATCH:
        switch(code){
        case Q_QUERY:return IC_SEARCH;
        case Q_PROJECT:return IC_FOLDER;
        case Q_ACTIVITY:case Q_DISCUSS:case Q_THREAD:return IC_MESSAGE;
        case Q_CHECKS:case Q_CHECK:case Q_RESOLVE:case Q_APPLY:return IC_CIRCLE_CHECK;
        case Q_REACT:return IC_MOOD_PLUS;
        case Q_PATCH:case Q_DIFF_FILE:return IC_FILE_DIFF;
        case Q_EDIT:case Q_COMMENT:case Q_EDIT_COMMENT:case Q_REPLY:case Q_TITLE:case Q_REVIEW_LINE:return IC_PENCIL;
        case Q_REVIEW:return IC_MESSAGE_DOTS;
        case Q_DESCRIPTION:case Q_BODY:return IC_FILE_TEXT;
        case Q_LINK:return IC_LINK;
        case Q_LABELS:case Q_LABEL:return IC_TAG;
        case Q_ASSIGNEES:case Q_REVIEWERS:case Q_INVOLVE:case Q_AUTHOR:return IC_USERS;
        case Q_STATE:case Q_STATE_CHANGE:return IC_CIRCLE_DOT;
        case Q_COMMIT:return IC_GIT_COMMIT;
        case Q_MERGE:return IC_GIT_MERGE;
        case Q_VIEWED:return IC_EYE;
        case Q_WORK:return IC_MESSAGE_PLUS;
        case Q_CREATE:return IC_PLUS;
        case Q_SUBMIT:case Q_SEND:return IC_SEND;
        }
        break;
    case TERMINAL:case REMOTE_TERM:case PREVIEWS:case REMOTE_BROWSER:case DEVICES:case REMOTE_DEVICE:
        switch(code){
        case M_REFRESH:case M_RELOAD:return IC_REFRESH;
        case M_NEW:case M_SCAN:return IC_PLUS;
        case M_SESSION:return IC_TERMINAL2;
        case M_WRITE:case M_CONTROL:return IC_KEYBOARD;
        case M_CLOSE:case M_TAB_CLOSE:return IC_X;
        case M_DEVICE:return IC_DEVICE_MOBILE;
        case M_TAB:case M_URL:return IC_WORLD;
        case M_VIEW:return IC_EYE;
        case M_COPY:return IC_COPY;
        case M_CONNECT:case M_DISCONNECT:return IC_PLUG;
        }
        break;
    case NEW_DRAFT:case SEND_DRAFT:
        switch(code){
        case D_TEXT:case D_TITLE:return IC_EDIT;
        case D_VOICE:return IC_MICROPHONE;
        case D_ATTACH:return IC_PAPERCLIP;
        case D_MODEL:return IC_ROBOT;
        case D_RUNTIME:return IC_SHIELD_QUESTION;
        case D_INTERACTION:case D_MODE:return IC_ADJUSTMENTS_HORIZONTAL;
        case D_WORKSPACE:case D_PATH:return IC_FOLDER;
        case D_BRANCH:case D_BASE:return IC_GIT_BRANCH;
        case D_SEND:return IC_SEND;
        case D_DISCARD:return IC_TRASH;
        }
        break;
    case PAIR_ADD:case PAIR_CHECK:case CONNECTION_INFO:case PAIR_DROP:
        switch(code){
        case ENV_SCAN:return IC_QRCODE;
        case ENV_MANUAL:return IC_KEYBOARD;
        case ENV_ADDRESS:return IC_LINK;
        case ENV_NAME:return IC_PENCIL;
        case ENV_SWITCH:return IC_ARROWS_LEFT_RIGHT;
        case ENV_FORGET:return IC_TRASH;
        case ENV_BACK:return IC_ARROW_LEFT;
        }
        break;
    }
    return -1;
}
