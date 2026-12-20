static void testMediaTransport(void){
    const char *response="HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\nTransfer-Encoding: chunked\r\n\r\n2\r\nab\r\n3;ok\r\ncde\r\n0\r\nKey: trailer\r\n\r\n";
    for(size_t n=1;n<22;n++){
        MediaBody b={.limit=6};size_t len=strlen(response);
        for(size_t i=0;i<len;i+=n)assert(mediaFeed(&b,(const unsigned char*)response+i,n<len-i?n:len-i));
        assert(b.complete&&b.size==5&&!strcmp(b.mime,"audio/mpeg")&&!memcmp(b.data,"abcde",5));
        assert(!mediaFeed(&b,(const unsigned char*)"x",1));mediaDiscard(&b);
    }
    const char *bad[]={"HTTP/1.1 302 Found\r\nLocation: /wrong\r\n\r\n","HTTP/1.1 200 OK\r\nContent-Length: 21\r\n\r\n",
        "HTTP/1.1 200 OK\r\nContent-Length: 3\r\nTransfer-Encoding: chunked\r\n\r\n","HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nff\r\n",
        "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nabc"};
    for(unsigned i=0;i<sizeof bad/sizeof *bad;i++){
        MediaBody b={.limit=20};assert(!mediaFeed(&b,(const unsigned char*)bad[i],strlen(bad[i])));mediaDiscard(&b);
    }
    assert(!assetPathAllowed("https://example.invalid/")&&!assetPathAllowed("/api/assets/../thing")&&
           !assetPathAllowed("/api/assets/x/ok\r\nX: bad")&&assetPathAllowed("/api/assets/abc.xyz/it%20works.png"));
    FILE *f=fopen("../tone.mp3","rb");assert(f);unsigned char payload[1024];size_t n=fread(payload,1,sizeof payload,f);fclose(f);
    MediaBody mp3={.size=n,.data=payload,.complete=true};
    short pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];SpeechDecoder dec={0};mp3dec_init(&dec.decoder);
    int decoded=0,steps=0;
    for(;;){
        int samples=speechFrame(&dec,&mp3,pcm);assert(samples>=-1&&++steps<40);
        if(samples<0)break;
        decoded+=samples;
    }
    assert(decoded>=3800&&dec.hz==24000);
}
static void testReader(void){
    testMediaTransport();locateSample();demoRich();assert(inChat("Trail notes")&&!inChat("## Trail")&&thumbOf("ridge.png")>=0);
    json_t *fake=json_pack("{s:s,s:s,s:{s:{s:s,s:s,s:s,s:s}}}","id","bad","toolName","other.overview",
                       "output","t3McpApp","server","atlas","tool","overview","resourceUri","ui://atlas/report","attachmentId","report.html");
    assert(!noteApp(fake));json_decref(fake);
    press(KEY_DRIGHT);choose(W_READER);expectPage(READER);choose(RD_APP);expectPage(READ_APP);
    choose(RD_INFO);expectPage(READ_APP_INFO);choose(RD_CALL);assert(!strcmp(str(currentPage()->args,"itemId"),"atlas-app"));
    accept();expectPage(READ_APP_RESULT);backTo(READ_APP);
    choose(RD_APP_RESOURCE);expectPage(READ_ACTION);press(KEY_B);choose(RD_OPEN);expectPage(READ_ASSET);
    choose(RD_VIEW);expectPage(CONFIRM);assert(!strstr(str(currentPage()->data,"preview"),"fixture-token"));
    accept();expectPage(REMOTE_VIEW);assert(preview.active&&preview.interactive);
    backTo(READER);choose(RD_PICK);expectPage(READ_ARTICLE);assert(indexOf(RD_LINK,0)>=0);
    choose(RD_FILE);expectPage(READ_ASSET);assert(picture.ready);press(KEY_B);assert(!picture.ready);
    chooseNth(RD_FILE,1);expectPage(READ_ASSET);assert(*str(currentPage()->local,"text"));
    press(KEY_B);choose(RD_SPEAK);assert(speech.phase);choose(RD_PAUSE);assert(speech.paused);choose(RD_STOP);assert(!speech.phase);
    choose(RD_OPTIONS);choose(RD_CATALOG);expectPage(READ_CATALOG);chooseNth(RD_MODEL,1);
    choose(RD_INSTALL);accept();expectPage(READ_CATALOG);chooseNth(RD_MODEL,1);choose(RD_REMOVE);accept();
    choose(RD_MODEL);chooseNth(RD_USE,2);expectPage(READ_OPTIONS);assert(!strcmp(speechVoice,"Reed"));
    choose(RD_PROVIDER);chooseNth(RD_PROVIDER_USE,1);press(KEY_B);choose(RD_SPEAK);
    expectPage(READ_SEND);assert(!speech.phase&&!sel);press(KEY_A);assert(!speech.phase);expectPage(READ_ARTICLE);
    choose(RD_SPEAK);choose(RD_APPROVE);assert(speech.phase);choose(RD_STOP);
    choose(RD_OPTIONS);choose(RD_PROVIDER);choose(RD_PROVIDER_USE);press(KEY_B);assert(!speechProvider);
    choose(RD_LINK);expectPage(CONFIRM);assert(!strcmp(str(currentPage()->args,"url"),"https://example.invalid/map"));press(KEY_A);
    choose(RD_SOURCE);expectPage(READ_SOURCE);press(KEY_B);choose(RD_REPLY);expectPage(SEND_DRAFT);
    assert(strstr(str(currentPage()->args,"message"),"> ## Trail notes"));choose(D_DISCARD);choose(D_CLEAR);
    leaveOverlay();inspector.length=0;json_t *links=json_array();
    richText(&inspector,"# Test\n\n> **Strong** and ~~old~~\n\n~~~c\nx = 2;\n~~~\n\n| key | value |\n|--|--|\n| a | [doc](README.md) |",links);
    assert(inspector.ink[0][0]&MK_HEAD);assert(json_array_size(links)==1);json_decref(links);
    bool code=false;for(int i=0;i<inspector.length;i++)if(inspector.kind[i]==RICH&&(inspector.ink[i][0]&MK_BLOCK))code=true;
    assert(code);
}
