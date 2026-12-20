/* Keep the original first line readable by older versions. The second
   line contains only preferences and per-environment event timestamps. */
enum {SETTING_ALERTS=1,SETTING_FINISHED=2,SETTING_ACTION=4,SETTING_GUEST=8,SETTING_HOME=16,SETTING_TOAST=32};
static const char *const skins[]={"Midnight","Ocean","Paper","Contrast"};
static struct {
    int theme,alerts,delivery;
    bool predictive,multiline,review;
} prefs={.alerts=SETTING_ALERTS|SETTING_FINISHED|SETTING_ACTION|SETTING_GUEST|SETTING_TOAST};
static int speechRate=100;
static char speechVoice[161],speechLanguage[17]="auto",speechModel[161];
static int speechProvider;
static bool speechIncludeCode,speechLocalSpeed;
static const char *const speechProviders[]={"Host model","Grok TTS","OpenRouter","ElevenLabs"};
static const char *const voiceCatalogs[]={
    "/api/voice/synthesis/local/models","/api/voice/synthesis/xai/models",
    "/api/voice/synthesis/openrouter/models","/api/voice/synthesis/elevenlabs/models"};
#ifndef T3DS_SIM
static const char *const voiceStreams[]={
    "/api/voice/synthesis/local/stream","/api/voice/synthesis/xai/stream",
    "/api/voice/synthesis/openrouter/stream","/api/voice/synthesis/elevenlabs/stream"};
#endif
static json_t *activityTimes;
static void activityReset(void);
static void settingsOpen(int id);
static int activityUnread(void);
static void activityKey(char out[48]){
    Host *h=&hosts[current];
    snprintf(out,48,"%.15s-%u-%d",h->ip,h->port,h->paired);
}
static int prefNumber(json_t *v,const char *k,int old,int max){
    json_t *n=GET(v,k);json_int_t value=json_integer_value(n);
    return json_is_integer(n)&&value>=0&&value<=max?(int)value:old;
}
static void applyPreferences(json_t *v){
    if(!json_is_object(v))return;
    prefs.theme=prefNumber(v,"theme",prefs.theme,3);
    prefs.alerts=prefNumber(v,"alerts",prefs.alerts,63);
    prefs.delivery=prefNumber(v,"send",prefs.delivery,3);
    prefs.predictive=json_is_true(GET(v,"predict"));
    prefs.multiline=json_is_true(GET(v,"lines"));
    prefs.review=json_is_true(GET(v,"review"));
    int rate=prefNumber(v,"speed",100,150);
    speechRate=rate>=75&&rate%25==0?rate:100;
    if(*str(v,"language"))COPY(speechLanguage,str(v,"language"));
    COPY(speechVoice,str(v,"voice"));
    COPY(speechModel,str(v,"speechModel"));speechProvider=prefNumber(v,"synthesis",0,3);
    speechIncludeCode=json_is_true(GET(v,"readCode"));speechLocalSpeed=json_is_true(GET(v,"localSpeed"));
    if(json_is_object(GET(v,"seen"))){
        json_decref(activityTimes);activityTimes=json_object();
        const char *key;json_t *it;
        json_object_foreach(GET(v,"seen"),key,it){
            if(json_object_size(activityTimes)>=24)break;
            if(strlen(key)<48&&json_is_string(it)&&json_string_length(it)<40&&stamp(json_string_value(it)))
                json_object_set(activityTimes,key,it);
        }
    }
}
static json_t *preferenceData(void){
    json_t *v=json_pack("{s:i,s:i,s:i,s:b,s:b,s:b,s:i,s:s,s:s}","theme",prefs.theme,"alerts",prefs.alerts,
        "send",prefs.delivery,"predict",prefs.predictive,"lines",prefs.multiline,"review",prefs.review,
        "speed",speechRate,"language",speechLanguage,"voice",speechVoice);
    json_object_set_new(v,"synthesis",json_integer(speechProvider));json_object_set_new(v,"speechModel",json_string(speechModel));
    json_object_set_new(v,"readCode",json_boolean(speechIncludeCode));json_object_set_new(v,"localSpeed",json_boolean(speechLocalSpeed));
    if(activityTimes)json_object_set(v,"seen",activityTimes);
    return v;
}
