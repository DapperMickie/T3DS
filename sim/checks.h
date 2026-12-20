/* Script the same frame and HID path used by the desktop shell. */
static void expectVisible(void){
    assert(nrows>0&&sel>=0&&sel<nrows);
    int topY=rowTop(sel)-listY;
    assert(topY>=0&&topY+rowH(sel)<=listBottom()-LIST_TOP);
}
static void validate(void){
    assert(tab>=0&&tab<TAB_COUNT);
    assert(view>=PROJECTS&&view<=OVERLAY);
    assert(nrows>=0&&nrows<=(int)(sizeof rowv/sizeof *rowv));
    assert(!nrows||(sel>=0&&sel<nrows));
    assert(listY>=0&&listY<=maxListY());
    assert(chat.first>=0&&chat.first<=lastLine(&chat));
    assert(metric>=0&&metric<=LIMITS&&period>=0&&period<4);
    assert(bar==-1||(metric!=LIMITS&&bar>=0&&bar<usage.n));
    assert(selectedModel>=0&&selectedModel<=usage.count);
    assert(provider>=0&&provider<MAX_PROVIDERS&&(!quotas.count||provider<quotas.count));
    assert(!detail||(view==OVERLAY&&panel==CATALOG));
    draw();
    assert(!clipTop&&clipBottom==240);
}
static void testNavigation(void){
    assert(nproj==7&&nrows>=12&&tab==PROJECT_TAB);
    validate();
    press(KEY_DDOWN);assert(rowv[sel].kind==R_THREAD);
    press(KEY_A);assert(view==CHAT&&chat.length>CHAT_VIS&&ws&&received);
    for(int i=0;i<chat.length;i++)assert(!strstr(chat.text[i],"Hidden progress"));
    press(KEY_CPAD_LEFT);assert(!chat.first);
    json_t *socket=messages;
    press(KEY_R);assert(tab==STATUS_TAB&&view==CHAT&&total==12);
    press(KEY_DDOWN);assert(rowv[sel].kind==R_INBOX);
    press(KEY_DLEFT);assert(!sel&&tab==STATUS_TAB);
    press(KEY_DLEFT);assert(folded[0]);
    press(KEY_DRIGHT);assert(!folded[0]);
    press(KEY_SELECT);assert(view==OVERLAY&&panel==HOME);
    for(int i=0;i<CATALOG-MACHINES;i++)press(KEY_DDOWN);
    press(KEY_A);assert(panel==CATALOG&&toolCount==7);
    press(KEY_A);assert(detail&&inspector.length);
    press(KEY_CPAD_DOWN);press(KEY_B);assert(!detail);
    press(KEY_B);press(KEY_B);assert(tab==STATUS_TAB&&view==CHAT);
    assert(messages==socket&&!chat.first);
    press(KEY_L);assert(tab==PROJECT_TAB&&sel==1);
    press(KEY_CPAD_RIGHT);assert(chat.first==lastLine(&chat));
    touchTap(144,18);assert(usageOpen()&&chat.first==lastLine(&chat));
    assert(hasReport()&&metric==COST&&usage.n==7&&usage.count==4&&simSummaries==1);
    press(KEY_DRIGHT);assert(metric==TOKENS&&simSummaries==1);
    press(KEY_DDOWN);int model=selectedModel;assert(model>0);
    press(KEY_DLEFT);assert(metric==COST&&selectedModel==model);expectVisible();
    press(KEY_A);assert(bar==6);
    press(KEY_DLEFT);assert(bar==5);
    stylus(13,141,true);assert(bar==0);stylus(309,149,true);assert(bar==6);stylus(309,149,false);
    press(KEY_B);assert(bar==-1&&usageOpen());
    touchTap(41,98);assert(usage.n==24&&!period);
    press(KEY_X);assert(usage.n==7);
    press(KEY_X);assert(usage.n==30);
    press(KEY_X);assert(usage.n==90);
    press(KEY_A);press(KEY_DUP);assert(bar==0);press(KEY_DDOWN);assert(bar==89);
    press(KEY_A);assert(bar==-1);
    touchTap(267,61);assert(metric==LIMITS&&quotas.count==4&&quotas.accounts[0].count==2);
    assert(fabs(quotas.accounts[0].windows[0].used-27)<.001);
    press(KEY_X);assert(usedMode);
    press(KEY_DDOWN);press(KEY_DDOWN);assert(provider==2);
    press(KEY_A);assert(limitPage==1);press(KEY_Y);assert(limitPage==1&&provider==2);
    press(KEY_DDOWN);assert(quotas.accounts[provider].needsAccess&&limitPage==0);
    press(KEY_B);assert(tab==PROJECT_TAB&&view==CHAT&&messages==socket&&sel==1);
    assert(!strcmp(thread,"t0"));
    press(KEY_SELECT);press(KEY_SELECT);assert(messages==socket);
    press(KEY_DDOWN);COPY(typed,"Reply to the open thread");press(KEY_X);assert(simSent==1);
    assert(messages==socket&&strstr(chat.text[chat.length-1],"Reply to the open thread"));
    assert(!strcmp(thread,"t0"));
    touchTap(22,218);assert(stopArmed);
    now+=3300;tick();assert(!stopArmed&&!simStops);
    touchTap(22,218);touchTap(22,218);assert(simStops==1);
    press(KEY_B);assert(view==PROJECTS&&!ws&&!thread[0]);
    int first=listY;
    stylus(94,172,true);stylus(94,90,true);stylus(94,90,false);
    assert(listY>first&&!thread[0]);
    stylus(265,18,true);stylus(214,17,true);stylus(214,17,false);
    assert(view==PROJECTS&&!simCreated);
    COPY(typed,"mobile");press(KEY_ZL);assert(panel==FIND&&view==OVERLAY&&matchCount==1);
    press(KEY_A);assert(view==CHAT&&!strcmp(thread,"t0")&&rowv[sel].kind==R_THREAD);
    press(KEY_SELECT);
    assert(view==OVERLAY&&panel==HOME);
    press(KEY_A);assert(panel==MACHINES);
    press(KEY_DDOWN);press(KEY_A);
    assert(current==1&&!thread[0]&&!ws&&!usage.ready&&!quotas.ready&&!catalog);
    COPY(typed,"Test project");touchTap(265,55);
    assert(simCreated==1&&view==CHAT&&!strcmp(thread,"new-1"));
    validate();
}
static void testRecovery(void){
    simSlow=true;touchTap(145,16);assert(usageOpen()&&query.kind==SUMMARY);
    press(KEY_X);press(KEY_X);assert(query.kind==SUMMARY);
    simSlow=false;tick();assert(!busy()&&usage.period==period);
    assert(!*reportError);validate();
    simBad=true;press(KEY_Y);assert(hasReport()&&*reportError&&!busy()&&ws);
    simBad=false;press(KEY_Y);assert(hasReport()&&!*reportError);
    simSlow=true;press(KEY_Y);now+=31000;tick();assert(!busy()&&*reportError);
    simSlow=false;tick();press(KEY_Y);assert(!*reportError&&ws);
    simNoPrice=true;press(KEY_Y);
    assert(usage.models[0].total.cost==0&&usage.models[0].total.tokens>0&&usage.models[0].total.unpriced);
    validate();simNoPrice=false;simEmpty=true;press(KEY_Y);
    assert(!usage.count&&!selectedModel&&hasReport());validate();
    press(KEY_DLEFT);assert(metric==LIMITS&&!quotas.count);validate();
    simEmpty=false;press(KEY_Y);assert(quotas.count==4);
    simOffline=true;press(KEY_Y);assert(*limitsError&&hasReport()&&!ws);
    simOffline=false;press(KEY_Y);assert(!*limitsError&&ws);
    press(KEY_B);assert(tab==PROJECT_TAB&&view==CHAT);
    press(KEY_B);assert(!ws);
    resetUsage();liveKeys[current][0]=0;
    touchTap(145,16);assert(!busy()&&*reportError&&!ws);validate();
    COPY(liveKeys[current],"offline");press(KEY_Y);assert(hasReport()&&!*reportError);
    assert(stamp("2024-02-29T23:59:59.999Z")+1==stamp("2024-03-01"));
    assert(stamp("1970-01-02")==86400);
    press(KEY_B);assert(!ws);
}
static void testLargeCatalog(void){
    for(int i=7;i<52;i++){
        char id[16],name[40];snprintf(id,sizeof id,"p%d",i);snprintf(name,sizeof name,"Project %02d",i);
        json_array_append_new(sampleProjects,json_pack("{s:s,s:s}","id",id,"title",name));
    }
    char longId[140];memset(longId,'u',129);longId[129]=0;
    for(int i=0;i<100;i++){
        char id[32];snprintf(id,sizeof id,"fixture-%d",i);
        json_array_insert_new(sampleThreads,0,json_pack("{s:s,s:s,s:s,s:s,s:b}","threadId",i==99?longId:id,
            "projectId","p51","title","An unusually long thread title for checking truncation on the smallest supported screen",
            "status","completed","settled",i<92));
    }
    switchHost(0);assert(nproj==52);
    press(KEY_R);assert(total==100&&nextPage==100);
    assert(!strcmp(projectName(inbox[0].pid),"Project 51"));
    press(KEY_DDOWN);press(KEY_A);assert(!strcmp(thread,longId)&&received);
    for(int i=0;i<150;i++)press(KEY_DDOWN);
    assert(rowv[sel].kind==R_PAGE);press(KEY_A);
    assert(cursor==100&&rowv[0].kind==R_PAGE);press(KEY_A);assert(!cursor);
    press(KEY_L);press(KEY_B);COPY(typed,"project 51");press(KEY_ZL);press(KEY_A);
    assert(tab==PROJECT_TAB&&projs[51].open&&projs[51].n==6);
    expectVisible();
    for(int j=0;j<12&&projs[51].more;j++){
        while(rowv[sel].kind!=R_MORE&&sel+1<nrows)press(KEY_DDOWN);
        press(KEY_A);expectVisible();
    }
    assert(projs[51].n==100);validate();
}
static void stress(void){
    const u32 keys[]={KEY_L,KEY_R,KEY_DUP,KEY_DDOWN,KEY_DLEFT,KEY_DRIGHT,KEY_A,KEY_B,KEY_SELECT,
        KEY_X,KEY_Y,KEY_ZL,KEY_ZR,KEY_CPAD_UP,KEY_CPAD_DOWN,KEY_CPAD_LEFT,KEY_CPAD_RIGHT};
    srand(237);
    for(int i=0;i<2000;i++){
        if(rand()%3==0){
            int x=rand()%320,y=rand()%240;
            stylus(x,y,true);if(rand()%2)stylus(rand()%320,rand()%240,true);stylus(x,y,false);tick();
        }else press(keys[rand()%(sizeof keys/sizeof *keys)]);
        validate();
    }
}
#include "integration.h"
#include "pairing-checks.h"
#include "workspace-checks.h"
#include "conversation-checks.h"
#include "browser-checks.h"
#include "device-checks.h"
#include "terminal-checks.h"
#include "preferences-checks.h"
#include "account-checks.h"
#include "automation-checks.h"
#include "emoji-checks.h"
#include "sidebar-checks.h"
#include "reader-checks.h"
#include "work-checks.h"
#include "insert-checks.h"
static void checks(void){
    testNavigation();puts("PASS navigation, touch, scroll, inspect, chat, search, tools, host switch");
    testRecovery();puts("PASS timeout, stale replies, offline recovery, missing prices and permissions");
    testConversation();puts("PASS live snapshots, mirrored and split deltas, Unicode offsets, follow, replay, repair and reconnect");
    testSidebar();puts("PASS shell stream, grouping, gestures, replay, project updates and collapsed tool status");
    testAccount();puts("PASS account scopes, provider auth, QR decode on LCD, per-client access, MCP, settings and resources");
    testClientSettings();puts("PASS notification privacy, live events, missed updates, deep links, preferences and themes");
    testFileEditing();puts("PASS file edit, conflict detection, CRLF, undo, new file and save without repeat");
    testComposer();puts("PASS attachments, drafts, model options and worktree launch");
    testThreadActions();puts("PASS configuration, message queue, approval and question");
    testInserts();puts("PASS skill completion, commands, file and model mentions, prompt links and private camera drafts");
    testWorkTools();puts("PASS goals, handoff, side chats, agents, guest messages, custom snooze and arrangement");
    testReader();puts("PASS Markdown, app identity, inline images, attachments, chunked HTTP and MP3 playback");
    testTracker();puts("PASS PR creation, issue creation, review, checks, diff, comment and edit");
    testEmoji();puts("PASS mobile icon masks, joined emoji, safe wrapping, shortcodes and PR/issue reactions");
    testGit();puts("PASS commits, worktree confirmation, Git progress and premature exit");
    testTerminal();puts("PASS VT grid, colors, alternate screen, scrollback, resizing, keys and write isolation");
    testMachine();puts("PASS shell stream isolation, terminal input review, device and browser previews");
    testDevice();puts("PASS Android and iOS control, drag capture, rotation, keyboard and read-only Watch");
    testBrowser();puts("PASS server tab creation, watch, control handoff, tap mapping, scroll, keyboard, viewport and desktop copy");
    testTaskEditor();testWorkflowEditor();puts("PASS task creation, workspace and model selection, webhook filters, workflow documents and conflicts");
    testAutomation();puts("PASS scheduled task edit, pause and workflow question");
    testProjects();puts("PASS rename, fork, project settings, clone and separate registration review");
    testLiveQuestions();puts("PASS incoming requests, badge and direct access");
    testPairing();puts("PASS QR links, environment switching, cancellation and credential cleanup");
    testExchange();puts("PASS HTTP pairing, approval, redirects, gzip and incomplete replies");
    testMobileProtocol();puts("PASS paired profile, shell, search, queue, message, launch and fork contracts");
    testLargeCatalog();puts("PASS 52 projects, 100-thread page, long identifiers and pagination");
    stress();puts("PASS 2000 mixed input sequences with bounds and frame checks");
}
