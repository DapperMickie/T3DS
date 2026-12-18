#include <3ds.h>
#include <ts3ds.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>

unsigned int __stacksize__ = 256 * 1024;

#define DIR3 "sdmc:/3ds/T3DS/"
#define CYAN "\x1b[36m"
#define WHITE "\x1b[37m"
#define GREEN "\x1b[32m"
#define ROWS 25
typedef struct { char name[15], ip[16], key[65]; unsigned port; } Host;
static Host hosts[8];
static int count, current, selected, total, scroll, lines;
static char ids[32][37], titles[32][37], reply[12001], page[12001], auth[512];
static PrintConsole top, bottom;
static ts3ds *node;
static bool reading;

static void notice(const char *s) {
    consoleSelect(&bottom);
    consoleClear();
    printf(CYAN "\n  T3DS   /   TAILSCALE\n\n" WHITE "  %.240s\n", s);
    gfxFlushBuffers();
    gfxSwapBuffers();
    gspWaitForVBlank();
}

static bool transfer(ts3ds_conn *conn, void *data, size_t size, bool writing) {
    char *p = data;
    u64 deadline = osGetTime() + 85000;
    while (size && osGetTime() < deadline) {
        ts3ds_poll(node);
        ssize_t n = writing ? ts3ds_conn_write(conn,p,size) : ts3ds_conn_read(conn,p,size);
        if (n == TS3DS_ERR_AGAIN) { svcSleepThread(3000000); continue; }
        if (n <= 0) return false;
        size -= n;
        p += n;
    }
    return size == 0;
}

static bool request(const char *op, const char *args) {
    Host *h = &hosts[current];
    notice("Connecting... Please wait.");
    char msg[800];
    int len = snprintf(msg,sizeof msg,"%s %s%s\n",h->key,op,args);
    ts3ds_conn *c = NULL;
    if (ts3ds_dial_tcp(node,h->ip,h->port,&c) != TS3DS_OK) {
        notice(ts3ds_last_error(node));
        return false;
    }
    u32 size = 0;
    bool ok = transfer(c,msg,len,true) && transfer(c,&size,4,false);
    size = ntohl(size);
    ok = ok && size && size < sizeof reply && transfer(c,reply,size,false);
    ts3ds_conn_close(c);
    if (!ok) { notice("Connection lost. Check T3 before retrying. Y reloads."); return false; }
    reply[size] = 0;
    return true;
}

static void draw(void) {
    consoleSelect(&top);
    consoleClear();
    printf(CYAN " T3DS   /   %-14s" WHITE "   %s\n\n",hosts[current].name,
           reading ? "MESSAGES" : "THREADS");
    if (reading) {
        const char *p = page;
        for (int i=0; p && i<scroll+ROWS; i++) {
            const char *end = strchr(p,'\n');
            if (i>=scroll) printf(" %.*s\n",end ? (int)(end-p) : 48,p);
            p = end ? end+1 : NULL;
        }
        printf(CYAN "\x1b[28;1H Line %d / %d" WHITE,scroll+1,lines);
    } else {
        for (int i=selected/ROWS*ROWS;i<total && i<selected/ROWS*ROWS+ROWS;i++)
            printf("%s %s %s\n" WHITE,i==selected ? GREEN : WHITE,i==selected ? ">" : " ",titles[i]);
    }
    notice(hosts[current].ip);
    printf("\n  L / R    Switch device\n  D-pad    Navigate\n  Y        Refresh\n");
    if (reading) printf("  X        Write message\n  B        Thread list\n\n  %.36s\n",titles[selected]);
    else printf("  A        Open thread\n");
    printf("\n  START    Exit\n");
}

static void reload(void) {
    if (reading) {
        if (!request("show ",ids[selected])) return;
        strcpy(page,reply);
        lines = 1;
        for (char *p=page;*p;p++) lines += *p=='\n';
        scroll = lines>ROWS ? lines-ROWS : 0;
    } else {
        total = selected = 0;
        if (!request("list","")) return;
        if (strlen(reply)<37 || reply[36]!=' ') { notice(reply); return; }
        for (char *s=strtok(reply,"\n");s && total<32;s=strtok(NULL,"\n")) {
            if (strlen(s)<37) continue;
            memcpy(ids[total],s,36);
            snprintf(titles[total++],37,"%.36s",s+37);
        }
    }
    draw();
}

