#include "desktop.h"
#include "stdlib.h"

// ── Global state ───────────────────────────────────────────────────────────
u16 gBackBuf[SCREEN_W * SCREEN_H];
Window gWindows[MAX_WINDOWS];
int gFocusedWin = -1;
int gMouseX = 40, gMouseY = 12;
u8  gMouseButtons = 0;
char gLastKey = 0;

// ── Render primitives ──────────────────────────────────────────────────────
void RenderClear(u8 attr) {
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++)
        gBackBuf[i] = MAKE_CELL(' ', attr);
}

void RenderChar(int x, int y, char ch, u8 attr) {
    if (x < 0 || x >= SCREEN_W || y < 0 || y >= SCREEN_H) return;
    gBackBuf[y * SCREEN_W + x] = MAKE_CELL(ch, attr);
}

void RenderStr(int x, int y, const char* s, u8 attr) {
    for (int i = 0; s[i] && x + i < SCREEN_W; i++)
        RenderChar(x + i, y, s[i], attr);
}

void RenderHLine(int x, int y, int len, char ch, u8 attr) {
    for (int i = 0; i < len; i++) RenderChar(x + i, y, ch, attr);
}

void RenderVLine(int x, int y, int len, char ch, u8 attr) {
    for (int i = 0; i < len; i++) RenderChar(x, y + i, ch, attr);
}

void RenderBox(int x, int y, int w, int h, u8 border_attr, u8 fill_attr) {
    for (int row = y + 1; row < y + h - 1; row++)
        RenderHLine(x + 1, row, w - 2, ' ', fill_attr);
    RenderChar(x,         y,         0xDA, border_attr);
    RenderChar(x + w - 1, y,         0xBF, border_attr);
    RenderChar(x,         y + h - 1, 0xC0, border_attr);
    RenderChar(x + w - 1, y + h - 1, 0xD9, border_attr);
    RenderHLine(x + 1, y,         w - 2, 0xC4, border_attr);
    RenderHLine(x + 1, y + h - 1, w - 2, 0xC4, border_attr);
    RenderVLine(x,         y + 1, h - 2, 0xB3, border_attr);
    RenderVLine(x + w - 1, y + 1, h - 2, 0xB3, border_attr);
}

void RenderFlush() {
    VgaWrite((unsigned short*)gBackBuf, 0, SCREEN_W * SCREEN_H);
}

// ── Window Manager ─────────────────────────────────────────────────────────

int WmCreateWindow(int x, int y, int w, int h, const char* title) {
    for (int i = 0; i < MAX_WINDOWS; i++) {
        if (!gWindows[i].active) {
            gWindows[i].active = 1;
            gWindows[i].x = x;
            gWindows[i].y = y;
            gWindows[i].w = w;
            gWindows[i].h = h;
            gWindows[i].focused = 0;
            gWindows[i].minimized = 0;
            gWindows[i].outbuf_len = 0;
            gWindows[i].inbuf_len = 0;
            gWindows[i].child_pid = -1;
            gWindows[i].scroll = 0;
            for (int j = 0; j < 31 && title[j]; j++)
                gWindows[i].title[j] = title[j];
            gWindows[i].title[31] = 0;
            WmFocusWindow(i);
            return i;
        }
    }
    return -1;
}

void WmCloseWindow(int idx) {
    if (idx < 0 || idx >= MAX_WINDOWS) return;
    gWindows[idx].active = 0;
    if (gFocusedWin == idx) gFocusedWin = -1;
}

void WmFocusWindow(int idx) {
    if (gFocusedWin >= 0 && gFocusedWin < MAX_WINDOWS)
        gWindows[gFocusedWin].focused = 0;
    gFocusedWin = idx;
    if (idx >= 0) gWindows[idx].focused = 1;
}

