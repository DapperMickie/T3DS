static void simPty(const char *text){
    json_t *event=json_pack("{s:s,s:s,s:s,s:s}","threadId","t0","terminalId","build","type","output","data",text);
    terminalEvent(event);json_decref(event);
}
static unsigned simCell(int x,int y){
    VTermScreenCell c={0};assert(termCell(x,y,&c));return c.chars[0];
}
static void testTerminal(void){
    locateSample();press(KEY_DRIGHT);choose(W_AREA);choose(W_TERMINAL);choose(M_SESSION);
    expectPage(REMOTE_TERM);assert(term.screen&&term.cols==80&&term.rows==24);
    simPty("\033[2J\033[H\033[38;2;0;18;");simPty("201mOld\rNew\033[0m");
    assert(simCell(0,0)=='N'&&simCell(2,0)=='w');
    VTermScreenCell c={0};assert(termCell(0,0,&c)&&termColor(c.fg)==RGB(0,18,201));
    simPty("\b!\033[2;4HΩ");assert(simCell(2,0)=='!'&&simCell(3,1)==0x3a9);
    simPty("\033[?1049h\033[HAlt");
    assert(term.alt&&simCell(0,0)=='A');simPty("\033[?1049l");
    assert(!term.alt&&simCell(0,0)=='N');
    simPty("\033[6n");assert(!term.nreply&&!waiting());
    choose(M_KEYS);assert(term.keyboard);
    simPty("\033[H\033[2J\033[6n");assert(term.nreply&&!term.queued);
    assert(termService());assert(IS(foreground.args,"reply")&&NUM(foreground.args,"expectedPid")==42);
    tick();assert(!waiting());
    touchTap(15,76);assert(simCell(0,0)=='q');
    touchTap(138,174);touchTap(46,76);assert(simCell(1,0)=='W');
    termActivate(40);termActivate(32);assert(!strcmp(str(foreground.args,"data"),"\003"));tick();
    simPty("\033[?1h");termInput(KEY_DUP);assert(!strcmp(str(foreground.args,"data"),"\033OA"));tick();
    simPty("\033[?2004h");termKey(0,0,"not a command");assert(!strcmp(str(foreground.args,"data"),"\033[200~not a command\033[201~"));tick();
    press(KEY_SELECT);assert(term.zoom);press(KEY_Y);assert(term.fn);draw();
    press(KEY_B);assert(!term.keyboard&&*terminalSubscription);
    for(int i=0;i<700;i++)simPty("\r\nrow");
    assert(term.used>200&&term.used<=VT_BACK&&term.bytes<=VT_MEMORY);
    termPan(0,-900);assert(term.y== -term.used&&simCell(0,-100)=='r');draw();
    choose(M_FOLLOW);assert(term.follow);
    json_t *a=json_pack("{s:s,s:s,s:s,s:i,s:i}","threadId","t0","terminalId","build","type","activity","cols",110,"rows",48);
    terminalEvent(a);json_decref(a);assert(term.cols==110&&term.rows==48);
    choose(M_FIT);expectPage(CONFIRM);assert(NUM(currentPage()->args,"cols")==50);press(KEY_B);
    json_t *v=GET(currentPage()->data,"snapshot");putString(v,"history","a");putInt(v,"historySequenceState",3);
    assert(termBegin(v));simPty("22");simPty("mb");assert(simCell(1,0)=='b');
    choose(M_KEYS);simBad=true;termKey(0,'n',NULL);tick();simBad=false;
    assert(!term.keyboard&&!term.queued&&!waiting());
    press(KEY_B);assert(!term.screen&&!*terminalSubscription);press(KEY_L);
}
