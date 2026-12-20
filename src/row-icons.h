/* Action numbers are local to the page that created the menu. In particular
   project and machine actions overlap, so never select by action alone. */
static int rowIcon(int page,int code){
    switch(page){
    case CONTEXT:case WORK_AREA:case ORGANIZE:case PROJECT_ACTIONS:case PROJECT_OPTIONS:case PROJECT_ADD:case NEW_PROJECT_PATH:
    case FILES:case FILE_TEXT:case FILE_SEARCH:case HISTORY:case ARCHIVE:
        switch(code){
        case W_SEND:case W_OPEN:return IC_MESSAGE;
        case W_HUB:return IC_BOLT;
        case W_READER:return IC_FILE_TEXT;
        case W_CUSTOM_TIME:return IC_ALARM;
        case W_ARRANGE:return IC_LAYOUT_SIDEBAR;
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
    case TASK_TRIGGER:case TASK_TARGET:case TASK_PROJECT:case TASK_THREADS:case TASK_HOOK:case TASK_FILTERS:
    case TASK_FILTER:case TASK_DELIVERIES:case TASK_DELIVERY:case FLOW_FILES:case FLOW_DOCUMENT:
        switch(code){
        case AU_RUN:case AU_SUMMARY:return IC_SITEMAP;
        case AU_TASK:case AU_TIME:return IC_CALENDAR_CLOCK;
        case AU_ASK:return IC_MESSAGE_CIRCLE_QUESTION;
        case AU_REASON:case AU_PROMPT:case AU_TITLE:case AU_EDIT:return IC_PENCIL;
        case AU_RESUME:return IC_REFRESH;
        case AU_CANCEL:return IC_PLAYER_STOP_FILLED;
        case AU_ENABLE:case AU_ACTIVE:case AU_INTERACT:case AU_MODE:case AU_OP:return IC_ADJUSTMENTS_HORIZONTAL;
        case AU_FILES:case AU_DOCUMENT:case AU_CONTENT:return IC_FILE_TEXT;
        case AU_NEW:case AU_DEFINITION_NEW:return IC_PLUS;
        case AU_PROMPT_LINES:case AU_DEFINITION_EDIT:case AU_COMPARE:case AU_HEADER:case AU_PREFIX:case AU_PATH:return IC_EDIT;
        case AU_TRIGGER:case AU_SET_TRIGGER:case AU_DAY:case AU_WINDOW:case AU_MAX_AGE:return IC_CLOCK;
        case AU_TARGET:case AU_DEST:case AU_PROJECT:case AU_SPACE:return IC_FOLDER;
        case AU_MODEL:return IC_ROBOT;
        case AU_PERMISSIONS:case AU_VERIFY:case AU_SECRET:return IC_LOCK;
        case AU_THREAD:case AU_BIND:case AU_GO_THREAD:return IC_MESSAGE;
        case AU_UNBIND:return IC_X;
        case AU_BASE:return IC_GIT_BRANCH;
        case AU_REMOTE:return IC_SERVER;
        case AU_HOOK:case AU_ROTATE:return IC_LINK;
        case AU_ADDRESS:return IC_QRCODE;
        case AU_FILTERS:case AU_FILTER:return IC_FILTER;
        case AU_DELIVERY:case AU_DELIVERIES:return IC_MAIL;
        case AU_CLONE:return IC_COPY;
        case AU_DELETE:case AU_DROP:case AU_DEFINITION_DELETE:return IC_TRASH;
        case AU_RUN_NOW:return IC_PLAYER_PLAY;
        case AU_SAVE:case AU_KEEP:case AU_DOCUMENT_REVIEW:return IC_CHECK;
        }
        break;
    case ATTACHMENTS:case ATTACH_FILE:
        switch(code){
        case ATT_SD:return IC_FOLDER;
        case ATT_CAMERA:return IC_CAMERA;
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
        case M_KEYS:return IC_KEYBOARD;
        case M_ROTATE:case M_SHAKE:return IC_ARROWS_LEFT_RIGHT;
        case M_ZOOM:case M_FIT:return IC_ARROWS_DIAGONAL2;
        case M_THEME:return IC_PALETTE;
        case M_OPEN_LINK:return IC_EXTERNAL_LINK;
        case M_FOLLOW:return IC_ARROW_DOWN;
        case M_CLEAR:return IC_TRASH;
        case M_CONNECT:case M_DISCONNECT:return IC_PLUG;
        }
        break;
    case NEW_DRAFT:case SEND_DRAFT:
        switch(code){
        case D_TEXT:case D_TITLE:return IC_EDIT;
        case D_VOICE:return IC_MICROPHONE;
        case D_ATTACH:return IC_PAPERCLIP;
        case D_MODEL:return IC_ROBOT;
        case D_ACTIVITY:return IC_BOLT;
        case D_INSERT:return IC_PLUS;
        case D_FRESH:return IC_REFRESH;
        case D_DEFAULT:return IC_ARROW_BACK_UP;
        case D_ORIGIN:return IC_SERVER;
        case W_READER:return IC_FILE_TEXT;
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
        case ENV_RIGHTS:return IC_LOCK;
        case ENV_SWITCH:return IC_ARROWS_LEFT_RIGHT;
        case ENV_FORGET:return IC_TRASH;
        case ENV_BACK:return IC_ARROW_LEFT;
        }
        break;
    case FILE_EDITOR:case FILE_LINE:
        switch(code){
        case E_LINE:return -1;
        case E_JUMP:return IC_SEARCH;
        case E_UNDO:return IC_ARROW_BACK_UP;
        case E_REMOVE:return IC_TRASH;
        case E_REVIEW:return IC_CHECK;
        case E_AFTER:case E_BEFORE:case E_BLANK:return IC_PLUS;
        case E_REPLACE:return IC_EDIT;
        }
        break;
    case WORK_HUB:case WORK_GOAL:case WORK_HANDOFF:case WORK_DESTINATION:case WORK_AGENT:case WORK_CHILD:
    case WORK_GUEST:case WORK_GUEST_MESSAGE:case WORK_ARRANGE:case WORK_SNOOZE:case WORK_SEND:
    case WORK_GROUP:case WORK_SHARE_LINK:
        switch(code){
        case WK_GOAL:return IC_TARGET;
        case WK_HANDOFF:return IC_ARROWS_LEFT_RIGHT;
        case WK_SIDE:return IC_MESSAGE_PLUS;
        case WK_PARENT:case WK_RETURN:return IC_ARROW_BACK_UP;
        case WK_AGENT:case WK_CHILD:return IC_ROBOT;
        case WK_BG:return IC_BOLT;
        case WK_GUEST:case WK_MEMBER:return IC_USERS;
        case WK_MOVE:case WK_MOVE_TOP:return IC_LAYOUT_SIDEBAR;
        case WK_PAUSE:return IC_PLAYER_PAUSE;
        case WK_RESUME:case WK_GO:return IC_PLAYER_PLAY;
        case WK_CLEAR:case WK_CLOSE:return IC_TRASH;
        case WK_EDIT:return IC_EDIT;
        case WK_OPEN:case WK_MSG:return IC_MESSAGE;
        case WK_STOP:return IC_PLAYER_STOP_FILLED;
        case WK_SEND:return IC_SEND;
        case WK_REVIEW:case WK_ADOPT:case WK_ACCEPT:return IC_CHECK;
        case WK_DEST:return IC_SERVER;
        case WK_CANCEL:case WK_DISMISS:case WK_UNGROUP:return IC_X;
        case WK_UP:return IC_ARROW_UP;
        case WK_DOWN:return IC_ARROW_DOWN;
        case WK_NEW_GROUP:return IC_FOLDER_PLUS;
        case WK_GROUP:case WK_ASSIGN:return IC_FOLDER;
        case WK_TAG:return IC_TAG;
        case WK_ADJUST:return IC_PLUS_MINUS;
        case WK_EXACT:case WK_AUTOCLOSE:return IC_CALENDAR_CLOCK;
        case WK_SHARE:return IC_SHARE;
        case WK_QR:return IC_QRCODE;
        case WK_REFRESH:return IC_REFRESH;
        case WK_FORWARD:return IC_ARROW_FORWARD_UP;
        }
        break;
    case INSERT_MENU:case INSERT_LIST:case INSERT_IMPORT:
        switch(code){
        case INS_SKILL:return IC_BRAIN;
        case INS_COMMAND:return IC_TERMINAL2;
        case INS_PATH:return IC_FILE_TEXT;
        case INS_MODEL:return IC_ROBOT;
        case INS_QUERY:case INS_ALL:return IC_SEARCH;
        case INS_UNDO:return IC_ARROW_BACK_UP;
        case INS_PROMPT:return IC_LINK;
        case INS_IMPORT:return IC_CLIPBOARD;
        case INS_SCAN:return IC_QRCODE;
        case INS_BREAK:return IC_CORNER_DOWN_LEFT;
        case INS_ADD:return IC_PLUS;
        case INS_REPLACE:return IC_EDIT;
        }
        break;
    case READER:case READ_ARTICLE:case READ_ASSET:case READ_APP:case READ_ACTION:case READ_SOURCE:
    case READ_OPTIONS:case READ_APP_INFO:case READ_APP_RESULT:case READ_CATALOG:case READ_VOICES:case READ_PROVIDER:case READ_SEND:
        switch(code){
        case RD_CATALOG:case RD_PROVIDER:case RD_PROVIDER_USE:return IC_SERVER;
        case RD_CODE:return IC_CODE;
        case RD_MODEL:case RD_USE:return IC_VOLUME;
        case RD_INSTALL:return IC_ARROW_DOWN;
        case RD_ABORT:case RD_REMOVE:return IC_TRASH;
        case RD_APPROVE:return IC_CHECK;
        case RD_PICK:case RD_ARTICLE:return IC_MESSAGE;
        case RD_FILE:case RD_APP_RESOURCE:return IC_FILE_TEXT;
        case RD_LINK:case RD_OPEN:return IC_EXTERNAL_LINK;
        case RD_APP:return IC_APPS;
        case RD_SPEAK:case RD_VOICE:return IC_VOLUME;
        case RD_PAUSE:return IC_PLAYER_PAUSE;
        case RD_REPLAY:return IC_PLAYER_PLAY;
        case RD_STOP:return IC_PLAYER_STOP_FILLED;
        case RD_OPTIONS:return IC_HEADPHONES;
        case RD_RATE:return IC_ADJUSTMENTS_HORIZONTAL;
        case RD_LANGUAGE:return IC_WORLD;
        case RD_SOURCE:return IC_CODE;
        case RD_VIEW:return IC_EYE;
        case RD_INFO:return IC_INFO_CIRCLE;
        case RD_TOOL:case RD_CALL:return IC_TOOL;
        case RD_ARG:return IC_EDIT;
        case RD_REFRESH:return IC_REFRESH;
        case RD_REPLY:return IC_ARROW_BACK_UP;
        case RD_COPY:return IC_COPY;
        case RD_LIST:return IC_LIST_NUMBERS;
        }
        break;
    case PREF_DEVICE:case PREF_NOTICES:case PREF_FEED:case PREF_STORAGE:
        switch(code){
        case CS_THEME:return IC_PALETTE;
        case CS_PREDICT:return IC_KEYBOARD;
        case CS_LINES:return IC_CORNER_DOWN_LEFT;
        case CS_REVIEW:return IC_SHIELD_QUESTION;
        case CS_DELIVERY:return IC_SEND;
        case CS_SPEECH:return IC_VOLUME;
        case CS_INBOX:case CS_NOTICE:return IC_MAIL;
        case CS_TOGGLE:case CS_TEST:return IC_BELL_RINGING;
        case CS_DATASHEET:return IC_DATABASE;
        case CS_CLEAR_LOCAL:case CS_CLEAR:case CS_CONFIRM_CLEAR:return IC_TRASH;
        case CS_BACK:return IC_ARROW_LEFT;
        case CS_ABOUT:return IC_INFO_CIRCLE;
        }
        break;
    case PREF_ACCOUNT:case HOST_PROVIDERS:case HOST_INSTANCE:case HOST_AUTH:case HOST_ACCESS:case HOST_CLIENT:
    case HOST_GENERAL:case HOST_CATEGORY:case HOST_SETTING:case HOST_GATEWAY:case HOST_SERVICE:case HOST_RESOURCES:
    case HOST_PERMISSIONS:case HOST_PROVIDER_ADD:case HOST_PROVIDER_EDIT:case HOST_PROVIDER_REMOVE:case HOST_MCP_LOGIN:
        switch(code){
        case AC_PROVIDERS:case AC_INSTANCE:return IC_ROBOT;
        case AC_PERMISSIONS:case AC_KEY:return IC_LOCK;
        case AC_ACCESS:return IC_USERS;
        case AC_SETTINGS:case AC_PROVIDER_EDIT:return IC_SETTINGS;
        case AC_GATEWAY:case AC_SERVICE:return IC_PLUG;
        case AC_RESOURCES:case AC_PROVIDER_USAGE:return IC_CHART_BAR;
        case AC_PROVIDER_ENABLE:case AC_SECTION:return IC_ADJUSTMENTS_HORIZONTAL;
        case AC_PROVIDER_NAME:return IC_PENCIL;
        case AC_PROVIDER_NEW:case AC_PROVIDER_ADD:return IC_PLUS;
        case AC_PROVIDER_REMOVE:case AC_FORGET:return IC_TRASH;
        case AC_REFRESH:return IC_REFRESH;
        case AC_LOGIN:case AC_AUTH:case AC_SESSION:return IC_USER_CIRCLE;
        case AC_LOGOUT:case AC_REVOKE:return IC_USER_X;
        case AC_QR:return IC_QRCODE;
        case AC_CALLBACK:case AC_MCP_START:return IC_LINK;
        case AC_DEVICE:return IC_DEVICE_MOBILE;
        case AC_INVITE:return IC_USER_PLUS;
        case AC_APPROVE:return IC_USER_CHECK;
        case AC_BACK:return IC_ARROW_LEFT;
        }
        break;
    }
    return -1;
}
