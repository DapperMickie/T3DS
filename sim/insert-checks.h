static void testInserts(void){
    locateSample();replyOptions();expectPage(SEND_DRAFT);
    json_t *a=currentPage()->args;
    COPY(typed,"Please $review");choose(D_TEXT);expectPage(INSERT_LIST);
    assert(json_array_size(GET(currentPage()->local,"results"))==2);
    choose(INS_MATCH);expectPage(SEND_DRAFT);assert(!strcmp(str(a,"message"),"Please $code-review "));
    choose(D_INSERT);choose(INS_MODEL);choose(INS_MATCH);assert(strstr(str(a,"message"),"model:"));
    choose(D_INSERT);choose(INS_UNDO);assert(!strcmp(str(a,"message"),"Please $code-review "));
    COPY(typed,"/comp");choose(D_TEXT);choose(INS_MATCH);assert(!strcmp(str(a,"message"),"/compact "));
    putString(a,"cwd","/demo");
    COPY(typed,"Read @readme");choose(D_TEXT);choose(INS_MATCH);assert(strstr(str(a,"message"),"[README.md]"));
    choose(D_INSERT);choose(INS_SCAN);expectPage(INSERT_IMPORT);choose(INS_IMPORT);assert(strstr(str(a,"message"),"Check the search"));
    char buffer[96];assert(!linkedPrompt("t3://new?prompt=ok%00no",buffer,sizeof buffer));
    assert(!linkedPrompt("https://x?prompt=%e2%80%ae",buffer,sizeof buffer));
    assert(linkedPrompt("https://x?x=1&prompt=%E2%9C%93+%26+y#prompt=x",buffer,sizeof buffer)&&!strcmp(buffer,"✓ & y"));
    char *file=markdownFile("src/[Hello] (new)&.c");assert(strstr(file,"&#91;Hello&#93;")&&strstr(file,"%28new%29%26"));free(file);
    choose(D_ATTACH);choose(ATT_CAMERA);expectPage(ATTACHMENTS);choose(ATT_DONE);press(KEY_X);expectPage(CONFIRM);
    json_t *files=attachmentPayload(currentPage()->args);assert(json_array_size(files)==1);
    json_t *it=json_array_get(files,0);assert(!GET(it,"photo")&&!strcmp(str(it,"mimeType"),"image/jpeg"));json_decref(files);
    backTo(SEND_DRAFT);choose(D_DISCARD);choose(D_CLEAR);
    COPY(typed,"$des");sendMessage();tick();expectPage(INSERT_LIST);
    choose(INS_ALL);assert(json_array_size(GET(currentPage()->local,"results"))==2);
    press(KEY_B);choose(D_DISCARD);choose(D_CLEAR);
}
