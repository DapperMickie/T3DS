#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef uint64_t u64;typedef int8_t s8;typedef int32_t s32;
typedef s32 Result;typedef u32 Handle;
#define BIT(n) (1U<<(n))
#define R_FAILED(r) ((r)<0)
#define R_SUCCEEDED(r) ((r)>=0)
typedef struct ConsoleFont{u8*gfx;u16 asciiOffset;u16 numChars;}ConsoleFont;
typedef struct PrintConsole{ConsoleFont font;u16*frameBuffer;}PrintConsole;
PrintConsole*consoleGetDefault(void);PrintConsole*consoleSelect(PrintConsole*);void consoleClear(void);
typedef struct{s8 left;u8 glyphWidth;u8 charWidth;}charWidthInfo_s;
typedef struct{u8 cellWidth,cellHeight,baselinePos,maxCharWidth;u32 sheetSize;u16 nSheets,sheetFmt,nRows,nLines,sheetWidth,sheetHeight;u8*sheetData;}TGLP_s;
typedef struct CWDH_s CWDH_s;typedef struct CMAP_s CMAP_s;
typedef struct{u32 signature,sectionSize;u8 fontType,lineFeed;u16 alterCharIndex;charWidthInfo_s defaultWidth;u8 encoding;TGLP_s*tglp;CWDH_s*cwdh;CMAP_s*cmap;u8 height,width,ascent,padding;}FINF_s;
typedef struct{u32 signature;u16 endianness,headerSize;u32 version,fileSize,nBlocks;FINF_s finf;}CFNT_s;
Result fontEnsureMapped(void);
static inline CFNT_s*fontGetSystemFont(void){extern CFNT_s*g_sharedFont;if(!g_sharedFont)fontEnsureMapped();return g_sharedFont;}
int fontGlyphIndexFromCodePoint(CFNT_s*,u32);charWidthInfo_s*fontGetCharWidthInfo(CFNT_s*,int);
u64 osGetTime(void);void svcSleepThread(int64_t);
typedef struct{int x;}SwkbdState;
enum{SWKBD_TYPE_NORMAL,SWKBD_BUTTON_LEFT,SWKBD_BUTTON_MIDDLE,SWKBD_BUTTON_RIGHT};
void swkbdInit(SwkbdState*,int,int,int);void swkbdSetHintText(SwkbdState*,const char*);void swkbdSetInitialText(SwkbdState*,const char*);
void swkbdSetButton(SwkbdState*,int,const char*,bool);int swkbdInputText(SwkbdState*,char*,size_t);
enum{KEY_A=BIT(0),KEY_B=BIT(1),KEY_SELECT=BIT(2),KEY_START=BIT(3),KEY_DRIGHT=BIT(4),KEY_DLEFT=BIT(5),KEY_DUP=BIT(6),KEY_DDOWN=BIT(7),KEY_R=BIT(8),KEY_L=BIT(9),KEY_X=BIT(10),KEY_Y=BIT(11),KEY_ZL=BIT(14),KEY_ZR=BIT(15),KEY_TOUCH=BIT(20),KEY_CSTICK_RIGHT=BIT(24),KEY_CSTICK_LEFT=BIT(25),KEY_CSTICK_UP=BIT(26),KEY_CSTICK_DOWN=BIT(27),KEY_CPAD_RIGHT=BIT(28),KEY_CPAD_LEFT=BIT(29),KEY_CPAD_UP=BIT(30),KEY_CPAD_DOWN=BIT(31)};
typedef struct{u16 px,py;}touchPosition;
void hidScanInput(void);u32 hidKeysDown(void);u32 hidKeysDownRepeat(void);u32 hidKeysHeld(void);u32 hidKeysUp(void);void hidTouchRead(touchPosition*);void hidSetRepeatParameters(u32,u32);
enum{GFX_TOP,GFX_BOTTOM};enum{GFX_LEFT};enum{GSP_RGB565_OES=2};
void gfxInit(int,int,bool);void gfxExit(void);void gfxSetDoubleBuffering(int,bool);u8*gfxGetFramebuffer(int,int,u16*,u16*);void gfxFlushBuffers(void);void gfxSwapBuffers(void);void gspWaitForVBlank(void);bool aptMainLoop(void);
Result socInit(u32*,u32);Result socExit(void);Result sslcInit(Handle);void sslcExit(void);Result sslcGenerateRandomData(u8*,u32);