void WmMoveWindow(int idx, int dx, int dy) {
    if (idx < 0 || idx >= MAX_WINDOWS || !gWindows[idx].active) return;
    int nx = gWindows[idx].x + dx;
    int ny = gWindows[idx].y + dy;
    if (nx < 0) nx = 0;
    if (ny < DESKTOP_Y1) ny = DESKTOP_Y1;
    if (nx + gWindows[idx].w > SCREEN_W) nx = SCREEN_W - gWindows[idx].w;
    if (ny + gWindows[idx].h > DESKTOP_Y2 + 1) ny = DESKTOP_Y2 + 1 - gWindows[idx].h;
    gWindows[idx].x = nx;
    gWindows[idx].y = ny;
}

static void WmRenderWindow(int idx) {
    Window* w = &gWindows[idx];
    if (!w->active || w->minimized) return;
    u8 border_attr = w->focused
        ? MAKE_ATTR(COLOR_BLUE, COLOR_WHITE)
        : MAKE_ATTR(COLOR_BLACK, COLOR_GRAY);
    u8 fill_attr = MAKE_ATTR(COLOR_BLACK, COLOR_WHITE);

    RenderBox(w->x, w->y, w->w, w->h, border_attr, fill_attr);

    int title_len = 0;
    while (w->title[title_len]) title_len++;
    int tx = w->x + 1 + (w->w - 2 - title_len) / 2;
    if (tx < w->x + 1) tx = w->x + 1;
    RenderStr(tx, w->y, w->title, border_attr);

    int bx = w->x + w->w - 10;
    if (bx > w->x + 1) {
        RenderStr(bx, w->y, "[_][O][X]", border_attr);
    }

    int cx = w->x + 1;
    int cy = w->y + 1;
    int cw = w->w - 2;
    int ch_h = w->h - 2;
    int col = 0, row = 0;
    for (int i = 0; i < w->outbuf_len && row < ch_h; i++) {
        char c = w->outbuf[i];
        if (c == '\n') { col = 0; row++; continue; }
        if (col < cw) RenderChar(cx + col, cy + row, c, fill_attr);
        col++;
        if (col >= cw) { col = 0; row++; }
    }
}

void WmRenderAll() {
    for (int i = 0; i < MAX_WINDOWS; i++)
        WmRenderWindow(i);
}

// ── UI Components ─────────────────────────────────────────────────────────

static const int ICON_X[]     = { 3,  3,  3 };
static const int ICON_Y[]     = { 3,  7, 11 };
static const char* ICON_LBL[] = { "Files", "Shell", "SysInfo" };
static const char* ICON_CH[]  = { "[F]",   "[T]",   "[S]" };
#define ICON_COUNT 3

static void RenderMenubar() {
    u8 attr = MAKE_ATTR(COLOR_BLUE, COLOR_WHITE);
    RenderHLine(0, 0, SCREEN_W, ' ', attr);
    RenderStr(1, 0, "GOS  [Apps] [System]", attr);
    u32 t = GetTime() / 1000;
    u32 ss = t % 60; t /= 60;
    u32 mm = t % 60; t /= 60;
    u32 hh = t % 24;
    char clk[9];
    clk[0] = '0' + (char)(hh / 10); clk[1] = '0' + (char)(hh % 10);
    clk[2] = ':';
    clk[3] = '0' + (char)(mm / 10); clk[4] = '0' + (char)(mm % 10);
    clk[5] = ':';
    clk[6] = '0' + (char)(ss / 10); clk[7] = '0' + (char)(ss % 10);
    clk[8] = 0;
    RenderStr(SCREEN_W - 9, 0, clk, attr);
}

