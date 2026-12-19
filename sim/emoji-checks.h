static void testEmoji(void){
    const char *seq[]={"🇳🇱","🧑🏽‍💻","❤️‍🔥","👍","🚀","1️⃣","👨‍👨‍👧‍👦"};
    char buf[192];
    for(size_t i=0;i<sizeof seq/sizeof *seq;i++){
        size_t n=strlen(seq[i]);
        TextUnit u=textUnit(seq[i],BODY);
        assert(u.emoji>=0&&u.bytes==n&&textW(seq[i],BODY)==fontPx[BODY]+1);
        assert(text(&top,15,20,seq[i],BODY,INK,100)==15+textW(seq[i],BODY));
        copy(buf,n,seq[i]);assert(!*buf);
        copy(buf,n+1,seq[i]);assert(!strcmp(buf,seq[i]));
        memset(buf,'A',124);strcpy(buf+124,seq[i]);
        inspector.length=0;wrapLog(&inspector,buf,PLAIN,2000);
        assert(inspector.length==2&&strlen(inspector.text[0])==124&&!strcmp(inspector.text[1],seq[i]));
    }
    assert(utf16Length("🐛👩🏽‍💻")==9);
    COPY(buf,"Résumé – België");assert(!strcmp(buf,"Résumé – België"));
    expandEmoji(buf,sizeof buf,":rocket: :+1: :sparkles: `:bug:` https://a/:bug: :unknown:");
    assert(!strcmp(buf,"🚀 👍 ✨ `:bug:` https://a/:bug: :unknown:"));
    for(int i=0;i<IC_COUNT;i++){
        const u8 *ptr=t3dsAtlas+atlas32(12)+i*(256+400);
        int small=0,large=0;
        for(int j=0;j<256;j++)small+=ptr[j];
        for(int j=256;j<656;j++)large+=ptr[j];
        assert(small>1024&&large>1024);
    }
    locateSample();
    for(int j=0;j<2;j++){
        chooseTab(j?ISSUE_TAB:PR_TAB);tick();assert(nrows);
        press(KEY_A);expectPage(ITEM);
        choose(Q_REACT);expectPage(REACTIONS);
        assert(strstr(options[0].label,"👍")&&strstr(options[0].value,"Remove"));
        choose(Q_REACTION);expectPage(CONFIRM);
        Page *p=currentPage();
        assert(!strcmp(p->command,j?"issues.react":"pullRequests.setReaction"));
        assert(!strcmp(str(p->args,"content"),"thumbs-up")&&json_is_false(GET(p->args,"reacted")));
        assert(!GET(p->args,"subjectId")&&strstr(str(p->data,"preview"),"👍"));
        backTo(ITEM);choose(Q_ACTIVITY);expectPage(DISCUSSION);
        assert(strstr(options[0].sub,"👩🏽‍💻")&&strstr(options[1].sub,"✨"));
        choose(Q_DISCUSS);choose(Q_REACT);expectPage(REACTIONS);
        chooseNth(Q_REACTION,6);expectPage(CONFIRM);
        p=currentPage();
        assert(!strcmp(str(p->args,"content"),"rocket")&&IS(p->args,"reacted"));
        assert(!strcmp(str(p->args,"subjectId"),"a"));
        backTo(ITEM);press(KEY_B);
    }
    chooseTab(PROJECT_TAB);tick();
}
