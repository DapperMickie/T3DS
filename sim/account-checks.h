#include "third_party/quirc/quirc.h"
static void decodeDisplay(const char *url){
    struct quirc *q=quirc_new();assert(q&&!quirc_resize(q,400,240));
    uint8_t *pixels=quirc_begin(q,NULL,NULL);
    draw();
    for(int y=0;y<240;y++)for(int x=0;x<400;x++)
        pixels[y*400+x]=(top.frameBuffer[x*240+239-y]&31)*8;
    quirc_end(q);
    struct quirc_code c;struct quirc_data d;bool seen=false;
    for(int i=0;i<quirc_count(q);i++){
        quirc_extract(q,i,&c);
        if(quirc_decode(&c,&d)==QUIRC_SUCCESS&&!strcmp((const char*)d.payload,url))seen=true;
    }
    quirc_destroy(q);assert(seen);
}
static void testAccount(void){
    locateSample();press(KEY_SELECT);
    for(int j=MACHINES;j<HOST_MENU;j++)press(KEY_DDOWN);
    press(KEY_A);expectPage(PREF_ACCOUNT);assert(hostRight("providers:manage"));
    choose(AC_PERMISSIONS);expectPage(HOST_PERMISSIONS);assert(optionCount>=4);press(KEY_B);
    choose(AC_PROVIDERS);expectPage(HOST_PROVIDERS);choose(AC_INSTANCE);choose(AC_AUTH);expectPage(HOST_AUTH);
    choose(AC_METHOD);expectPage(CONFIRM);assert(!strcmp(str(currentPage()->args,"instanceId"),"codex"));
    accept();expectPage(HOST_AUTH);choose(AC_QR);expectPage(DISPLAY_QR);
    decodeDisplay("https://example.invalid/device");press(KEY_B);assert(!qrPixels[0]);
    choose(AC_CANCEL);accept();expectPage(HOST_AUTH);assert(indexOf(AC_METHOD,0)>=0);press(KEY_B);
    choose(AC_PROVIDER_EDIT);choose(AC_PROVIDER_USAGE);expectPage(CONFIRM);
    json_t *mutation=GET(currentPage()->args,"providerInstanceMutation");
    assert(!strcmp(str(GET(mutation,"instance"),"usageAccess"),"denied")&&IS(GET(mutation,"instance"),"enabled"));
    json_t *instance=GET(GET(sampleSettings,"providerInstances"),"codex");
    putString(instance,"displayName","Changed on desktop");accept();assert(currentPage()->kind==CONFIRM&&currentPage()->error[0]);
    assert(currentPage()->mode==1&&!strcmp(str(instance,"usageAccess"),"allowed"));
    json_object_del(instance,"displayName");press(KEY_B);backTo(HOST_PROVIDERS);choose(AC_PROVIDER_ADD);
    COPY(typed,"not valid");choose(AC_PROVIDER_NEW);expectPage(HOST_PROVIDER_ADD);
    COPY(typed,"sidecar");choose(AC_PROVIDER_NEW);expectPage(CONFIRM);
    assert(!strcmp(str(GET(currentPage()->args,"providerInstanceMutation"),"operation"),"create"));
    accept();expectPage(HOST_PROVIDERS);assert(GET(GET(sampleSettings,"providerInstances"),"sidecar"));
    backTo(PREF_ACCOUNT);
    choose(AC_SETTINGS);choose(AC_SECTION);choose(AC_FIELD);choose(AC_VALUE);expectPage(CONFIRM);
    assert(!strcmp(str(GET(currentPage()->args,"patch"),"responseStreamingMode"),"turn"));
    putString(sampleSettings,"responseStreamingMode","token");accept();assert(currentPage()->kind==CONFIRM&&currentPage()->error[0]);
    assert(currentPage()->mode==1&&!strcmp(str(sampleSettings,"responseStreamingMode"),"token"));
    putString(sampleSettings,"responseStreamingMode","paragraph");press(KEY_B);choose(AC_VALUE);
    putString(sampleSettings,"environmentName","Workstation");
    accept();expectPage(HOST_CATEGORY);assert(!strcmp(str(hostData(),"responseStreamingMode"),"turn"));
    assert(!strcmp(str(sampleSettings,"environmentName"),"Workstation"));
    backTo(PREF_ACCOUNT);choose(AC_ACCESS);choose(AC_SESSION);assert(indexOf(AC_REVOKE,0)<0);
    press(KEY_B);chooseNth(AC_SESSION,1);choose(AC_REVOKE);expectPage(CONFIRM);
    assert(!strcmp(str(currentPage()->args,"sessionId"),"two"));accept();expectPage(HOST_ACCESS);
    assert(indexOf(AC_SESSION,1)<0);choose(AC_INVITE);choose(AC_APPROVE);expectPage(CONFIRM);press(KEY_B);
    backTo(PREF_ACCOUNT);choose(AC_GATEWAY);chooseNth(AC_SERVICE,1);choose(AC_MCP_START);
    accept();expectPage(HOST_MCP_LOGIN);choose(AC_QR);decodeDisplay("https://example.invalid/login");backTo(PREF_ACCOUNT);
    choose(AC_RESOURCES);expectPage(HOST_RESOURCES);press(KEY_B);
    sampleAdmin=false;press(KEY_Y);assert(!hostRight("settings:write")&&!hostRight("access:read"));
    choose(AC_ACCESS);expectPage(PREF_ACCOUNT);choose(AC_PROVIDERS);choose(AC_INSTANCE);
    assert(indexOf(AC_AUTH,0)<0&&indexOf(AC_PROVIDER_EDIT,0)<0);
    sampleAdmin=true;backTo(PREF_ACCOUNT);press(KEY_B);press(KEY_B);assert(view==CHAT);
}