static void RenderTaskbar() {
    u8 attr  = MAKE_ATTR(COLOR_BLUE, COLOR_WHITE);
    u8 wattr = MAKE_ATTR(COLOR_CYAN, COLOR_WHITE);
    RenderHLine(0, SCREEN_H - 1, SCREEN_W, ' ', attr);
    RenderStr(0, SCREEN_H - 1, "[>START]", attr);
    int x = 10;
    for (int i = 0; i < MAX_WINDOWS && x < SCREEN_W - 14; i++) {
        if (gWindows[i].active) {
            u8 a = gWindows[i].focused ? wattr : attr;
            RenderChar(x, SCREEN_H - 1, '[', a); x++;
            for (int j = 0; gWindows[i].title[j] && x < SCREEN_W - 14; j++, x++)
                RenderChar(x, SCREEN_H - 1, gWindows[i].title[j], a);
            RenderChar(x, SCREEN_H - 1, ']', a); x += 2;
        }
    }
    char mx[3], my[3];
    mx[0] = '0' + (char)(gMouseX / 10); mx[1] = '0' + (char)(gMouseX % 10); mx[2] = 0;
    my[0] = '0' + (char)(gMouseY / 10); my[1] = '0' + (char)(gMouseY % 10); my[2] = 0;
    RenderStr(SCREEN_W - 7, SCREEN_H - 1, "X:", attr);
    RenderStr(SCREEN_W - 5, SCREEN_H - 1, mx, attr);
    RenderStr(SCREEN_W - 3, SCREEN_H - 1, my, attr);
}

static void RenderIcons() {
    u8 iattr = MAKE_ATTR(COLOR_BLACK, COLOR_LIGHT_GREEN);
    u8 lattr = MAKE_ATTR(COLOR_BLACK, COLOR_WHITE);
    for (int i = 0; i < ICON_COUNT; i++) {
        RenderStr(ICON_X[i], ICON_Y[i],     ICON_CH[i],  iattr);
        RenderStr(ICON_X[i], ICON_Y[i] + 1, ICON_LBL[i], lattr);
    }
}

static void RenderMouseCursor() {
    if (gMouseX < 0 || gMouseX >= SCREEN_W || gMouseY < 0 || gMouseY >= SCREEN_H) return;
    int idx = gMouseY * SCREEN_W + gMouseX;
    u16 cell = gBackBuf[idx];
    u8 attr = (u8)(cell >> 8);
    u8 inv = (u8)(((attr & 0x0F) << 4) | ((attr >> 4) & 0x0F));
    gBackBuf[idx] = (cell & 0x00FF) | ((u16)inv << 8);
}

static int gStartMenuOpen = 0;

static void RenderStartMenu() {
    if (!gStartMenuOpen) return;
    u8 attr = MAKE_ATTR(COLOR_CYAN, COLOR_WHITE);
    int x = 0, y = SCREEN_H - 7;
    RenderBox(x, y, 14, 6, attr, attr);
    RenderStr(x + 1, y + 1, "> Terminal", attr);
    RenderStr(x + 1, y + 2, "> Files   ", attr);
    RenderStr(x + 1, y + 3, "> SysInfo ", attr);
    RenderHLine(x + 1, y + 4, 12, '-', MAKE_ATTR(COLOR_WHITE, COLOR_BLACK));
    RenderStr(x + 1, y + 4, "> Shutdown", attr);
}

// ── Application Launchers ─────────────────────────────────────────────────

extern void gshell();
extern void filemanager();

static void LaunchTerminal() {
    int idx = WmCreateWindow(10, 4, 50, 14, "Terminal");
    if (idx < 0) return;
    u32 pid = Fork();
    if (pid == 0) {
        shell();
        Exit(0);
    }
    gWindows[idx].child_pid = (int)pid;
    const char* msg = "gshell started\n";
    for (int i = 0; msg[i] && gWindows[idx].outbuf_len < WIN_BUF_W * WIN_BUF_H; i++)
        gWindows[idx].outbuf[gWindows[idx].outbuf_len++] = msg[i];
}

static void LaunchFileManager() {
    int idx = WmCreateWindow(5, 3, 55, 16, "Files");
    if (idx < 0) return;
    u32 pid = Fork();
    if (pid == 0) {
        filemanager();
        Exit(0);
    }
    gWindows[idx].child_pid = (int)pid;
}

static void LaunchSysInfo() {
    int idx = WmCreateWindow(20, 5, 40, 12, "System Info");
    if (idx < 0) return;
    gWindows[idx].child_pid = -1;
    const char* msg = "GOS System Info\n---------------\n";
    for (int i = 0; msg[i] && gWindows[idx].outbuf_len < WIN_BUF_W * WIN_BUF_H; i++)
        gWindows[idx].outbuf[gWindows[idx].outbuf_len++] = msg[i];
}

