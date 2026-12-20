/* Local by default. Hosted synthesis requires a separate review for
   each passage. Audio stays in RAM and plays through the console DSP. */
#if defined(__3DS__) || (defined(T3DS_SIM) && !defined(T3DS_WEB))
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#define MINIMP3_IMPLEMENTATION
#include "third_party/minimp3/minimp3.h"
typedef struct {mp3dec_t decoder;size_t at;int hz;bool decoded;} SpeechDecoder;
/* A single bounded frame per call. Return a mono sample count, 0 to wait,
   -1 at the end, -2 for malformed or unsupported audio. */
static int speechFrame(SpeechDecoder *d,MediaBody *b,short *out){
    if(d->at>=b->size)return b->complete?(d->decoded?-1:-2):0;
    size_t available=b->size-d->at;
    if(!b->complete&&available<8192)return 0;
    mp3dec_frame_info_t info={0};
    int samples=mp3dec_decode_frame(&d->decoder,b->data+d->at,(int)(available>16384?16384:available),out,&info);
    if(info.frame_bytes<0||(size_t)info.frame_bytes>available)return -2;
    if(!samples){
        if(!b->complete&&available<16384)return 0;
        if(!info.frame_bytes)return b->complete&&d->decoded?-1:-2;
        d->at+=(size_t)info.frame_bytes;
        if(d->at>=b->size)return d->decoded?-1:-2;
        return 0;
    }
    if(info.channels<1||info.channels>2||samples>1152||info.hz<8000||info.hz>48000||(d->hz&&info.hz!=d->hz))return -2;
    if(info.channels==2)for(int j=0;j<samples;j++)out[j]=(short)(((int)out[j*2]+out[j*2+1])/2);
    d->at+=info.frame_bytes;d->hz=info.hz;d->decoded=true;
    return samples;
}
#endif
enum { AUDIO_IDLE,AUDIO_REQUEST,AUDIO_PLAYING };
static struct {
    int phase;
    bool paused;
    char subject[72];
    u64 begun;
#ifdef __3DS__
    SpeechDecoder decoder;
    MediaBody body;
    short *pcm;ndspWaveBuf waves[4];
    bool dsp,eof;
    int slot,speed;
#endif
} speech;