static void compose(void) {
    SwkbdState kb;
    char text[513], args[560];
    swkbdInit(&kb,SWKBD_TYPE_NORMAL,2,256);
    swkbdSetHintText(&kb,"Send to this T3 thread");
    swkbdSetButton(&kb,SWKBD_BUTTON_RIGHT,"Send",true);
    if (swkbdInputText(&kb,text,sizeof text)!=SWKBD_BUTTON_RIGHT || !*text) return;
    for (char *p=text;*p;p++) if (*p=='\n' || *p=='\r') *p=' ';
    snprintf(args,sizeof args,"%s %s",ids[selected],text);
    if (request("send ",args)) notice(reply);
}

static bool setup(void) {
    FILE *f = fopen(DIR3 "hosts.cfg","r");
    char line[256];
    while (f && count<8 && fgets(line,sizeof line,f)) {
        Host *h = &hosts[count];
        struct in_addr addr;
        if (sscanf(line,"%14s %15s %u %64[0-9a-f]",h->name,h->ip,&h->port,h->key)==4 &&
            strlen(h->key)==64 && h->port && h->port<=65535 && inet_aton(h->ip,&addr) &&
            (ntohl(addr.s_addr)>>22)==401) count++;
    }
    if (f) fclose(f);
    if (!count) { notice("Missing or invalid /3ds/T3DS/hosts.cfg"); return false; }
    f = fopen(DIR3 "auth.key","r");
    if (f) { if (fgets(auth,sizeof auth,f)) auth[strcspn(auth,"\r\n")]=0; fclose(f); }
    ts3ds_config cfg;
    ts3ds_config_init(&cfg);
    cfg.hostname="t3ds";
    cfg.state_path=DIR3 "node.state";
    cfg.auth_key=*auth ? auth : NULL;
    notice("Joining tailnet...");
    node=ts3ds_new(&cfg);
    if (!node || ts3ds_up(node)!=TS3DS_OK) {
        notice(node ? ts3ds_last_error(node) : "Check Tailscale registration.");
        return false;
    }
    memset(auth,0,sizeof auth);
    return true;
}

int main(void) {
    gfxInitDefault();
    consoleInit(GFX_TOP,&top);
    consoleInit(GFX_BOTTOM,&bottom);
    void *buf=memalign(4096,1<<20);
    bool net=buf && R_SUCCEEDED(socInit(buf,1<<20));
    if (!net) notice("Network initialization failed.");
    bool ready=net && setup();
    if (ready) reload();
    hidSetRepeatParameters(20,4);
    while (aptMainLoop()) {
        hidScanInput();
        u32 k=hidKeysDown() | (hidKeysDownRepeat() & (KEY_DUP|KEY_DDOWN|KEY_DLEFT|KEY_DRIGHT));
        if (k & KEY_START) break;
        if (ready) {
            ts3ds_poll(node);
            if (k & (KEY_L|KEY_R)) {
                current=(current+count+((k&KEY_R)?1:-1))%count;
                reading=false; total=selected=0; draw(); reload();
            } else if (k & KEY_Y) reload();
            else if (reading && (k&KEY_B)) { reading=false; draw(); }
            else if (reading && (k&KEY_X)) compose();
            else if (!reading && total && (k&KEY_A)) {
                reading=true; page[0]=0; lines=1; scroll=0; draw(); reload();
            } else if (k & (KEY_DUP|KEY_DDOWN|KEY_DLEFT|KEY_DRIGHT)) {
                int delta=(k&KEY_UP)?-1:(k&KEY_DOWN)?1:(k&KEY_LEFT)?-ROWS:ROWS;
                int *pos=reading?&scroll:&selected;
                int max=reading?lines-ROWS:total-1;
                *pos+=delta;
                if (*pos>max) *pos=max;
                if (*pos<0) *pos=0;
                draw();
            }
        }
        gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
    }
    if (node) ts3ds_close(node);
    if (net) socExit();
    free(buf);
    gfxExit();
    return 0;
}


