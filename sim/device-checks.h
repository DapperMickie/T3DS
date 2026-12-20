static void testDevice(void){
    locateSample();press(KEY_DRIGHT);choose(W_DEVICES);choose(M_DEVICE);
    choose(M_VIEW);assert(preview.active&&preview.device&&!deviceReady());
    deviceTouch("begin",4500,3100);assert(!deviceBus.packets&&!deviceBus.pressed);
    press(KEY_B);expectPage(REMOTE_DEVICE);choose(M_CONTROL);expectPage(REMOTE_VIEW);assert(deviceReady());
    assert(!deviceBus.ios&&deviceRect().h==203);
    touchTap(5,6);assert(!deviceBus.packets);
    stylus(98,132,true);assert(deviceBus.pressed&&strstr(deviceBus.event,"down"));
    assert(abs(deviceBus.px-5000)<80&&abs(deviceBus.py-5000)<80);
    now+=40;stylus(310,10,true);assert(strstr(deviceBus.event,"move")&&deviceBus.px==10000&&deviceBus.py==0);
    stylus(310,10,false);tick();assert(!deviceBus.pressed&&strstr(deviceBus.event,"up"));
    press(KEY_L);assert(strstr(deviceBus.event,"back"));press(KEY_R);assert(strstr(deviceBus.event,"home"));
    press(KEY_A);assert(strstr(deviceBus.event,"66"));
    COPY(typed,"Tap here");press(KEY_X);assert(strstr(deviceBus.event,"Tap here")&&!*entry);
    press(KEY_B);expectPage(REMOTE_DEVICE);assert(!deviceReady());
    putString(currentPage()->args,"platform","ios");choose(M_CONTROL);assert(deviceBus.ios&&deviceReady());
    deviceBus.orientation=1;stylus(98,57,true);assert(deviceBus.tag==3&&strstr(deviceBus.event,"begin"));
    json_t *event=json_loads(deviceBus.event,0,NULL);
    assert(json_real_value(GET(event,"x"))<.2&&json_real_value(GET(event,"y"))>.48);
    json_decref(event);stylus(98,57,false);assert(strstr(deviceBus.event,"end"));
    int n=deviceBus.packets;
    COPY(typed,"V~!");press(KEY_X);assert(deviceBus.packets==n+12&&!*deviceBus.typing&&deviceBus.tag==6);
    COPY(typed,"ş");press(KEY_X);assert(deviceBus.packets==n+12);
    deviceBus.unavailable=true;n=deviceBus.packets;
    press(KEY_R);touchTap(99,99);press(KEY_A);assert(n==deviceBus.packets);
    press(KEY_B);assert(!preview.active&&!deviceBus.ios);backTo(DEVICES);
    press(KEY_B);expectPage(CONTEXT);assert(options[sel].code==W_DEVICES);
    press(KEY_L);
}