static void speechStop(void){
#ifdef __3DS__
    if(speech.dsp){
        ndspChnWaveBufClear(0);ndspChnReset(0);ndspExit();
    }
    if(speech.pcm)linearFree(speech.pcm);
    mediaDiscard(&speech.body);
#endif
    memset(&speech,0,sizeof speech);
}
static void speechPause(void){
    if(speech.phase!=AUDIO_PLAYING)return;
    speech.paused=!speech.paused;
#ifdef __3DS__
    ndspChnSetPaused(0,speech.paused);
#endif
}
#ifdef __3DS__
static bool speechFail(const char *error){speechStop();COPY(status,error);return true;}
static bool speechDevice(void){
    if(R_FAILED(ndspInit()))return false;
    speech.dsp=true;speech.pcm=linearAlloc(4*MINIMP3_MAX_SAMPLES_PER_FRAME*sizeof(short));
    if(!speech.pcm)return false;
    mp3dec_init(&speech.decoder.decoder);
    ndspChnReset(0);ndspChnSetInterp(0,NDSP_INTERP_LINEAR);ndspChnSetFormat(0,NDSP_FORMAT_MONO_PCM16);
    float mix[12]={1.0f,1.0f};ndspChnSetMix(0,mix);return true;
}
#endif
static void speakMessage(const char *source,const char *label){
    if(!auNonblank(source)){strcpy(status,"No text to read");return;}
    speechStop();COPY(speech.subject,label);speech.begun=osGetTime();
#ifdef __3DS__
    if(!speechDevice()){speechFail("Audio unavailable. Check DSP firmware");return;}
    if(utf16Length(source)>32000){speechFail("Choose a shorter passage");return;}
    speech.speed=speechLocalSpeed?speechRate:100;
    json_t *args=json_pack("{s:s,s:s,s:s,s:s,s:f}","text",source,"model",speechModel,"voice",speechVoice,
                           "language",speechLanguage,"speed",speechLocalSpeed?1.0:speechRate/100.0);
    char *payload=json_dumps(args,JSON_COMPACT);json_decref(args);
    bool ok=payload&&mediaStart(&speech.body,voiceStreams[speechProvider],payload,16384);
    if(payload){memset(payload,0,strlen(payload));free(payload);}
    if(!ok){speechFail("Speech unavailable");return;}
    speech.phase=AUDIO_REQUEST;
#else
    (void)speechVoice;(void)speechLanguage;speech.phase=AUDIO_PLAYING;
#endif
}
static void playAttachment(MediaBody *b,const char *name){
    speechStop();COPY(speech.subject,name);
#ifdef __3DS__
    if(!speechDevice()){speechFail("Audio unavailable. Check DSP firmware");return;}
    speech.body=*b;memset(b,0,sizeof *b);
#else
    (void)b;
#endif
    speech.begun=osGetTime();speech.phase=AUDIO_PLAYING;
}
static bool speechTick(void){
    if(!speech.phase)return false;
#ifdef __3DS__
    MediaBody *b=&speech.body;
    /* Avoid retaining the whole recording or growing the receive buffer
       indefinitely while paused. Keep the undecoded tail between reads. */
    if(!b->complete&&speech.phase==AUDIO_PLAYING&&speech.decoder.at>=32768){
        b->size-=speech.decoder.at;
        memmove(b->data,b->data+speech.decoder.at,b->size);
        speech.decoder.at=0;b->data[b->size]=0;
    }
    if(!b->complete&&b->size>=196608)b->deadline=osGetTime()+45000;
    else if(!mediaStep(b))return speechFail(speech.phase==AUDIO_REQUEST?"Speech failed. Check host voices":"Audio transfer interrupted");
    if(speech.phase==AUDIO_REQUEST){
        if(!b->complete)return false;
        json_t *reply=b->size?json_loadb((char*)b->data,b->size,0,NULL):NULL;
        const char *token=str(reply,"token");
        char path[4097]="/api/voice/synthesis/audio?token=";
        size_t used=strlen(path);bool ok=*token!=0;
        for(const unsigned char *s=(const unsigned char*)token;ok&&*s;s++){
            if(used+4>=sizeof path){ok=false;break;}
            if((*s>='0'&&*s<='9')||(*s>='a'&&*s<='z')||(*s>='A'&&*s<='Z')||strchr("-._~",*s))path[used++]=*s;
            else{snprintf(path+used,4,"%%%02X",*s);used+=3;}
        }
        path[used]=0;json_decref(reply);
        ok=ok&&mediaStart(b,path,NULL,16u*1024*1024);memset(path,0,sizeof path);
        if(!ok)return speechFail("No speech stream available");
        speech.phase=AUDIO_PLAYING;return true;
    }
    if(speech.paused)return false;
    for(int j=0;!speech.eof&&j<4;j++){
        ndspWaveBuf *buf=&speech.waves[speech.slot];
        if(buf->status!=NDSP_WBUF_FREE&&buf->status!=NDSP_WBUF_DONE)break;
        short *pcm=speech.pcm+speech.slot*MINIMP3_MAX_SAMPLES_PER_FRAME;
        int n=speechFrame(&speech.decoder,b,pcm);
        if(n==-2)return speechFail("Unsupported MP3 stream");
        if(n<0){speech.eof=true;break;}
        if(!n)break;
        ndspChnSetRate(0,(float)speech.decoder.hz*(speech.speed?speech.speed:100)/100.0f);
        memset(buf,0,sizeof *buf);buf->data_vaddr=pcm;buf->nsamples=n;
        DSP_FlushDataCache(pcm,n*sizeof(short));ndspChnWaveBufAdd(0,buf);
        speech.slot=(speech.slot+1)%4;
    }
    if(speech.eof){
        for(int i=0;i<4;i++)if(speech.waves[i].status==NDSP_WBUF_PLAYING||speech.waves[i].status==NDSP_WBUF_QUEUED)return false;
        speechStop();return true;
    }
#else
    if(!speech.paused&&osGetTime()-speech.begun>30000){speechStop();return true;}
#endif
    return false;
}
