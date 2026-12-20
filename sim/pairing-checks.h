/* Synthetic links only. Exercise the same parser and review screen as the
   camera without accepting a credential in the public demo. */
static void testPairing(void){
    assert(isTailAddress("100.64.0.0")&&isTailAddress("100.127.255.255"));
    assert(!isTailAddress("100.63.255.255")&&!isTailAddress("100.128.0.0")&&!isTailAddress("100.64.1.01"));
    assert(!isTailAddress("100.64.0.1:99")&&!isTailAddress("100.64.0.300")&&!isTailAddress("100.64.1"));
    assert(!readPairingLink("http://100.64.0.3:3773/"));
    assert(!readPairingLink("file:///pair#token=sample"));
    assert(!readPairingLink("http://bad@100.64.0.3:3773/pair#token=sample"));
    assert(!readPairingLink("http://100.64.0.3/#token=fake%00"));
    assert(!readPairingLink("http://100.64.0.3/#token=fake%0D%0A"));
    assert(!readPairingLink("http://100.64.0.3/#token=fake%ZZ"));
    assert(!readPairingLink("http://100.64.0.3/other#token=bad"));
    assert(readPairingLink("http://100.64.0.3:3773/pair#token=ok%2Btest%2Fvalue%3D"));
    assert(!strcmp(pairing.code,"ok+test/value=")&&pairing.host.port==3773);
    assert(readPairingLink("https://example.org/pair?host=http%3A%2F%2F100.65.0.12%3A8000&label=Spare+PC#token=sample"));
    assert(!strcmp(pairing.host.name,"Spare PC")&&!strcmp(pairing.host.ip,"100.65.0.12")&&pairing.host.port==8000);
    assert(readPairingLink("t3code://pair?pairingUrl=http%3A%2F%2F100.72.0.48%3A8001%2Fpair%23token%3Dfake"));
    assert(!strcmp(pairing.host.ip,"100.72.0.48")&&pairing.host.port==8001);
    assert(readPairingLink("http://localhost:3773/pair?token=sample")&&!pairing.host.port);
    assert(readPairingLink("https://t3.example.org/pair#token=sample")&&!pairing.host.port);
    assert(!addressPort("100.64.1.3:0",&pairing.host));
    assert(!addressPort("100.64.1.3:65536",&pairing.host));
    assert(!addressPort("100.64.1.3:12.34",&pairing.host));
    assert(!addressPort("192.168.1.4:3773",&pairing.host));
    assert(!addressPort("100.64.1.3:3773\r\n",&pairing.host));
    discardPairing();locateSample();int former=current;
    press(KEY_SELECT);press(KEY_A);assert(panel==MACHINES);
    press(KEY_X);expectPage(PAIR_ADD);
    held=KEY_A;press(KEY_A);draw();assert(cameraMode==CAM_PAIR&&lens.ready&&!lens.armed&&!*pairing.code);
    press(KEY_A);assert(!lens.armed&&!*pairing.code);held=0;tick();assert(lens.armed);press(KEY_B);
    expectPage(PAIR_ADD);assert(!cameraMode&&!*pairing.code);
    press(KEY_A);assert(cameraMode==CAM_PAIR&&lens.ready);draw();tick();expectPage(PAIR_ADD);
    touchTap(201,188);expectPage(PAIR_CHECK);assert(!cameraMode);
    assert(sel==0&&*pairing.code&&count==2);
    for(int i=0;i<inspector.length;i++)assert(!strstr(inspector.text[i],"sample-only"));
    press(KEY_Y);press(KEY_A);assert(count==2&&!*pairing.code);expectPage(PAIR_ADD);
    press(KEY_B);assert(panel==MACHINES);
    press(KEY_X);press(KEY_A);press(KEY_A);COPY(typed,"Pocket server");choose(ENV_NAME);
    choose(ENV_CONFIRM);
    assert(count==3&&current==2&&hosts[current].paired&&!*pairing.code&&!*thread&&!ws);
    assert(!strcmp(hosts[current].name,"Pocket server")&&!strcmp(liveKeys[current],"offline"));
    press(KEY_SELECT);assert(nrows==HOST_MENU-MACHINES+1);press(KEY_A);
    press(KEY_DRIGHT);expectPage(CONNECTION_INFO);choose(ENV_FORGET);expectPage(PAIR_DROP);
    press(KEY_A);assert(count==3);choose(ENV_FORGET);choose(ENV_FORGET);
    assert(current==0&&count==2&&!liveKeys[2][0]);
    if(former)switchHost(former);
}
static void testMobileProtocol(void){
    testResponse=json_loads("{\"projects\":[{\"id\":\"p\",\"title\":\"Garden\"}],\"threads\":["
        "{\"id\":\"t1\",\"projectId\":\"p\",\"title\":\"Draft\",\"status\":\"running\",\"itemCount\":9},"
        "{\"id\":\"t2\",\"projectId\":\"p\",\"title\":\"Earlier\",\"pinnedAt\":\"2026-03-04\"},"
        "{\"id\":\"t3\",\"projectId\":\"p\",\"archivedAt\":\"2026-03-04\"}]}",0,NULL);
    json_t *v=mobileRpc("t3_project_list",json_pack("{s:i}","limit",100));
    assert(json_array_size(GET(v,"projects"))==1);json_decref(v);
    v=mobileRpc("t3_thread_list",json_pack("{s:s,s:i}","projectId","p","limit",1));
    assert(NUM(v,"nextCursor")==1&&!strcmp(str(json_array_get(GET(v,"threads"),0),"threadId"),"t2"));
    json_decref(v);json_decref(testResponse);
    testResponse=json_loads("{\"matches\":[{\"threadId\":\"t1\",\"snippet\":\"A new idea\"}]}",0,NULL);
    v=mobileRpc("t3_thread_search",json_pack("{s:s,s:i}","query","idea","limit",40));
    assert(!testWrite&&!strcmp(testMethod,"orchestration.searchThreads"));
    assert(!strcmp(str(json_array_get(GET(v,"matches"),0),"title"),"Draft"));
    json_decref(v);json_decref(testResponse);
    testResponse=json_loads("{\"runs\":[{\"id\":\"A\",\"status\":\"queued\",\"userMessageId\":\"M\",\"queuePosition\":2},"
        "{\"id\":\"B\",\"status\":\"queued\",\"userMessageId\":\"N\",\"queuePosition\":1}],"
        "\"messages\":[{\"id\":\"N\",\"text\":\"First\"},{\"id\":\"M\",\"text\":\"Second\"}]}",0,NULL);
    v=mobileRpc("t3_queue",json_pack("{s:s,s:s,s:i}","action","list","threadId","t1","limit",52));
    assert(!testWrite&&!strcmp(str(json_array_get(GET(v,"items"),0),"text"),"First"));json_decref(v);
    json_decref(testResponse);testResponse=json_object();
    v=mobileRpc("t3_thread_send",json_pack("{s:s,s:s,s:s}","threadId","t1","message","Hi","mode","queue"));
    assert(v&&testWrite&&!strcmp(testMethod,"orchestration.dispatchCommand"));
    assert(!strcmp(str(testArguments,"type"),"message.dispatch")&&IS(testArguments,"explicitQueue"));
    assert(!strcmp(str(GET(testArguments,"dispatchMode"),"type"),"queue_after_active")&&!mobileProjects);
    json_decref(v);
    v=mobileRpc("t3_thread_launch",json_pack("{s:s,s:s,s:s,s:{s:s,s:s}}",
        "projectId","p","message","Hi","title","Hello","modelSelection","instanceId","i","model","m"));
    assert(v&&testWrite&&!strcmp(testMethod,"orchestration.launchThread"));
    assert(!strcmp(str(testArguments,"runtimeMode"),"approval-required"));
    assert(!strcmp(str(GET(testArguments,"initialMessage"),"text"),"Hi"));json_decref(v);
    v=mobileRpc("t3_thread_transfer",json_pack("{s:s,s:s,s:s}","threadId","t1","action","fork","title","Fork"));
    assert(v&&*str(v,"targetThreadId")&&!strcmp(str(testArguments,"sourceThreadId"),"t1"));json_decref(v);
    v=mobileRpc("t3_thread_organize",json_pack("{s:s,s:s}","threadId","t1","action","unsnooze"));
    assert(v&&!strcmp(str(testArguments,"type"),"thread.unsnooze")&&!strcmp(str(testArguments,"reason"),"user"));
    json_decref(v);json_decref(testResponse);testResponse=NULL;json_decref(testArguments);testArguments=NULL;
}