// ── Input Handling ─────────────────────────────────────────────────────────

static int gDragging = -1;
static int gDragOffX = 0, gDragOffY = 0;

static int HitTest(int x, int y) {
    for (int i = MAX_WINDOWS - 1; i >= 0; i--) {
        Window* w = &gWindows[i];
        if (!w->active || w->minimized) continue;
        if (x >= w->x && x < w->x + w->w && y >= w->y && y < w->y + w->h)
            return i;
    }
    return -1;
}

static void HandleMouseClick(int x, int y, u8 buttons) {
    if (y == SCREEN_H - 1 && x < 8) {
        gStartMenuOpen = !gStartMenuOpen;
        return;
    }
    if (gStartMenuOpen) {
        int my = SCREEN_H - 7;
        if (x >= 1 && x <= 12) {
            if (y == my + 1) { LaunchTerminal();    gStartMenuOpen = 0; return; }
            if (y == my + 2) { LaunchFileManager(); gStartMenuOpen = 0; return; }
            if (y == my + 3) { LaunchSysInfo();     gStartMenuOpen = 0; return; }
            if (y == my + 4) { Exit(0); }
        }
        gStartMenuOpen = 0;
        return;
    }
    for (int i = 0; i < ICON_COUNT; i++) {
        if (x >= ICON_X[i] && x < ICON_X[i] + 3 && y == ICON_Y[i]) {
            if (i == 0) LaunchFileManager();
            if (i == 1) LaunchTerminal();
            if (i == 2) LaunchSysInfo();
            return;
        }
    }
    int idx = HitTest(x, y);
    if (idx >= 0) {
        Window* w = &gWindows[idx];
        WmFocusWindow(idx);
        if (y == w->y && x == w->x + w->w - 2) { WmCloseWindow(idx); return; }
        if (y == w->y && x >= w->x + w->w - 8 && x <= w->x + w->w - 7) { w->minimized = 1; return; }
        if (y == w->y && (buttons & 0x01)) {
            gDragging = idx;
            gDragOffX = x - w->x;
            gDragOffY = y - w->y;
        }
    } else {
        WmFocusWindow(-1);
    }
    (void)gDragOffX; (void)gDragOffY;
}

// ── Desktop Tick ───────────────────────────────────────────────────────────

void DesktopTick() {
    MouseEvent me;
    while (ReadMouseSyscall(&me)) {
        gMouseX += me.dx;
        gMouseY -= me.dy;
        if (gMouseX < 0) gMouseX = 0;
        if (gMouseX >= SCREEN_W) gMouseX = SCREEN_W - 1;
        if (gMouseY < 1) gMouseY = 1;
        if (gMouseY >= SCREEN_H) gMouseY = SCREEN_H - 1;  // ← 改成 24,允许到达任务栏
        // (gMouseY > DESKTOP_Y2) gMouseY = DESKTOP_Y2;

        u8 prev = gMouseButtons;
        gMouseButtons = me.buttons;

        if ((gMouseButtons & 0x01) && !(prev & 0x01))
            HandleMouseClick(gMouseX, gMouseY, gMouseButtons);
        if (!(gMouseButtons & 0x01))
            gDragging = -1;
        if (gDragging >= 0 && (gMouseButtons & 0x01))
            WmMoveWindow(gDragging, me.dx, -me.dy);
    }

    

    RenderClear(MAKE_ATTR(COLOR_BLACK, COLOR_DARK_GRAY));
    RenderMenubar();
    RenderIcons();
    WmRenderAll();
    RenderTaskbar();
    RenderStartMenu();
    RenderMouseCursor();
    RenderFlush();
}

// ── Entry Point ────────────────────────────────────────────────────────────

void desktop() {
    int i;
    for (i = 0; i < MAX_WINDOWS; i++) gWindows[i].active = 0;
    gFocusedWin = -1;
    gMouseX = 40; gMouseY = 12;
    gMouseButtons = 0;
    gStartMenuOpen = 0;
    gDragging = -1;
    
    while (1) {
        DesktopTick();
        Yield();
    }
}
