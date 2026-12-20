/* Colors in RGB565. A single palette drives both LCDs. */
static const u16 themeColors[4][15]={
    {0x0862,0x1082,0x2105,0x3187,0x2946,0xffdf,0xc63a,0xa516,0x9d3f,0x4ef0,0xfde4,0xfb8e,0x2968,0x4eb6,0x2948},
    {0x0083,0x08c4,0x1127,0x19a9,0x220a,0xefff,0xb67b,0x9578,0x56bd,0x6712,0xfe4c,0xfc11,0x11a8,0x6717,0x11c9},
    {0xffdf,0xf79e,0xe75d,0xd6dc,0xc65a,0x1083,0x31c9,0x52ed,0x3a35,0x1387,0x9280,0xb106,0xe73e,0x0b2a,0xd6ff},
    {0x0000,0x0000,0x18e3,0x31a6,0x630c,0xffff,0xef7d,0xce59,0xfecc,0x77f2,0xfd66,0xfc92,0x2126,0x77fd,0x3983}
};
#define BG (themeColors[prefs.theme][0])
#define DRAWER (themeColors[prefs.theme][1])
#define PANEL (themeColors[prefs.theme][2])
#define RAISED (themeColors[prefs.theme][3])
#define LINE (themeColors[prefs.theme][4])
#define INK (themeColors[prefs.theme][5])
#define SOFT (themeColors[prefs.theme][6])
#define MUTED (themeColors[prefs.theme][7])
#define ACCENT (themeColors[prefs.theme][8])
#define GREEN (themeColors[prefs.theme][9])
#define AMBER (themeColors[prefs.theme][10])
#define RED (themeColors[prefs.theme][11])
#define BUBBLE (themeColors[prefs.theme][12])
#define TEAL (themeColors[prefs.theme][13])
#define SELECTED (themeColors[prefs.theme][14])