static void scriptHttp(int code,const char *body,bool gzip){
    ts3ds_conn *c=&fakeConnection;memset(c,0,sizeof *c);
    unsigned char compressed[12000];size_t n=strlen(body);
    if(gzip){
        z_stream z={.next_in=(u8*)body,.avail_in=n,.next_out=compressed,.avail_out=sizeof compressed};
        assert(!deflateInit2(&z,6,Z_DEFLATED,16+MAX_WBITS,8,Z_DEFAULT_STRATEGY));
        assert(deflate(&z,Z_FINISH)==Z_STREAM_END);n=z.total_out;deflateEnd(&z);
        body=(const char*)compressed;
    }
    int start=snprintf((char*)c->response,sizeof c->response,
        "HTTP/1.1 %d Test\r\nContent-Length: %zu\r\n%s\r\n",code,n,gzip?"Content-Encoding: gzip\r\n":"");
    assert(start>0&&n+start<sizeof c->response);
    memcpy(c->response+start,body,n);c->size=start+n;
}
static void testExchange(void){
    Page p={0};
    assert(readPairingLink("http://100.64.0.4:3773/pair#token=ab%2Bc"));
    scriptHttp(403,"{\"code\":\"connect_approval_pending\"}",false);
    exchangePairing(&p);
    assert(pairing.pending&&*pairing.code&&!*pairing.bearer);
    assert(strstr(fakeConnection.request,"POST /oauth/token HTTP/1.1\r\nHost: 100.64.0.4:3773\r\n"));
    assert(strstr(fakeConnection.request,"subject_token=%61%62%2B%63"));
    assert(!strstr(fakeConnection.request,"access:write")&&!strstr(fakeConnection.request,"Authorization:"));
    scriptHttp(200,"{\"access_token\":\"dummy\",\"token_type\":\"Bearer\",\"expires_in\":120}",false);
    exchangePairing(&p);
    assert(!*pairing.code&&!strcmp(pairing.bearer,"dummy")&&!pairing.pending&&pairing.host.expires>time(NULL));
    scriptHttp(200,"{\"projects\":[],\"threads\":[]}",true);
    int status=0;
    json_t *v=mobileHttp(&pairing.host,pairing.bearer,NULL,&status);
    assert(status==200&&json_is_array(GET(v,"projects")));
    assert(strstr(fakeConnection.request,"GET /api/orchestration/shell?compactShell=1&omitIdleSubagents=1 "));
    assert(strstr(fakeConnection.request,"Authorization: Bearer dummy\r\n"));
    json_decref(v);
    scriptHttp(200,"{\"projects\":[],\"threads\":[]}",true);fakeConnection.size--;
    assert(!mobileHttp(&pairing.host,pairing.bearer,NULL,&status));
    assert(readPairingLink("http://100.64.0.4:3773/pair#token=sample"));
    scriptHttp(302,"{}",false);exchangePairing(&p);
    assert(!*pairing.code&&!*pairing.bearer&&*p.error);
    discardPairing();
}
