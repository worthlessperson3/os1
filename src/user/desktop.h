#pragma once
#include "../kernel/user_lib/mod.h"

// Screen dimensions
#define SCREEN_W  80
#define SCREEN_H  25
#define DESKTOP_Y1 1
#define DESKTOP_Y2 23

// Colors
#define COLOR_BLACK        0
#define COLOR_BLUE         1
#define COLOR_GREEN        2
#define COLOR_CYAN         3
#define COLOR_RED          4
#define COLOR_MAGENTA      5
#define COLOR_BROWN        6
#define COLOR_GRAY         7
#define COLOR_DARK_GRAY    8
#define COLOR_LIGHT_BLUE   9
#define COLOR_LIGHT_GREEN  10
#define COLOR_LIGHT_CYAN   11
#define COLOR_LIGHT_RED    12
#define COLOR_PINK         13
#define COLOR_YELLOW       14
#define COLOR_WHITE        15

#define MAKE_ATTR(bg, fg)   ((u8)(((bg) << 4) | (fg)))
#define MAKE_CELL(ch, attr) ((u16)(((u16)(attr) << 8) | (u8)(ch)))

// Back-buffer
extern u16 gBackBuf[SCREEN_W * SCREEN_H];

// Render primitives
void RenderClear(u8 attr);
void RenderChar(int x, int y, char ch, u8 attr);
void RenderStr(int x, int y, const char* s, u8 attr);
void RenderHLine(int x, int y, int len, char ch, u8 attr);
void RenderVLine(int x, int y, int len, char ch, u8 attr);
void RenderBox(int x, int y, int w, int h, u8 border_attr, u8 fill_attr);
void RenderFlush();

// Window system
#define MAX_WINDOWS 8
#define WIN_BUF_W   60
#define WIN_BUF_H   20

typedef struct {
    int x, y, w, h;
    char title[32];
    int focused;
    int minimized;
    int active;
    char outbuf[WIN_BUF_W * WIN_BUF_H];
    int outbuf_len;
    char inbuf[256];
    int inbuf_len;
    int child_pid;
    int scroll;
} Window;

extern Window gWindows[MAX_WINDOWS];
extern int gFocusedWin;

// Window manager
int  WmCreateWindow(int x, int y, int w, int h, const char* title);
void WmCloseWindow(int idx);
void WmFocusWindow(int idx);
void WmMoveWindow(int idx, int dx, int dy);
void WmRenderAll();

// Mouse state
extern int gMouseX, gMouseY;
extern u8 gMouseButtons;

// Keyboard input
extern char gLastKey;

// Desktop loop tick
void DesktopTick();
