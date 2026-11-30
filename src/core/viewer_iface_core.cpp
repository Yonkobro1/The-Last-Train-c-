#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "viewer_iface.h"
#include "level.h"
#include "logger.h"
#include "physics.h"
#include "simulator.h"
#include "switches.h"
#include "util.h"

// ============================================================================
// Color Palette (Soft Lavender, Crisp White, Warm Plum, Emerald, Coral, Gold)
// ============================================================================
static const COLORREF CLR_BG_LAVENDER  = RGB(0xF4, 0xF0, 0xFA);
static const COLORREF CLR_CARD_WHITE   = RGB(0xFF, 0xFF, 0xFF);
static const COLORREF CLR_CARD_CREAM   = RGB(0xFC, 0xFA, 0xFF);
static const COLORREF CLR_CARD_PLAYER  = RGB(0xFF, 0xF8, 0xE6);
static const COLORREF CLR_CARD_REACH   = RGB(0xEE, 0xFA, 0xF4);
static const COLORREF CLR_CARD_INSP    = RGB(0xF7, 0xF3, 0xFC);
static const COLORREF CLR_HEADER_PLUM  = RGB(0x4A, 0x2C, 0x6B);
static const COLORREF CLR_PLUM_DARK    = RGB(0x36, 0x1E, 0x52);
static const COLORREF CLR_PLUM_SOFT    = RGB(0x73, 0x52, 0x99);
static const COLORREF CLR_BORDER_LILAC = RGB(0xD8, 0xCE, 0xEA);
static const COLORREF CLR_EMERALD      = RGB(0x1E, 0x8E, 0x5A);
static const COLORREF CLR_EMERALD_BG   = RGB(0xE6, 0xF6, 0xEE);
static const COLORREF CLR_CORAL        = RGB(0xD9, 0x38, 0x48);
static const COLORREF CLR_CORAL_BG     = RGB(0xFC, 0xEA, 0xEC);
static const COLORREF CLR_GOLD         = RGB(0xE5, 0xA9, 0x3C);
static const COLORREF CLR_GOLD_BG      = RGB(0xFD, 0xF3, 0xDC);
static const COLORREF CLR_AMBER_TEXT   = RGB(0x96, 0x62, 0x0B);
static const COLORREF CLR_TEAL_WINDOW  = RGB(0x2B, 0x8A, 0x9E);
static const COLORREF CLR_TEAL_BG      = RGB(0xE7, 0xF5, 0xF8);
static const COLORREF CLR_CYAN_KEY     = RGB(0x4E, 0xC3, 0xD8);
static const COLORREF CLR_VIOLET_STAIR = RGB(0x7C, 0x4D, 0xFF);
static const COLORREF CLR_VIOLET_BG    = RGB(0xF0, 0xEA, 0xFF);
static const COLORREF CLR_TEXT_MAIN    = RGB(0x2B, 0x1F, 0x3A);
static const COLORREF CLR_TEXT_MUTED   = RGB(0x6D, 0x60, 0x7E);
static const COLORREF CLR_TRACK_GRAY   = RGB(0xEA, 0xE3, 0xF5);
static const COLORREF CLR_BTN_BG       = RGB(0xF3, 0xED, 0xFA);
static const COLORREF CLR_BTN_HOVER    = RGB(0xE5, 0xD9, 0xF5);
static const COLORREF CLR_SKIN_TONE    = RGB(0xFA, 0xD6, 0xB8);
static const COLORREF CLR_CAT_AMBER    = RGB(0xF2, 0xB4, 0x5A);
static const COLORREF CLR_CAT_PINK     = RGB(0xF4, 0x8F, 0xA8);
static const COLORREF CLR_DANGER_BG    = RGB(58, 18, 26);
static const COLORREF CLR_DANGER_PANEL = RGB(238, 206, 214);
static const COLORREF CLR_DANGER_ROOM  = RGB(245, 214, 222);
static const COLORREF CLR_DANGER_BORD  = RGB(196, 56, 72);
static const COLORREF CLR_DANGER_HDR   = RGB(92, 24, 40);
static const COLORREF CLR_VIGNETTE_RED = RGB(205, 24, 40);

// ============================================================================
// Button & Modal Action Constants
// ============================================================================
static const int BTN_KIND_NORMAL  = 0;
static const int BTN_KIND_PRIMARY = 1;
static const int BTN_KIND_EMERALD = 2;
static const int BTN_KIND_GOLD    = 3;
static const int BTN_KIND_CORAL   = 4;

static const int MODAL_ACT_CLOSE_EXIT = 1;
static const int MODAL_ACT_LOAD_SAVE  = 2;
static const int MODAL_ACT_NEW_GAME   = 3;
static const int MODAL_ACT_CLOSE_HELP = 4;

static const int MAX_UI_BTNS            = 20;
static const int MAX_CMD_HIST           = 32;
static const int MAX_LOG_LINES          = 3;
static const int UI_INVENTORY_DISPLAY_CAP = (MAX_INVENTORY > 12) ? 12 : MAX_INVENTORY;
static const int IDC_CMD_EDIT           = 1001;
static const UINT_PTR TIMER_DANGER_PULSE = 1;

// ============================================================================
// Procedural Global GUI State (Zero Classes / Structs / STL Containers)
// ============================================================================
static HWND    g_hwnd         = nullptr;
static HWND    g_hEdit        = nullptr;
static WNDPROC g_origEditProc = nullptr;

// Offscreen 32-bit DIBSection buffer for flicker-free double-buffered rendering
static HDC     g_bufDC     = nullptr;
static HBITMAP g_bufBmp    = nullptr;
static HBITMAP g_bufOldBmp = nullptr;
static DWORD*  g_bufBits   = nullptr;
static int     g_bufW      = 0;
static int     g_bufH      = 0;

// Cached GDI fonts
static HFONT g_fontTitle     = nullptr;
static HFONT g_fontSubtitle  = nullptr;
static HFONT g_fontSection   = nullptr;
static HFONT g_fontBold      = nullptr;
static HFONT g_fontBody      = nullptr;
static HFONT g_fontSmall     = nullptr;
static HFONT g_fontSmallBold = nullptr;
static HFONT g_fontTiny      = nullptr;
static HFONT g_fontMono      = nullptr;
static HFONT g_fontBigScore  = nullptr;

// Session paths & overlay state
static char g_guiSavePath[256]    = "./out/savegame.txt";
static char g_guiSummaryPath[256] = "./out/game_summary.txt";
static bool g_summaryWritten      = false;
static bool g_showHelpOverlay     = false;
static bool g_showOutcomeOverlay  = false;

// Rolling 3-line action feedback log & exits display
static char g_logMsgs[MAX_LOG_LINES][MAX_MSG_LEN];
static bool g_logOk[MAX_LOG_LINES];
static int  g_logCount                 = 0;
static bool g_feedbackTouched          = false;
static char g_exitsSummary[256]        = "";

// Command history (Up / Down arrows in command input)
static char g_cmdHistory[MAX_CMD_HIST][128];
static int  g_cmdHistCount  = 0;
static int  g_cmdHistCursor = -1;

// Blueprint layout & hit-testing parallel arrays
static RECT g_roomRects[MAX_FLOORS][MAX_ROOMS];
static bool g_roomReachable[MAX_FLOORS][MAX_ROOMS];
static bool g_roomUsesEmg[MAX_FLOORS][MAX_ROOMS];
static int  g_roomConnType[MAX_FLOORS][MAX_ROOMS];

static RECT g_leftPanelRect;
static RECT g_teleCardRect;
static RECT g_cluesCardRect;
static RECT g_invCardRect;
static RECT g_actionsCardRect;
static RECT g_bottomBarRect;
static RECT g_editFrameRect;
static RECT g_execBtnRect;
static RECT g_clearBtnRect;

static RECT g_btnRects[MAX_UI_BTNS];
static char g_btnLabels[MAX_UI_BTNS][32];
static char g_btnCommands[MAX_UI_BTNS][64];
static int  g_btnKinds[MAX_UI_BTNS];
static int  g_btnCount = 0;

static RECT g_invRects[MAX_INVENTORY];
static char g_invCommands[MAX_INVENTORY][64];
static char g_invTooltips[MAX_INVENTORY][160];
static bool g_invUsable[MAX_INVENTORY];
static int  g_invHitCount = 0;

static RECT g_modalCardRect;
static RECT g_modalBtnRects[4];
static int  g_modalBtnActions[4];
static char g_modalBtnLabels[4][32];
static int  g_modalBtnCount = 0;

// Hover states
static int  g_hoverFloor    = -1;
static int  g_hoverRoom     = -1;
static int  g_hoverBtn      = -1;
static int  g_hoverInv      = -1;
static bool g_hoverExec     = false;
static bool g_hoverClear    = false;
static int  g_hoverModalBtn = -1;
static bool g_trackingMouse = false;

// Progressive low-health / low-time danger state & pulse animation
static float g_dangerLevel     = 0.0f;
static float g_dangerPulse     = 0.0f;
static int   g_pulsePhase      = 0;
static bool  g_pulseTimerActive = false;

// ============================================================================
// Forward Declarations
// ============================================================================
static void executeGuiCommand(const char* rawCmd);
static void triggerRepaint();

static float clampFloat(float val, float minVal, float maxVal) {
    if (val < minVal) return minVal;
    if (val > maxVal) return maxVal;
    return val;
}

static float computeDangerLevel() {
    if (g_godMode) return 0.0f;
    float eRatio = clampFloat((float)g_energy / (float)MAX_RESOURCE, 0.0f, 1.0f);
    float tRatio = clampFloat((float)g_time / (float)DEFAULT_TIME, 0.0f, 1.0f);
    float minRatio = (eRatio < tRatio) ? eRatio : tRatio;
    return clampFloat(1.0f - minRatio, 0.0f, 1.0f);
}

static COLORREF lerpColor(COLORREF a, COLORREF b, float t) {
    float k = clampFloat(t, 0.0f, 1.0f);
    int ar = (int)GetRValue(a), ag = (int)GetGValue(a), ab = (int)GetBValue(a);
    int br = (int)GetRValue(b), bg = (int)GetGValue(b), bb = (int)GetBValue(b);
    int r = ar + (int)((float)(br - ar) * k + 0.5f);
    int g = ag + (int)((float)(bg - ag) * k + 0.5f);
    int bl = ab + (int)((float)(bb - ab) * k + 0.5f);
    return RGB(clampInt(r, 0, 255), clampInt(g, 0, 255), clampInt(bl, 0, 255));
}

static float getPanelTintAmount() {
    if (g_dangerLevel <= 0.40f) return 0.0f;
    return clampFloat((g_dangerLevel - 0.40f) / 0.60f, 0.0f, 1.0f);
}

static COLORREF getPanelSurfaceColor() {
    return lerpColor(CLR_CARD_WHITE, CLR_DANGER_PANEL, getPanelTintAmount() * 0.80f);
}

static COLORREF getPanelBorderColor() {
    return lerpColor(CLR_BORDER_LILAC, CLR_DANGER_BORD, getPanelTintAmount() * 0.85f);
}

static void updateDangerPulseTimer() {
    if (g_hwnd == nullptr) return;
    bool shouldPulse = (g_dangerLevel >= 0.70f && g_running != 0 && !g_showOutcomeOverlay);
    if (shouldPulse && !g_pulseTimerActive) {
        SetTimer(g_hwnd, TIMER_DANGER_PULSE, 110, nullptr);
        g_pulseTimerActive = true;
    } else if (!shouldPulse && g_pulseTimerActive) {
        KillTimer(g_hwnd, TIMER_DANGER_PULSE);
        g_pulseTimerActive = false;
        g_pulsePhase = 0;
        g_dangerPulse = 0.0f;
    }
}

static void pushFeedbackLog(const char* msg, bool isSuccess) {
    if (msg == nullptr || msg[0] == '\0') return;
    if (g_logCount < MAX_LOG_LINES) {
        safeCopyStr(g_logMsgs[g_logCount], MAX_MSG_LEN, msg);
        g_logOk[g_logCount] = isSuccess;
        g_logCount++;
    } else {
        for (int i = 0; i < MAX_LOG_LINES - 1; ++i) {
            safeCopyStr(g_logMsgs[i], MAX_MSG_LEN, g_logMsgs[i + 1]);
            g_logOk[i] = g_logOk[i + 1];
        }
        safeCopyStr(g_logMsgs[MAX_LOG_LINES - 1], MAX_MSG_LEN, msg);
        g_logOk[MAX_LOG_LINES - 1] = isSuccess;
    }
}

static void resetFeedbackLog(const char* msg, bool isSuccess) {
    g_logCount = 0;
    for (int i = 0; i < MAX_LOG_LINES; ++i) {
        g_logMsgs[i][0] = '\0';
        g_logOk[i] = true;
    }
    pushFeedbackLog(msg, isSuccess);
}

// ============================================================================
// GDI Font & Offscreen Buffer Helpers
// ============================================================================
static HFONT makeUiFont(int height, int weight, const char* faceName) {
    return CreateFontA(
        height, 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, faceName);
}

static void initGdiResources() {
    g_fontTitle     = makeUiFont(-20, FW_BOLD, "Segoe UI");
    g_fontSubtitle  = makeUiFont(-12, FW_NORMAL, "Segoe UI");
    g_fontSection   = makeUiFont(-13, FW_BOLD, "Segoe UI");
    g_fontBold      = makeUiFont(-13, FW_SEMIBOLD, "Segoe UI");
    g_fontBody      = makeUiFont(-13, FW_NORMAL, "Segoe UI");
    g_fontSmall     = makeUiFont(-11, FW_NORMAL, "Segoe UI");
    g_fontSmallBold = makeUiFont(-11, FW_BOLD, "Segoe UI");
    g_fontTiny      = makeUiFont(-10, FW_BOLD, "Segoe UI");
    g_fontMono      = makeUiFont(-14, FW_NORMAL, "Consolas");
    g_fontBigScore  = makeUiFont(-28, FW_BOLD, "Segoe UI");
}

static void freeBackBuffer() {
    if (g_bufDC != nullptr) {
        if (g_bufOldBmp != nullptr) {
            SelectObject(g_bufDC, g_bufOldBmp);
            g_bufOldBmp = nullptr;
        }
        if (g_bufBmp != nullptr) {
            DeleteObject(g_bufBmp);
            g_bufBmp = nullptr;
        }
        DeleteDC(g_bufDC);
        g_bufDC = nullptr;
    }
    g_bufBits = nullptr;
    g_bufW = 0;
    g_bufH = 0;
}

static void ensureBackBuffer(HDC refDC, int width, int height) {
    if (width <= 0 || height <= 0) return;
    if (g_bufDC != nullptr && g_bufW == width && g_bufH == height) return;

    freeBackBuffer();
    g_bufDC = CreateCompatibleDC(refDC);

    BITMAPINFO bmi;
    ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = width;
    bmi.bmiHeader.biHeight      = -height; // top-down DIB
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    g_bufBmp = CreateDIBSection(refDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (g_bufBmp != nullptr) {
        g_bufOldBmp = (HBITMAP)SelectObject(g_bufDC, g_bufBmp);
        g_bufBits = (DWORD*)bits;
        g_bufW = width;
        g_bufH = height;
    }
}

static void cleanupGdiResources() {
    freeBackBuffer();
    HFONT* fonts[10] = {
        &g_fontTitle, &g_fontSubtitle, &g_fontSection, &g_fontBold, &g_fontBody,
        &g_fontSmall, &g_fontSmallBold, &g_fontTiny, &g_fontMono, &g_fontBigScore
    };
    for (int i = 0; i < 10; ++i) {
        if (*(fonts[i]) != nullptr) {
            DeleteObject(*(fonts[i]));
            *(fonts[i]) = nullptr;
        }
    }
}

// ============================================================================
// Pure GDI Drawing Primitives
// ============================================================================
static void fillRectSolid(HDC hdc, int x1, int y1, int x2, int y2, COLORREF clr) {
    RECT rc;
    SetRect(&rc, x1, y1, x2, y2);
    HBRUSH br = CreateSolidBrush(clr);
    FillRect(hdc, &rc, br);
    DeleteObject(br);
}

static void fillRoundBox(HDC hdc, int x1, int y1, int x2, int y2, int radius,
                         COLORREF fillClr, COLORREF borderClr, int borderWidth) {
    HBRUSH br = CreateSolidBrush(fillClr);
    HPEN pen = nullptr;
    if (borderWidth > 0) pen = CreatePen(PS_SOLID, borderWidth, borderClr);
    else pen = (HPEN)GetStockObject(NULL_PEN);

    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, br);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    RoundRect(hdc, x1, y1, x2, y2, radius, radius);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);

    DeleteObject(br);
    if (borderWidth > 0) DeleteObject(pen);
}

static void fillEllipseBox(HDC hdc, int x1, int y1, int x2, int y2,
                           COLORREF fillClr, COLORREF borderClr, int borderWidth) {
    HBRUSH br = CreateSolidBrush(fillClr);
    HPEN pen = nullptr;
    if (borderWidth > 0) pen = CreatePen(PS_SOLID, borderWidth, borderClr);
    else pen = (HPEN)GetStockObject(NULL_PEN);

    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, br);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    Ellipse(hdc, x1, y1, x2, y2);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);

    DeleteObject(br);
    if (borderWidth > 0) DeleteObject(pen);
}

static void fillPolygonShape(HDC hdc, const POINT* pts, int count,
                             COLORREF fillClr, COLORREF borderClr, int borderWidth) {
    HBRUSH br = CreateSolidBrush(fillClr);
    HPEN pen = nullptr;
    if (borderWidth > 0) pen = CreatePen(PS_SOLID, borderWidth, borderClr);
    else pen = (HPEN)GetStockObject(NULL_PEN);

    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, br);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    Polygon(hdc, pts, count);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);

    DeleteObject(br);
    if (borderWidth > 0) DeleteObject(pen);
}

static void drawLineStyled(HDC hdc, int x1, int y1, int x2, int y2,
                           COLORREF clr, int width, int penStyle) {
    HPEN pen = CreatePen(penStyle, width, clr);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    MoveToEx(hdc, x1, y1, nullptr);
    LineTo(hdc, x2, y2);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

static void drawTextBox(HDC hdc, int x1, int y1, int x2, int y2, const char* txt,
                        HFONT font, COLORREF clr, UINT flags) {
    if (txt == nullptr) return;
    RECT rc;
    SetRect(&rc, x1, y1, x2, y2);
    HFONT oldFont = (HFONT)SelectObject(hdc, font);
    COLORREF oldClr = SetTextColor(hdc, clr);
    int oldMode = SetBkMode(hdc, TRANSPARENT);
    DrawTextA(hdc, txt, -1, &rc, flags | DT_NOPREFIX);
    SetBkMode(hdc, oldMode);
    SetTextColor(hdc, oldClr);
    SelectObject(hdc, oldFont);
}

static void drawPillBadge(HDC hdc, int x1, int y1, int x2, int y2, const char* txt,
                          COLORREF bgClr, COLORREF borderClr, COLORREF textClr, HFONT font) {
    fillRoundBox(hdc, x1, y1, x2, y2, 10, bgClr, borderClr, 1);
    drawTextBox(hdc, x1 + 2, y1, x2 - 2, y2, txt, font, textClr,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static void dimOffscreenBuffer() {
    if (g_bufBits == nullptr || g_bufW <= 0 || g_bufH <= 0) return;
    GdiFlush();
    int total = g_bufW * g_bufH;
    for (int i = 0; i < total; ++i) {
        DWORD px = g_bufBits[i];
        DWORD r = (px >> 16) & 0xFF;
        DWORD g = (px >> 8) & 0xFF;
        DWORD b = px & 0xFF;
        r = (r * 40 + 43 * 60) / 100;
        g = (g * 40 + 31 * 60) / 100;
        b = (b * 40 + 58 * 60) / 100;
        g_bufBits[i] = (r << 16) | (g << 8) | b;
    }
}

// ============================================================================
// Custom Procedural 2D GDI Vector Sprites (Zero External Images)
// ============================================================================

// 1. Player Character Sprite (rescuer with helmet, visor, torso badge & aura)
static void drawPlayerSprite(HDC hdc, int cx, int cy, int r) {
    // Highlight aura around rescuer
    fillEllipseBox(hdc, cx - r, cy - r, cx + r, cy + r, CLR_GOLD_BG, CLR_GOLD, 2);

    int sc = (r * 78) / 100;
    if (sc < 8) sc = 8;

    // Torso / rescue jacket
    fillRoundBox(hdc, cx - (sc * 62) / 100, cy + (sc * 10) / 100,
                 cx + (sc * 62) / 100, cy + (sc * 85) / 100, 6,
                 CLR_HEADER_PLUM, CLR_PLUM_DARK, 1);
    // Chest gold star/badge
    fillEllipseBox(hdc, cx - 2, cy + (sc * 35) / 100, cx + 3, cy + (sc * 65) / 100,
                   CLR_GOLD, CLR_AMBER_TEXT, 1);

    // Head
    int headR = (sc * 44) / 100;
    if (headR < 4) headR = 4;
    fillEllipseBox(hdc, cx - headR, cy - (sc * 52) / 100,
                   cx + headR, cy + (sc * 20) / 100,
                   CLR_SKIN_TONE, CLR_PLUM_DARK, 1);

    // Safety helmet dome & visor
    POINT helmetPts[5];
    helmetPts[0].x = cx - headR - 1;       helmetPts[0].y = cy - (sc * 20) / 100;
    helmetPts[1].x = cx - (headR * 8) / 10; helmetPts[1].y = cy - (sc * 68) / 100;
    helmetPts[2].x = cx;                    helmetPts[2].y = cy - (sc * 78) / 100;
    helmetPts[3].x = cx + (headR * 8) / 10; helmetPts[3].y = cy - (sc * 68) / 100;
    helmetPts[4].x = cx + headR + 1;        helmetPts[4].y = cy - (sc * 20) / 100;
    fillPolygonShape(hdc, helmetPts, 5, CLR_GOLD, CLR_AMBER_TEXT, 1);

    // Visor strip
    fillRoundBox(hdc, cx - (headR * 7) / 10, cy - (sc * 26) / 100,
                 cx + (headR * 7) / 10, cy - (sc * 6) / 100, 2,
                 CLR_CYAN_KEY, CLR_TEAL_WINDOW, 1);
}

// 2. Cat Sprite (pointed triangular ears, round head, eyes, nose, whiskers)
static void drawCatSprite(HDC hdc, int cx, int cy, int r, bool activeColor) {
    COLORREF furClr  = activeColor ? CLR_CAT_AMBER : RGB(0xC8, 0xC0, 0xD4);
    COLORREF earIn   = activeColor ? CLR_CAT_PINK  : RGB(0xE2, 0xDC, 0xEA);
    COLORREF lineClr = activeColor ? CLR_PLUM_DARK : CLR_TEXT_MUTED;

    int hr = (r * 70) / 100;
    if (hr < 6) hr = 6;
    int headCy = cy + (r * 14) / 100;

    // Left ear (outer + inner triangle)
    POINT earL[3];
    earL[0].x = cx - (hr * 85) / 100; earL[0].y = headCy - (hr * 20) / 100;
    earL[1].x = cx - (hr * 95) / 100; earL[1].y = headCy - (hr * 125) / 100;
    earL[2].x = cx - (hr * 15) / 100; earL[2].y = headCy - (hr * 72) / 100;
    fillPolygonShape(hdc, earL, 3, furClr, lineClr, 1);

    POINT earLIn[3];
    earLIn[0].x = cx - (hr * 72) / 100; earLIn[0].y = headCy - (hr * 38) / 100;
    earLIn[1].x = cx - (hr * 80) / 100; earLIn[1].y = headCy - (hr * 96) / 100;
    earLIn[2].x = cx - (hr * 32) / 100; earLIn[2].y = headCy - (hr * 66) / 100;
    fillPolygonShape(hdc, earLIn, 3, earIn, earIn, 0);

    // Right ear (outer + inner triangle)
    POINT earR[3];
    earR[0].x = cx + (hr * 85) / 100; earR[0].y = headCy - (hr * 20) / 100;
    earR[1].x = cx + (hr * 95) / 100; earR[1].y = headCy - (hr * 125) / 100;
    earR[2].x = cx + (hr * 15) / 100; earR[2].y = headCy - (hr * 72) / 100;
    fillPolygonShape(hdc, earR, 3, furClr, lineClr, 1);

    POINT earRIn[3];
    earRIn[0].x = cx + (hr * 72) / 100; earRIn[0].y = headCy - (hr * 38) / 100;
    earRIn[1].x = cx + (hr * 80) / 100; earRIn[1].y = headCy - (hr * 96) / 100;
    earRIn[2].x = cx + (hr * 32) / 100; earRIn[2].y = headCy - (hr * 66) / 100;
    fillPolygonShape(hdc, earRIn, 3, earIn, earIn, 0);

    // Round face
    fillEllipseBox(hdc, cx - hr, headCy - (hr * 82) / 100,
                   cx + hr, headCy + (hr * 82) / 100, furClr, lineClr, 1);

    // Eyes
    int eyeOffX = (hr * 38) / 100;
    int eyeY    = headCy - (hr * 18) / 100;
    fillEllipseBox(hdc, cx - eyeOffX - 2, eyeY - 2, cx - eyeOffX + 2, eyeY + 2, lineClr, lineClr, 0);
    fillEllipseBox(hdc, cx + eyeOffX - 2, eyeY - 2, cx + eyeOffX + 2, eyeY + 2, lineClr, lineClr, 0);

    // Pink triangle nose
    POINT nose[3];
    nose[0].x = cx - 2; nose[0].y = headCy + 1;
    nose[1].x = cx + 2; nose[1].y = headCy + 1;
    nose[2].x = cx;     nose[2].y = headCy + 4;
    fillPolygonShape(hdc, nose, 3, earIn, lineClr, 1);

    // Whiskers
    drawLineStyled(hdc, cx - (hr * 45) / 100, headCy + 2, cx - (hr * 108) / 100, headCy - 1, lineClr, 1, PS_SOLID);
    drawLineStyled(hdc, cx - (hr * 45) / 100, headCy + 4, cx - (hr * 105) / 100, headCy + 6, lineClr, 1, PS_SOLID);
    drawLineStyled(hdc, cx + (hr * 45) / 100, headCy + 2, cx + (hr * 108) / 100, headCy - 1, lineClr, 1, PS_SOLID);
    drawLineStyled(hdc, cx + (hr * 45) / 100, headCy + 4, cx + (hr * 105) / 100, headCy + 6, lineClr, 1, PS_SOLID);
}

// 3. Passenger Sprite (person figure with medical/SOS marker)
static void drawPassengerSprite(HDC hdc, int cx, int cy, int r, bool rescued) {
    COLORREF coatClr = rescued ? CLR_EMERALD : CLR_CORAL;
    COLORREF coatBd  = rescued ? CLR_PLUM_DARK : RGB(0x9C, 0x1E, 0x2B);

    int sc = (r * 85) / 100;
    if (sc < 7) sc = 7;

    // Shoulders / torso
    fillRoundBox(hdc, cx - (sc * 65) / 100, cy + (sc * 8) / 100,
                 cx + (sc * 65) / 100, cy + (sc * 88) / 100, 7,
                 coatClr, coatBd, 1);

    // Head
    int hr = (sc * 42) / 100;
    if (hr < 4) hr = 4;
    fillEllipseBox(hdc, cx - hr, cy - (sc * 75) / 100,
                   cx + hr, cy + (sc * 10) / 100,
                   CLR_SKIN_TONE, CLR_PLUM_DARK, 1);

    // Medical / SOS cross badge on torso (or emerald check tint when rescued)
    if (!rescued) {
        fillRectSolid(hdc, cx - 4, cy + (sc * 36) / 100, cx + 4, cy + (sc * 56) / 100, CLR_CARD_WHITE);
        fillRectSolid(hdc, cx - 1, cy + (sc * 28) / 100, cx + 1, cy + (sc * 64) / 100, CLR_CARD_WHITE);
    } else {
        drawLineStyled(hdc, cx - 4, cy + (sc * 46) / 100, cx - 1, cy + (sc * 60) / 100, CLR_CARD_WHITE, 2, PS_SOLID);
        drawLineStyled(hdc, cx - 1, cy + (sc * 60) / 100, cx + 5, cy + (sc * 34) / 100, CLR_CARD_WHITE, 2, PS_SOLID);
    }
}

// 4. Master Key (Gold) / Train Key (Silver-Cyan) Sprite
static void drawKeySprite(HDC hdc, int cx, int cy, int r, bool isTrainKey, bool active) {
    COLORREF fillClr = isTrainKey ? CLR_CYAN_KEY : CLR_GOLD;
    COLORREF edgeClr = isTrainKey ? CLR_TEAL_WINDOW : CLR_AMBER_TEXT;
    COLORREF holeClr = CLR_CARD_WHITE;
    if (!active) {
        fillClr = RGB(0xD2, 0xCC, 0xDD);
        edgeClr = CLR_TEXT_MUTED;
    }

    int bowR = (r * 44) / 100;
    if (bowR < 4) bowR = 4;
    int bowCx = cx - (r * 45) / 100;

    // Shaft extending right
    fillRoundBox(hdc, bowCx + bowR - 2, cy - 2, cx + (r * 90) / 100, cy + 3, 2,
                 fillClr, edgeClr, 1);

    // Key teeth (Polygon)
    POINT teeth[6];
    int tx = cx + (r * 35) / 100;
    teeth[0].x = tx;                  teeth[0].y = cy + 2;
    teeth[1].x = tx + (r * 52) / 100; teeth[1].y = cy + 2;
    teeth[2].x = tx + (r * 52) / 100; teeth[2].y = cy + (r * 48) / 100;
    teeth[3].x = tx + (r * 30) / 100; teeth[3].y = cy + (r * 48) / 100;
    teeth[4].x = tx + (r * 30) / 100; teeth[4].y = cy + (r * 32) / 100;
    teeth[5].x = tx;                  teeth[5].y = cy + (r * 44) / 100;
    fillPolygonShape(hdc, teeth, 6, fillClr, edgeClr, 1);

    // Circular bow with inner hole
    fillEllipseBox(hdc, bowCx - bowR, cy - bowR, bowCx + bowR, cy + bowR, fillClr, edgeClr, 1);
    int inR = (bowR * 45) / 100;
    if (inR >= 2) {
        fillEllipseBox(hdc, bowCx - inR, cy - inR, bowCx + inR, cy + inR, holeClr, edgeClr, 1);
    }
}

// 5. Medkit Sprite (white/red first-aid case with bold cross)
static void drawMedkitSprite(HDC hdc, int cx, int cy, int r) {
    int w = (r * 90) / 100;
    int h = (r * 70) / 100;
    // Handle arch
    fillRoundBox(hdc, cx - (w * 40) / 100, cy - h - 3, cx + (w * 40) / 100, cy - h + 4, 3,
                 CLR_CORAL, CLR_PLUM_DARK, 1);
    // White box with bold red border
    fillRoundBox(hdc, cx - w, cy - h + 2, cx + w, cy + h + 2, 5,
                 CLR_CARD_WHITE, CLR_CORAL, 2);
    // Bold red cross (+)
    int arm = (h * 56) / 100;
    int thk = (r * 22) / 100;
    if (thk < 2) thk = 2;
    fillRectSolid(hdc, cx - arm, cy + 2 - thk, cx + arm, cy + 2 + thk, CLR_CORAL);
    fillRectSolid(hdc, cx - thk, cy + 2 - arm, cx + thk, cy + 2 + arm, CLR_CORAL);
}

// 6. Fuse Sprite (cylindrical glass body, copper end caps, glowing filament)
static void drawFuseSprite(HDC hdc, int cx, int cy, int r) {
    int w = (r * 92) / 100;
    int h = (r * 44) / 100;
    // Glass cylinder
    fillRoundBox(hdc, cx - w + 3, cy - h, cx + w - 3, cy + h, 4,
                 CLR_TEAL_BG, CLR_TEAL_WINDOW, 1);
    // Zigzag copper filament
    drawLineStyled(hdc, cx - (w * 45) / 100, cy, cx - (w * 15) / 100, cy - h / 2, CLR_GOLD, 2, PS_SOLID);
    drawLineStyled(hdc, cx - (w * 15) / 100, cy - h / 2, cx + (w * 15) / 100, cy + h / 2, CLR_GOLD, 2, PS_SOLID);
    drawLineStyled(hdc, cx + (w * 15) / 100, cy + h / 2, cx + (w * 45) / 100, cy, CLR_GOLD, 2, PS_SOLID);
    // Copper end caps
    int capW = (w * 34) / 100;
    if (capW < 4) capW = 4;
    fillRoundBox(hdc, cx - w, cy - h - 1, cx - w + capW, cy + h + 1, 3, CLR_GOLD, CLR_AMBER_TEXT, 1);
    fillRoundBox(hdc, cx + w - capW, cy - h - 1, cx + w, cy + h + 1, 3, CLR_GOLD, CLR_AMBER_TEXT, 1);
}

// 7. Lift Pass & Emergency Card Sprite
static void drawCardSprite(HDC hdc, int cx, int cy, int r, bool isEmergency) {
    int w = (r * 92) / 100;
    int h = (r * 64) / 100;
    COLORREF bd = isEmergency ? CLR_CORAL : CLR_EMERALD;
    fillRoundBox(hdc, cx - w, cy - h, cx + w, cy + h, 4, CLR_CARD_WHITE, bd, 1);

    if (isEmergency) {
        // Red-striped Emergency Access Card
        fillRectSolid(hdc, cx - w + 1, cy - h + 3, cx + w - 1, cy - 1, CLR_CORAL);
        // Gold chip & stripe lines
        fillRoundBox(hdc, cx - w + 3, cy + 2, cx - 1, cy + h - 3, 2, CLR_GOLD, CLR_AMBER_TEXT, 1);
        drawLineStyled(hdc, cx + 2, cy + 3, cx + w - 3, cy + 3, CLR_CORAL, 2, PS_SOLID);
        drawLineStyled(hdc, cx + 2, cy + 7, cx + w - 5, cy + 7, CLR_TEXT_MUTED, 1, PS_SOLID);
    } else {
        // Lift Pass ID Badge
        fillRectSolid(hdc, cx - w + 1, cy - h + 2, cx + w - 1, cy - h + 6, CLR_HEADER_PLUM);
        fillRoundBox(hdc, cx - w + 3, cy - 1, cx - 1, cy + h - 3, 2, CLR_EMERALD_BG, CLR_EMERALD, 1);
        drawLineStyled(hdc, cx + 2, cy, cx + w - 3, cy, CLR_HEADER_PLUM, 2, PS_SOLID);
        drawLineStyled(hdc, cx + 2, cy + 4, cx + w - 4, cy + 4, CLR_EMERALD, 1, PS_SOLID);
    }
}

// 8. Cat Carrier Sprite (pet kennel box with top handle & vertical grille bars)
static void drawCarrierSprite(HDC hdc, int cx, int cy, int r) {
    int w = (r * 88) / 100;
    int h = (r * 66) / 100;
    // Handle
    fillRoundBox(hdc, cx - (w * 35) / 100, cy - h - 3, cx + (w * 35) / 100, cy - h + 3, 2,
                 CLR_HEADER_PLUM, CLR_PLUM_DARK, 1);
    // Carrier shell
    fillRoundBox(hdc, cx - w, cy - h + 1, cx + w, cy + h + 2, 5,
                 CLR_GOLD_BG, CLR_AMBER_TEXT, 1);
    // Door grille box
    int gw = (w * 58) / 100;
    int gh = (h * 66) / 100;
    fillRoundBox(hdc, cx - gw, cy - gh + 2, cx + gw, cy + gh + 1, 3,
                 CLR_CARD_WHITE, CLR_PLUM_DARK, 1);
    drawLineStyled(hdc, cx - gw / 2, cy - gh + 2, cx - gw / 2, cy + gh + 1, CLR_PLUM_DARK, 1, PS_SOLID);
    drawLineStyled(hdc, cx, cy - gh + 2, cx, cy + gh + 1, CLR_PLUM_DARK, 1, PS_SOLID);
    drawLineStyled(hdc, cx + gw / 2, cy - gh + 2, cx + gw / 2, cy + gh + 1, CLR_PLUM_DARK, 1, PS_SOLID);
}

// 9. Energy Pack Sprite (battery cell + lightning bolt)
static void drawEnergyPackSprite(HDC hdc, int cx, int cy, int r) {
    int w = (r * 62) / 100;
    int h = (r * 82) / 100;
    // Battery terminal nub
    fillRectSolid(hdc, cx - w / 2, cy - h - 2, cx + w / 2, cy - h + 2, CLR_PLUM_DARK);
    // Emerald battery body
    fillRoundBox(hdc, cx - w, cy - h + 1, cx + w, cy + h, 4,
                 CLR_EMERALD, CLR_PLUM_DARK, 1);
    // Gold lightning bolt polygon
    POINT bolt[6];
    bolt[0].x = cx + 1; bolt[0].y = cy - (h * 62) / 100;
    bolt[1].x = cx - 4; bolt[1].y = cy + 1;
    bolt[2].x = cx;     bolt[2].y = cy + 1;
    bolt[3].x = cx - 2; bolt[3].y = cy + (h * 68) / 100;
    bolt[4].x = cx + 4; bolt[4].y = cy - 1;
    bolt[5].x = cx;     bolt[5].y = cy - 1;
    fillPolygonShape(hdc, bolt, 6, CLR_GOLD, CLR_AMBER_TEXT, 1);
}

// 10. Emergency Toolkit Sprite (toolbox + wrench)
static void drawToolkitSprite(HDC hdc, int cx, int cy, int r) {
    int w = (r * 88) / 100;
    int h = (r * 66) / 100;
    fillRoundBox(hdc, cx - (w * 35) / 100, cy - h - 2, cx + (w * 35) / 100, cy - h + 3, 2,
                 CLR_GOLD, CLR_AMBER_TEXT, 1);
    fillRoundBox(hdc, cx - w, cy - h + 1, cx + w, cy + h + 1, 4,
                 CLR_HEADER_PLUM, CLR_PLUM_DARK, 1);
    // Diagonal wrench across box
    drawLineStyled(hdc, cx - w / 2, cy + h / 2, cx + w / 2, cy - h / 2, CLR_CARD_WHITE, 3, PS_SOLID);
    fillEllipseBox(hdc, cx + w / 2 - 4, cy - h / 2 - 4, cx + w / 2 + 3, cy - h / 2 + 3,
                   CLR_GOLD, CLR_PLUM_DARK, 1);
}

// 11. Observation Token Sprite (stopwatch +15T)
static void drawClockTokenSprite(HDC hdc, int cx, int cy, int r) {
    int cr = (r * 74) / 100;
    fillRectSolid(hdc, cx - 2, cy - cr - 3, cx + 3, cy - cr + 1, CLR_EMERALD);
    fillEllipseBox(hdc, cx - cr, cy - cr + 1, cx + cr, cy + cr + 1,
                   CLR_EMERALD_BG, CLR_EMERALD, 2);
    drawLineStyled(hdc, cx, cy + 1, cx, cy - cr / 2, CLR_HEADER_PLUM, 2, PS_SOLID);
    drawLineStyled(hdc, cx, cy + 1, cx + cr / 2, cy + 2, CLR_CORAL, 2, PS_SOLID);
}

// 12. Clue Tile Sprite
static void drawClueSprite(HDC hdc, int cx, int cy, int r, char digit, bool discovered) {
    int w = (r * 80) / 100;
    int h = (r * 82) / 100;
    COLORREF bg = discovered ? CLR_GOLD_BG : CLR_VIOLET_BG;
    COLORREF bd = discovered ? CLR_GOLD : CLR_PLUM_SOFT;
    COLORREF tx = discovered ? CLR_AMBER_TEXT : CLR_PLUM_SOFT;
    fillRoundBox(hdc, cx - w, cy - h, cx + w, cy + h, 5, bg, bd, 1);
    char str[2];
    str[0] = discovered ? digit : '?';
    str[1] = '\0';
    drawTextBox(hdc, cx - w, cy - h, cx + w, cy + h, str, g_fontSmallBold, tx,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

// 13. Control Panel & Security Cabinet Sprites
static void drawPanelSprite(HDC hdc, int cx, int cy, int r, bool powered) {
    int w = (r * 84) / 100;
    int h = (r * 74) / 100;
    fillRoundBox(hdc, cx - w, cy - h, cx + w, cy + h, 4,
                 CLR_BTN_BG, CLR_HEADER_PLUM, 1);
    fillEllipseBox(hdc, cx - w + 3, cy - h + 3, cx - w + 8, cy - h + 8,
                   powered ? CLR_EMERALD : CLR_CORAL, CLR_PLUM_DARK, 1);
    drawLineStyled(hdc, cx + 1, cy - h + 4, cx + 1, cy + h - 4, CLR_PLUM_SOFT, 2, PS_SOLID);
    drawLineStyled(hdc, cx + 5, cy - h + 4, cx + 5, cy + h - 4, CLR_PLUM_SOFT, 2, PS_SOLID);
}

static void drawCabinetSprite(HDC hdc, int cx, int cy, int r, bool unlocked) {
    int w = (r * 82) / 100;
    int h = (r * 78) / 100;
    COLORREF bd = unlocked ? CLR_EMERALD : CLR_CORAL;
    fillRoundBox(hdc, cx - w, cy - h, cx + w, cy + h, 4,
                 unlocked ? CLR_EMERALD_BG : CLR_CORAL_BG, bd, 1);
    fillRectSolid(hdc, cx - w + 3, cy - h + 3, cx + 1, cy + 1, CLR_HEADER_PLUM);
    fillEllipseBox(hdc, cx + 2, cy - 2, cx + w - 2, cy + 4, bd, CLR_PLUM_DARK, 1);
}

// 14. Last Train Engine/Carriage Sprite (stylized locomotive + status LED)
static void drawTrainSprite(HDC hdc, int cx, int cy, int w, int h, bool ready, bool departed) {
    // Rail track underneath
    drawLineStyled(hdc, cx - w - 2, cy + h + 2, cx + w + 2, cy + h + 2, CLR_PLUM_SOFT, 2, PS_SOLID);

    // Locomotive nose & body
    POINT bodyPts[5];
    bodyPts[0].x = cx - w;          bodyPts[0].y = cy - h;
    bodyPts[1].x = cx + w - 6;      bodyPts[1].y = cy - h;
    bodyPts[2].x = cx + w + 2;      bodyPts[2].y = cy + 1;
    bodyPts[3].x = cx + w + 2;      bodyPts[3].y = cy + h - 2;
    bodyPts[4].x = cx - w;          bodyPts[4].y = cy + h - 2;
    fillPolygonShape(hdc, bodyPts, 5, CLR_HEADER_PLUM, CLR_GOLD, 1);

    // Gold trim stripe
    fillRectSolid(hdc, cx - w + 2, cy + 1, cx + w, cy + 4, CLR_GOLD);

    // Glowing train windows
    fillRoundBox(hdc, cx - w + 3, cy - h + 3, cx - 3, cy - 1, 2, CLR_TEAL_BG, CLR_CYAN_KEY, 1);
    fillRoundBox(hdc, cx, cy - h + 3, cx + w - 6, cy - 1, 2, CLR_GOLD_BG, CLR_GOLD, 1);

    // Wheels
    fillEllipseBox(hdc, cx - w + 3, cy + h - 4, cx - w + 9, cy + h + 2, CLR_GOLD, CLR_PLUM_DARK, 1);
    fillEllipseBox(hdc, cx - 2, cy + h - 4, cx + 4, cy + h + 2, CLR_GOLD, CLR_PLUM_DARK, 1);
    fillEllipseBox(hdc, cx + w - 8, cy + h - 4, cx + w - 2, cy + h + 2, CLR_GOLD, CLR_PLUM_DARK, 1);

    // Front headlamp status LED
    COLORREF led = departed ? CLR_EMERALD : (ready ? CLR_GOLD : CLR_CORAL);
    fillEllipseBox(hdc, cx + w - 3, cy - 4, cx + w + 3, cy + 2, led, CLR_CARD_WHITE, 1);
}

// Draw sprite corresponding to inventory item name
static void drawInventoryItemSprite(HDC hdc, const char* itemName, int cx, int cy, int r) {
    if (itemName == nullptr) return;
    if (strEqualsIgnoreCase(itemName, "Master Key")) {
        drawKeySprite(hdc, cx, cy, r, false, true);
    } else if (strEqualsIgnoreCase(itemName, "Train Key")) {
        drawKeySprite(hdc, cx, cy, r, true, true);
    } else if (strEqualsIgnoreCase(itemName, "Fuse")) {
        drawFuseSprite(hdc, cx, cy, r);
    } else if (strEqualsIgnoreCase(itemName, "Lift Pass")) {
        drawCardSprite(hdc, cx, cy, r, false);
    } else if (strEqualsIgnoreCase(itemName, "Emergency Access Card")) {
        drawCardSprite(hdc, cx, cy, r, true);
    } else if (strEqualsIgnoreCase(itemName, "Medical Kit")) {
        drawMedkitSprite(hdc, cx, cy, r);
    } else if (strEqualsIgnoreCase(itemName, "Cat Carrier")) {
        drawCarrierSprite(hdc, cx, cy, r);
    } else {
        drawToolkitSprite(hdc, cx, cy, r);
    }
}

// ============================================================================
// Game State & Layout Computations
// ============================================================================
static void refreshExitsSummary() {
    int curIdx = roomToIndex(g_floor, g_room);
    if (curIdx < 0) {
        g_exitsSummary[0] = '\0';
        return;
    }
    safeCopyStr(g_exitsSummary, sizeof(g_exitsSummary), "Exits from F");
    appendInt(g_exitsSummary, sizeof(g_exitsSummary), g_floor);
    appendStr(g_exitsSummary, sizeof(g_exitsSummary), "-R");
    appendInt(g_exitsSummary, sizeof(g_exitsSummary), g_room);
    appendStr(g_exitsSummary, sizeof(g_exitsSummary), ": ");

    bool any = false;
    for (int i = 0; i < TOTAL_ROOMS; ++i) {
        int c = g_connections[curIdx][i];
        if (c != CONN_NONE && c != CONN_WALL) {
            int f = 0;
            int r = 0;
            indexToRoom(i, &f, &r);
            if (any) appendStr(g_exitsSummary, sizeof(g_exitsSummary), " | ");
            appendStr(g_exitsSummary, sizeof(g_exitsSummary), "F");
            appendInt(g_exitsSummary, sizeof(g_exitsSummary), f);
            appendStr(g_exitsSummary, sizeof(g_exitsSummary), "-R");
            appendInt(g_exitsSummary, sizeof(g_exitsSummary), r);
            appendStr(g_exitsSummary, sizeof(g_exitsSummary), " [");
            if (c == CONN_DOOR) appendStr(g_exitsSummary, sizeof(g_exitsSummary), "Door");
            else if (c == CONN_LOCKED_DOOR) {
                if (g_doorUnlocked) appendStr(g_exitsSummary, sizeof(g_exitsSummary), "Unlocked");
                else appendStr(g_exitsSummary, sizeof(g_exitsSummary), "Locked");
            } else if (c == CONN_WINDOW) appendStr(g_exitsSummary, sizeof(g_exitsSummary), "Window");
            else if (c == CONN_STAIR) appendStr(g_exitsSummary, sizeof(g_exitsSummary), "Stairs");
            else if (c == CONN_LIFT1) appendStr(g_exitsSummary, sizeof(g_exitsSummary), "Lift 1");
            else if (c == CONN_LIFT2) appendStr(g_exitsSummary, sizeof(g_exitsSummary), "Lift 2");
            appendStr(g_exitsSummary, sizeof(g_exitsSummary), "]");
            any = true;
        }
    }
    if (!any) appendStr(g_exitsSummary, sizeof(g_exitsSummary), "None");
}

static void computeReachabilityMatrix() {
    char dummyReason[MAX_MSG_LEN];
    for (int f = 1; f <= MAX_FLOORS; ++f) {
        for (int r = 1; r <= MAX_ROOMS; ++r) {
            int conn = CONN_NONE;
            bool emg = false;
            bool ok = false;
            if (g_running != 0 && !(f == g_floor && r == g_room)) {
                ok = canTraverseConnection(f, r, &conn, &emg, dummyReason, sizeof(dummyReason));
            }
            g_roomReachable[f - 1][r - 1] = ok;
            g_roomUsesEmg[f - 1][r - 1] = emg;
            g_roomConnType[f - 1][r - 1] = getConnection(g_floor, g_room, f, r);
        }
    }
}

static bool hasUncollectedInCurrentRoom() {
    int code = g_floor * 10 + g_room;
    if (code == 12 && !g_hasMasterKey) return true;
    if (code == 14 && (!g_energyPack1 || !g_energyPack2)) return true;
    if (code == 23 && !g_toolkitTaken) return true;
    if (code == 32 && !g_hasFuse && !g_fuseInstalled) return true;
    if (code == 34 && !g_liftPass) return true;
    if (code == 42 && ((!g_medkit && !g_passengerRescued) || !g_emergencyCard)) return true;
    if (code == 53 && !g_catCarrier) return true;
    if (code == 54 && !g_obsToken) return true;
    return false;
}

static bool roomNeedsInspectHint() {
    int f = g_floor;
    int r = g_room;
    if (!isValidRoomCoords(f, r) || g_inspected[f - 1][r - 1]) return false;
    int code = f * 10 + r;
    return code == 32 || code == 43 || code == 51;
}

static void addUiButton(int x1, int y1, int x2, int y2,
                        const char* label, const char* cmd, int kind) {
    if (g_btnCount >= MAX_UI_BTNS) return;
    int idx = g_btnCount++;
    SetRect(&g_btnRects[idx], x1, y1, x2, y2);
    safeCopyStr(g_btnLabels[idx], sizeof(g_btnLabels[idx]), label);
    safeCopyStr(g_btnCommands[idx], sizeof(g_btnCommands[idx]), cmd);
    g_btnKinds[idx] = kind;
}

static void computeLayout(int clientW, int clientH) {
    if (clientW < 980) clientW = 980;
    if (clientH < 600) clientH = 600;

    int headerH = (clientH >= 740) ? 56 : 50;
    int bottomH = (clientH >= 740) ? 124 : 112;
    int bodyTop = headerH + 6;
    int bodyBottom = clientH - bottomH - 6;
    int sidebarW = (clientW >= 1220) ? 412 : 350;

    int leftX = 12;
    int leftW = clientW - sidebarW - 36;
    int sideX = leftX + leftW + 12;

    SetRect(&g_leftPanelRect, leftX, bodyTop, leftX + leftW, bodyBottom);

    // 5x4 Blueprint room rectangles inside left panel (guaranteed fit)
    int gridX = leftX + 14;
    int gridY = bodyTop + 54;
    int gridW = leftW - 28;
    int gridH = (bodyBottom - gridY) - 8;

    int stairColW = 54;
    int lift2ColW = 60;
    int roomsAreaW = gridW - stairColW - lift2ColW;
    int gapX = 34;
    int roomW = (roomsAreaW - 3 * gapX) / 4;
    if (roomW < 95) roomW = 95;

    int gapY = (gridH >= 480) ? 16 : 12;
    int roomH = (gridH - 4 * gapY) / 5;
    if (roomH < 58) roomH = 58;

    for (int f = 1; f <= MAX_FLOORS; ++f) {
        int visualRow = MAX_FLOORS - f;
        for (int r = 1; r <= MAX_ROOMS; ++r) {
            int rx = gridX + stairColW + (r - 1) * (roomW + gapX);
            int ry = gridY + visualRow * (roomH + gapY);
            SetRect(&g_roomRects[f - 1][r - 1], rx, ry, rx + roomW, ry + roomH);
        }
    }

    // Sidebar 4 cards stacked strictly within bodyTop..bodyBottom
    int totalSideH = bodyBottom - bodyTop;
    int gapS = 8;
    int availSideH = totalSideH - 3 * gapS;

    int teleH = clampInt((availSideH * 19) / 100, 96, 118);
    int clueH = clampInt((availSideH * 21) / 100, 108, 128);
    int actH  = clampInt((availSideH * 33) / 100, 174, 198);
    int invH  = availSideH - teleH - clueH - actH;
    if (invH < 90) {
        int need = 90 - invH;
        int takeAct = need / 2;
        int takeClue = need - takeAct;
        actH -= takeAct;
        clueH -= takeClue;
        invH = 90;
    }

    int curY = bodyTop;
    SetRect(&g_teleCardRect, sideX, curY, sideX + sidebarW, curY + teleH);
    curY += teleH + gapS;
    SetRect(&g_cluesCardRect, sideX, curY, sideX + sidebarW, curY + clueH);
    curY += clueH + gapS;
    SetRect(&g_invCardRect, sideX, curY, sideX + sidebarW, curY + invH);
    curY += invH + gapS;
    SetRect(&g_actionsCardRect, sideX, curY, sideX + sidebarW, bodyBottom);

    // Inventory visual sprite cards (2 columns x up to 4 rows)
    g_invHitCount = 0;
    int invInX = g_invCardRect.left + 12;
    int invInW = (g_invCardRect.right - g_invCardRect.left) - 24;
    int invTop = g_invCardRect.top + 28;
    int invAvailH = (g_invCardRect.bottom - invTop) - 8;
    int cols = 2;
    int rows = (g_inventoryCount + 1) / 2;
    if (rows < 1) rows = 1;
    if (rows > 4) rows = 4;
    int chipGapX = 8;
    int chipGapY = 5;
    int chipW = (invInW - chipGapX) / cols;
    int chipH = (invAvailH - (rows - 1) * chipGapY) / rows;
    if (chipH > 32) chipH = 32;
    if (chipH < 20) chipH = 20;

    for (int i = 0; i < g_inventoryCount && i < MAX_INVENTORY; ++i) {
        int c = i % 2;
        int row = i / 2;
        if (row >= 4) break;
        int cx = invInX + c * (chipW + chipGapX);
        int cy = invTop + row * (chipH + chipGapY);
        SetRect(&g_invRects[i], cx, cy, cx + chipW, cy + chipH);

        g_invUsable[i] = false;
        g_invCommands[i][0] = '\0';
        g_invTooltips[i][0] = '\0';

        if (strEqualsIgnoreCase(g_inventory[i], "Master Key")) {
            g_invUsable[i] = true;
            safeCopyStr(g_invCommands[i], sizeof(g_invCommands[i]), "USE MASTER_KEY");
        } else if (strEqualsIgnoreCase(g_inventory[i], "Fuse")) {
            g_invUsable[i] = true;
            safeCopyStr(g_invCommands[i], sizeof(g_invCommands[i]), "USE FUSE");
        } else if (strEqualsIgnoreCase(g_inventory[i], "Medical Kit")) {
            g_invUsable[i] = true;
            safeCopyStr(g_invCommands[i], sizeof(g_invCommands[i]), "USE MEDKIT");
        } else if (strEqualsIgnoreCase(g_inventory[i], "Cat Carrier")) {
            g_invUsable[i] = true;
            safeCopyStr(g_invCommands[i], sizeof(g_invCommands[i]), "USE CAT_CARRIER");
        } else if (strEqualsIgnoreCase(g_inventory[i], "Train Key")) {
            g_invUsable[i] = true;
            safeCopyStr(g_invCommands[i], sizeof(g_invCommands[i]), "USE TRAIN_KEY");
        } else if (strEqualsIgnoreCase(g_inventory[i], "Lift Pass")) {
            safeCopyStr(g_invTooltips[i], sizeof(g_invTooltips[i]),
                        "Lift Pass: Authorizes Lift 2 between F2/F4/F5 once Fuse is installed in F3-R4.");
        } else if (strEqualsIgnoreCase(g_inventory[i], "Emergency Access Card")) {
            safeCopyStr(g_invTooltips[i], sizeof(g_invTooltips[i]),
                        "Emergency Card: Grants emergency Lift 2 travel (trips remaining: ");
            appendInt(g_invTooltips[i], sizeof(g_invTooltips[i]), g_emergencyTrips);
            appendStr(g_invTooltips[i], sizeof(g_invTooltips[i]), ").");
        }
        g_invHitCount++;
    }

    // Quick Actions & Context USE buttons inside g_actionsCardRect
    g_btnCount = 0;
    int actInX = g_actionsCardRect.left + 12;
    int actInW = (g_actionsCardRect.right - g_actionsCardRect.left) - 24;
    int actualActH = g_actionsCardRect.bottom - g_actionsCardRect.top;
    int actY = g_actionsCardRect.top + 26;
    int btnAreaH = actualActH - 34;
    int subGap = 19;
    int rowGap = 5;
    int rowUnit = (btnAreaH - subGap - 2 * rowGap) / 4;
    int rowH1 = clampInt(rowUnit - 1, 24, 29);
    int useRowH = clampInt((btnAreaH - subGap - 2 * rowGap - 2 * rowH1) / 2, 24, 32);

    // Row 1: INSPECT, COLLECT, SAVE, LOAD
    int w4 = (actInW - 3 * 6) / 4;
    int inspectKind = roomNeedsInspectHint() ? BTN_KIND_GOLD : BTN_KIND_PRIMARY;
    int collectKind = hasUncollectedInCurrentRoom() ? BTN_KIND_EMERALD : BTN_KIND_NORMAL;
    addUiButton(actInX, actY, actInX + w4, actY + rowH1, "INSPECT", "INSPECT", inspectKind);
    addUiButton(actInX + (w4 + 6), actY, actInX + 2 * w4 + 6, actY + rowH1, "COLLECT", "COLLECT", collectKind);
    addUiButton(actInX + 2 * (w4 + 6), actY, actInX + 3 * w4 + 12, actY + rowH1, "SAVE", "SAVE", BTN_KIND_NORMAL);
    addUiButton(actInX + 3 * (w4 + 6), actY, actInX + actInW, actY + rowH1, "LOAD", "LOAD", BTN_KIND_NORMAL);
    actY += rowH1 + rowGap;

    // Row 2: HELP, BOARD TRAIN (emerald), QUIT (GODMODE removed from GUI!)
    int w3 = (actInW - 2 * 6) / 3;
    addUiButton(actInX, actY, actInX + w3, actY + rowH1, "HELP", "HELP", BTN_KIND_NORMAL);
    addUiButton(actInX + (w3 + 6), actY, actInX + 2 * w3 + 6, actY + rowH1,
                "BOARD TRAIN", "USE TRAIN_KEY", BTN_KIND_EMERALD);
    addUiButton(actInX + 2 * (w3 + 6), actY, actInX + actInW, actY + rowH1, "QUIT", "QUIT", BTN_KIND_CORAL);
    actY += rowH1 + subGap;

    // Row 3 & Row 4: Context USE & USE CABINET 427
    int kMaster = ((g_floor == 3 && (g_room == 1 || g_room == 2)) && g_hasMasterKey && !g_doorUnlocked)
                  ? BTN_KIND_EMERALD : BTN_KIND_NORMAL;
    int kFuse   = (g_floor == 3 && g_room == 4 && g_hasFuse && !g_fuseInstalled)
                  ? BTN_KIND_EMERALD : BTN_KIND_NORMAL;
    int kCab    = (g_floor == 5 && g_room == 1 && g_clue4 && g_clue2 && g_clue7 && !g_cabinetUnlocked)
                  ? BTN_KIND_GOLD : BTN_KIND_NORMAL;
    int kMed    = (g_floor == 4 && g_room == 1 && g_medkit && !g_passengerRescued)
                  ? BTN_KIND_EMERALD : BTN_KIND_NORMAL;
    int kCat    = (g_floor == 3 && g_room == 3 && g_catCarrier && !g_catSecured)
                  ? BTN_KIND_EMERALD : BTN_KIND_NORMAL;
    int kTrain  = (g_floor == 5 && g_room == 2 && g_trainKey && !g_trainBoarded)
                  ? BTN_KIND_EMERALD : BTN_KIND_NORMAL;

    addUiButton(actInX, actY, actInX + w3, actY + useRowH, "MASTER KEY", "USE MASTER_KEY", kMaster);
    addUiButton(actInX + (w3 + 6), actY, actInX + 2 * w3 + 6, actY + useRowH, "USE FUSE", "USE FUSE", kFuse);
    addUiButton(actInX + 2 * (w3 + 6), actY, actInX + actInW, actY + useRowH, "USE CABINET 427", "USE CABINET 427", kCab);
    actY += useRowH + rowGap;

    addUiButton(actInX, actY, actInX + w3, actY + useRowH, "USE MEDKIT", "USE MEDKIT", kMed);
    addUiButton(actInX + (w3 + 6), actY, actInX + 2 * w3 + 6, actY + useRowH, "CAT CARRIER", "USE CAT_CARRIER", kCat);
    addUiButton(actInX + 2 * (w3 + 6), actY, actInX + actInW, actY + useRowH, "TRAIN KEY", "USE TRAIN_KEY", kTrain);

    // Bottom Bar (3-line rolling log + Command Input row)
    SetRect(&g_bottomBarRect, 12, bodyBottom + 6, clientW - 12, clientH - 6);
    int logH = (bottomH >= 120) ? 72 : 64;
    int cmdRowY = g_bottomBarRect.top + 6 + logH + 6;
    int cmdRowH = (g_bottomBarRect.bottom - cmdRowY) - 6;
    if (cmdRowH > 32) cmdRowH = 32;
    if (cmdRowH < 26) cmdRowH = 26;
    int clearW = 84;
    int execW = 112;
    int rightEnd = g_bottomBarRect.right - 12;

    SetRect(&g_clearBtnRect, rightEnd - clearW, cmdRowY, rightEnd, cmdRowY + cmdRowH);
    SetRect(&g_execBtnRect, g_clearBtnRect.left - 8 - execW, cmdRowY, g_clearBtnRect.left - 8, cmdRowY + cmdRowH);
    SetRect(&g_editFrameRect, g_bottomBarRect.left + 86, cmdRowY, g_execBtnRect.left - 10, cmdRowY + cmdRowH);

    if (g_hEdit != nullptr) {
        int editW = (g_editFrameRect.right - g_editFrameRect.left) - 16;
        if (editW < 80) editW = 80;
        int editTopOff = (cmdRowH - 20) / 2;
        MoveWindow(g_hEdit, g_editFrameRect.left + 8, g_editFrameRect.top + editTopOff, editW, 20, TRUE);
    }

    // Modal overlays geometry
    g_modalBtnCount = 0;
    if (g_showOutcomeOverlay) {
        int mw = clampInt(680, 520, clientW - 40);
        int mh = clampInt(520, 440, clientH - 36);
        int mx = (clientW - mw) / 2;
        int my = (clientH - mh) / 2;
        SetRect(&g_modalCardRect, mx, my, mx + mw, my + mh);

        int btnY = my + mh - 52;
        int btnH = 36;
        int bW1 = 160;
        int bW2 = 136;
        int bW3 = 136;
        int totalBW = bW1 + bW2 + bW3 + 24;
        int bx = mx + (mw - totalBW) / 2;

        SetRect(&g_modalBtnRects[0], bx, btnY, bx + bW1, btnY + btnH);
        g_modalBtnActions[0] = MODAL_ACT_CLOSE_EXIT;
        safeCopyStr(g_modalBtnLabels[0], 32, "EXIT");

        SetRect(&g_modalBtnRects[1], bx + bW1 + 12, btnY, bx + bW1 + 12 + bW2, btnY + btnH);
        g_modalBtnActions[1] = MODAL_ACT_LOAD_SAVE;
        safeCopyStr(g_modalBtnLabels[1], 32, "LOAD SAVE");

        SetRect(&g_modalBtnRects[2], bx + bW1 + bW2 + 24, btnY, bx + totalBW, btnY + btnH);
        g_modalBtnActions[2] = MODAL_ACT_NEW_GAME;
        safeCopyStr(g_modalBtnLabels[2], 32, "NEW GAME");

        g_modalBtnCount = 3;
    } else if (g_showHelpOverlay) {
        int mw = clampInt(760, 580, clientW - 40);
        int mh = clampInt(500, 420, clientH - 36);
        int mx = (clientW - mw) / 2;
        int my = (clientH - mh) / 2;
        SetRect(&g_modalCardRect, mx, my, mx + mw, my + mh);

        int bW = 160;
        int bH = 36;
        int bx = mx + (mw - bW) / 2;
        int by = my + mh - 50;
        SetRect(&g_modalBtnRects[0], bx, by, bx + bW, by + bH);
        g_modalBtnActions[0] = MODAL_ACT_CLOSE_HELP;
        safeCopyStr(g_modalBtnLabels[0], 32, "CLOSE HELP");
        g_modalBtnCount = 1;
    }
}

// ============================================================================
// Room Sprite Showcase & Blueprint Rendering
// ============================================================================
static void drawPadlockBadge(HDC hdc, int cx, int cy, bool unlocked) {
    COLORREF bg = unlocked ? CLR_EMERALD_BG : CLR_CORAL_BG;
    COLORREF bd = unlocked ? CLR_EMERALD : CLR_CORAL;
    fillRoundBox(hdc, cx - 11, cy - 9, cx + 11, cy + 9, 8, bg, bd, 1);
    drawTextBox(hdc, cx - 11, cy - 9, cx + 11, cy + 9, unlocked ? "U" : "L",
                g_fontTiny, bd, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

// Room sprite slot kinds for centered showcase layout
static const int SLOT_PLAYER       = 1;
static const int SLOT_MASTER_KEY   = 2;
static const int SLOT_ENERGY_PACK  = 3;
static const int SLOT_TOOLKIT      = 4;
static const int SLOT_CLUE         = 5;
static const int SLOT_FUSE         = 6;
static const int SLOT_CAT          = 7;
static const int SLOT_PANEL        = 8;
static const int SLOT_LIFT_PASS    = 9;
static const int SLOT_PASSENGER    = 10;
static const int SLOT_MEDKIT       = 11;
static const int SLOT_EMG_CARD     = 12;
static const int SLOT_CABINET      = 13;
static const int SLOT_TRAIN        = 14;
static const int SLOT_CARRIER      = 15;
static const int SLOT_OBS_TOKEN    = 16;
static const int SLOT_DONE_PILL    = 17;

static void addRoomSlot(int kinds[3], char labels[3][18], int flags[3], COLORREF clrs[3],
                        int& count, int kind, const char* lbl, int flag, COLORREF clr) {
    if (count >= 3) return;
    kinds[count] = kind;
    safeCopyStr(labels[count], 18, lbl);
    flags[count] = flag;
    clrs[count] = clr;
    count++;
}

static void drawRoomSlotItem(HDC hdc, int kind, int cx, int cy, int sprR,
                             int flag, const char* lbl, COLORREF lblClr, int halfW) {
    switch (kind) {
        case SLOT_PLAYER:
            drawPlayerSprite(hdc, cx, cy, sprR + 1);
            break;
        case SLOT_MASTER_KEY:
            drawKeySprite(hdc, cx, cy, sprR, false, true);
            break;
        case SLOT_ENERGY_PACK:
            if (flag >= 2) {
                drawEnergyPackSprite(hdc, cx - 9, cy, sprR - 2);
                drawEnergyPackSprite(hdc, cx + 9, cy, sprR - 2);
            } else {
                drawEnergyPackSprite(hdc, cx, cy, sprR);
            }
            break;
        case SLOT_TOOLKIT:
            drawToolkitSprite(hdc, cx, cy, sprR);
            break;
        case SLOT_CLUE:
            drawClueSprite(hdc, cx, cy, sprR - 1, (char)(flag & 0xFF), (flag >> 8) != 0);
            break;
        case SLOT_FUSE:
            drawFuseSprite(hdc, cx, cy, sprR);
            break;
        case SLOT_CAT:
            drawCatSprite(hdc, cx, cy, sprR, flag == 0);
            break;
        case SLOT_PANEL:
            drawPanelSprite(hdc, cx, cy, sprR - 1, flag != 0);
            break;
        case SLOT_LIFT_PASS:
            drawCardSprite(hdc, cx, cy, sprR, false);
            break;
        case SLOT_PASSENGER:
            drawPassengerSprite(hdc, cx, cy, sprR, flag != 0);
            break;
        case SLOT_MEDKIT:
            drawMedkitSprite(hdc, cx, cy, sprR);
            break;
        case SLOT_EMG_CARD:
            drawCardSprite(hdc, cx, cy, sprR, true);
            break;
        case SLOT_CABINET:
            drawCabinetSprite(hdc, cx, cy, sprR - 1, flag != 0);
            break;
        case SLOT_TRAIN: {
            int tw = (sprR >= 16) ? 26 : 21;
            int th = (sprR >= 16) ? 12 : 10;
            drawTrainSprite(hdc, cx, cy, tw, th, g_trainKey, g_trainBoarded);
            break;
        }
        case SLOT_CARRIER:
            drawCarrierSprite(hdc, cx, cy, sprR);
            break;
        case SLOT_OBS_TOKEN:
            drawClockTokenSprite(hdc, cx, cy, sprR);
            break;
        case SLOT_DONE_PILL: {
            COLORREF bg = (flag != 0) ? CLR_EMERALD_BG : CLR_BTN_BG;
            COLORREF bd = (flag != 0) ? CLR_EMERALD : CLR_BORDER_LILAC;
            drawPillBadge(hdc, cx - 28, cy - 8, cx + 28, cy + 10, lbl, bg, bd, lblClr, g_fontTiny);
            return;
        }
        default:
            break;
    }

    int lblY1 = cy + sprR + 1;
    drawTextBox(hdc, cx - halfW, lblY1, cx + halfW, lblY1 + 14,
                lbl, g_fontTiny, lblClr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static void drawRoomVisualSprites(HDC hdc, int f, int r, const RECT& rc, bool isPlayer) {
    int kinds[3];
    char labels[3][18];
    int flags[3];
    COLORREF clrs[3];
    int count = 0;

    if (isPlayer) {
        addRoomSlot(kinds, labels, flags, clrs, count, SLOT_PLAYER, "YOU", 0, CLR_AMBER_TEXT);
    }

    int code = f * 10 + r;
    if (code == 11 && !isPlayer) {
        addRoomSlot(kinds, labels, flags, clrs, count, SLOT_DONE_PILL, "START", 0, CLR_PLUM_SOFT);
    } else if (code == 12 && roomContainsEntity(f, r, '<')) {
        if (!g_hasMasterKey) {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_MASTER_KEY, "Master Key", 0, CLR_AMBER_TEXT);
        } else {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_DONE_PILL, "Key OK", 1, CLR_EMERALD);
        }
    } else if (code == 14 && roomContainsEntity(f, r, ')')) {
        int left = (!g_energyPack1 ? 1 : 0) + (!g_energyPack2 ? 1 : 0);
        if (left > 0) {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_ENERGY_PACK,
                        (left == 2) ? "+25 E x2" : "+25 E", left, CLR_EMERALD);
        } else {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_DONE_PILL, "Packs OK", 0, CLR_TEXT_MUTED);
        }
    } else if (code == 23 && roomContainsEntity(f, r, '\\')) {
        if (!g_toolkitTaken) {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_TOOLKIT, "Toolkit", 0, CLR_HEADER_PLUM);
        } else {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_DONE_PILL, "Kit OK", 0, CLR_TEXT_MUTED);
        }
    } else if (code == 32) {
        if (roomContainsEntity(f, r, '4')) {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_CLUE,
                        g_clue4 ? "Clue 4" : "Clue ?",
                        (g_clue4 ? 0x100 : 0) | '4', g_clue4 ? CLR_AMBER_TEXT : CLR_PLUM_SOFT);
        }
        if (roomContainsEntity(f, r, '*')) {
            if (!g_hasFuse && !g_fuseInstalled) {
                addRoomSlot(kinds, labels, flags, clrs, count, SLOT_FUSE, "Fuse", 0, CLR_TEAL_WINDOW);
            } else {
                addRoomSlot(kinds, labels, flags, clrs, count, SLOT_DONE_PILL, "Fuse OK", 0, CLR_TEXT_MUTED);
            }
        }
    } else if (code == 33 && roomContainsEntity(f, r, '~')) {
        addRoomSlot(kinds, labels, flags, clrs, count, SLOT_CAT,
                    g_catSecured ? "Secured" : "Cat!",
                    g_catSecured ? 1 : 0, g_catSecured ? CLR_EMERALD : CLR_CORAL);
    } else if (code == 34) {
        if (roomContainsEntity(f, r, ';')) {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_PANEL,
                        g_fuseInstalled ? "Panel OK" : "Panel",
                        g_fuseInstalled ? 1 : 0, g_fuseInstalled ? CLR_EMERALD : CLR_CORAL);
        }
        if (roomContainsEntity(f, r, '(')) {
            if (!g_liftPass) {
                addRoomSlot(kinds, labels, flags, clrs, count, SLOT_LIFT_PASS, "Lift Pass", 0, CLR_HEADER_PLUM);
            } else {
                addRoomSlot(kinds, labels, flags, clrs, count, SLOT_DONE_PILL, "Pass OK", 1, CLR_EMERALD);
            }
        }
    } else if (code == 41 && roomContainsEntity(f, r, '!')) {
        addRoomSlot(kinds, labels, flags, clrs, count, SLOT_PASSENGER,
                    g_passengerRescued ? "Rescued" : "Passenger!",
                    g_passengerRescued ? 1 : 0, g_passengerRescued ? CLR_EMERALD : CLR_CORAL);
    } else if (code == 42) {
        bool any = false;
        if (roomContainsEntity(f, r, '%') && !g_medkit && !g_passengerRescued) {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_MEDKIT, "Medkit", 0, CLR_CORAL);
            any = true;
        }
        if (roomContainsEntity(f, r, '$') && !g_emergencyCard) {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_EMG_CARD, "Emg Card", 0, CLR_CORAL);
            any = true;
        }
        if (!any) {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_DONE_PILL, "Med OK", 0, CLR_TEXT_MUTED);
        }
    } else if (code == 43 && roomContainsEntity(f, r, '2')) {
        addRoomSlot(kinds, labels, flags, clrs, count, SLOT_CLUE,
                    g_clue2 ? "Clue 2" : "Inspect",
                    (g_clue2 ? 0x100 : 0) | '2', g_clue2 ? CLR_AMBER_TEXT : CLR_PLUM_SOFT);
    } else if (code == 51) {
        if (roomContainsEntity(f, r, '7')) {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_CLUE,
                        g_clue7 ? "Clue 7" : "Clue ?",
                        (g_clue7 ? 0x100 : 0) | '7', g_clue7 ? CLR_AMBER_TEXT : CLR_PLUM_SOFT);
        }
        if (roomContainsEntity(f, r, '^')) {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_CABINET,
                        g_cabinetUnlocked ? "Open" : "Cabinet",
                        g_cabinetUnlocked ? 1 : 0, g_cabinetUnlocked ? CLR_EMERALD : CLR_CORAL);
        }
    } else if (code == 52) {
        // Train sprite appears ONLY here at F5-R2 (Train Boarding Platform)
        const char* tLbl = g_trainBoarded ? "BOARDED!" : (g_trainKey ? "BOARD!" : "LAST TRAIN");
        COLORREF tClr = g_trainBoarded ? CLR_EMERALD : (g_trainKey ? CLR_AMBER_TEXT : CLR_HEADER_PLUM);
        addRoomSlot(kinds, labels, flags, clrs, count, SLOT_TRAIN, tLbl, 0, tClr);
    } else if (code == 53 && roomContainsEntity(f, r, '@')) {
        if (!g_catCarrier) {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_CARRIER, "Carrier", 0, CLR_AMBER_TEXT);
        } else {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_DONE_PILL, "Carr OK", 0, CLR_TEXT_MUTED);
        }
    } else if (code == 54 && roomContainsEntity(f, r, '&')) {
        // F5-R4 (Observation Deck) displays ONLY the Observation/Time Token icon
        if (!g_obsToken) {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_OBS_TOKEN, "+15 Time", 0, CLR_EMERALD);
        } else {
            addRoomSlot(kinds, labels, flags, clrs, count, SLOT_DONE_PILL, "Time OK", 1, CLR_EMERALD);
        }
    }

    if (count == 0) return;

    int zoneTop = rc.top + 38;
    int zoneBot = rc.bottom - 4;
    int zoneH = zoneBot - zoneTop;
    int sprY = zoneTop + (zoneH * 42) / 100;
    int centerX = (rc.left + rc.right) / 2;
    int roomW = rc.right - rc.left;

    int sprR = (zoneH >= 52) ? 17 : 13;
    if (count == 2) sprR = (zoneH >= 52) ? 15 : 12;
    if (count >= 3) sprR = (zoneH >= 52) ? 13 : 10;

    int slotW = (roomW - 12) / count;
    int startX = rc.left + 6 + slotW / 2;
    if (count == 1) startX = centerX;

    for (int i = 0; i < count; ++i) {
        int sx = (count == 1) ? centerX : (startX + i * slotW);
        drawRoomSlotItem(hdc, kinds[i], sx, sprY, sprR, flags[i], labels[i], clrs[i], slotW / 2);
    }
}

static void drawHeaderBar(HDC hdc, int clientW) {
    int hdrH = (g_leftPanelRect.top >= 60) ? 56 : 50;
    float tint = getPanelTintAmount();
    COLORREF hdrBg = lerpColor(CLR_HEADER_PLUM, CLR_DANGER_HDR, tint * 0.85f);
    COLORREF hdrAccent = (g_dangerLevel >= 0.70f)
        ? lerpColor(CLR_CORAL, RGB(235, 36, 56), g_dangerPulse)
        : lerpColor(CLR_GOLD, CLR_CORAL, tint * 0.75f);
    fillRectSolid(hdc, 0, 0, clientW, hdrH - 2, hdrBg);
    fillRectSolid(hdc, 0, hdrH - 2, clientW, hdrH, hdrAccent);

    int midY = (hdrH - 2) / 2;
    drawTrainSprite(hdc, 30, midY, 16, 8, g_trainKey, g_trainBoarded);
    drawTextBox(hdc, 56, 4, 620, midY + 3, "THE LAST TRAIN - RESCUE & EXPLORATION",
                g_fontTitle, CLR_CARD_WHITE, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    drawTextBox(hdc, 56, midY + 2, 620, hdrH - 4, "2D Graphical Facility Blueprint & Vector Sprite Edition",
                g_fontSubtitle, RGB(0xDF, 0xD3, 0xF2), DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    int pillY1 = midY - 14;
    int pillY2 = midY + 14;
    int rightEdge = clientW - 14;
    if (g_godMode) {
        drawPillBadge(hdc, rightEdge - 108, pillY1, rightEdge, pillY2, "GOD MODE",
                      CLR_GOLD, CLR_CARD_WHITE, CLR_TEXT_MAIN, g_fontSmallBold);
        rightEdge -= 118;
    }

    char stepBuf[32];
    safeCopyStr(stepBuf, sizeof(stepBuf), "Step: ");
    appendInt(stepBuf, sizeof(stepBuf), g_steps);
    drawPillBadge(hdc, rightEdge - 88, pillY1, rightEdge, pillY2, stepBuf,
                  CLR_PLUM_DARK, CLR_PLUM_SOFT, CLR_CARD_WHITE, g_fontSmallBold);
    rightEdge -= 98;

    const char* roomName = "Unknown";
    if (isValidRoomCoords(g_floor, g_room)) roomName = g_roomNames[g_floor - 1][g_room - 1];
    char locBuf[96];
    safeCopyStr(locBuf, sizeof(locBuf), "F");
    appendInt(locBuf, sizeof(locBuf), g_floor);
    appendStr(locBuf, sizeof(locBuf), "-R");
    appendInt(locBuf, sizeof(locBuf), g_room);
    appendStr(locBuf, sizeof(locBuf), "  ");
    appendStr(locBuf, sizeof(locBuf), roomName);
    drawPillBadge(hdc, rightEdge - 265, pillY1, rightEdge, pillY2, locBuf,
                  CLR_CARD_WHITE, CLR_GOLD, CLR_HEADER_PLUM, g_fontSmallBold);
    rightEdge -= 275;

    if (g_dangerLevel >= 0.70f && rightEdge - 228 >= 520) {
        COLORREF critBg = lerpColor(CLR_CORAL, RGB(235, 36, 56), g_dangerPulse);
        COLORREF critBorder = lerpColor(CLR_CARD_WHITE, CLR_GOLD, g_dangerPulse);
        drawPillBadge(hdc, rightEdge - 228, pillY1, rightEdge, pillY2,
                      "CRITICAL: LOW ENERGY / TIME",
                      critBg, critBorder, CLR_CARD_WHITE, g_fontSmallBold);
    }
}

static void drawBlueprintPanel(HDC hdc) {
    COLORREF panelSurf = getPanelSurfaceColor();
    COLORREF panelBord = getPanelBorderColor();
    fillRoundBox(hdc, g_leftPanelRect.left, g_leftPanelRect.top,
                 g_leftPanelRect.right, g_leftPanelRect.bottom, 14,
                 panelSurf, panelBord, 1);

    int hdrX = g_leftPanelRect.left + 16;
    int hdrY = g_leftPanelRect.top + 8;
    drawTextBox(hdc, hdrX, hdrY, g_leftPanelRect.left + 440, hdrY + 20,
                "FACILITY BLUEPRINT (5 FLOORS x 4 ROOMS)", g_fontSection, CLR_HEADER_PLUM,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    drawTextBox(hdc, g_leftPanelRect.left + 440, hdrY, g_leftPanelRect.right - 16, hdrY + 20,
                "Click any highlighted adjacent room to MOVE", g_fontSmall, CLR_TEXT_MUTED,
                DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    // Legend strip
    int legY = hdrY + 22;
    int lx = hdrX;
    drawPillBadge(hdc, lx, legY, lx + 96, legY + 19, "D Door (-2E,-1T)",
                  CLR_EMERALD_BG, CLR_EMERALD, CLR_EMERALD, g_fontTiny);
    lx += 102;
    drawPillBadge(hdc, lx, legY, lx + 110, legY + 19, "W Window (-3E,-2T)",
                  CLR_TEAL_BG, CLR_TEAL_WINDOW, CLR_TEAL_WINDOW, g_fontTiny);
    lx += 116;
    drawPillBadge(hdc, lx, legY, lx + 78, legY + 19, "L Locked",
                  CLR_CORAL_BG, CLR_CORAL, CLR_CORAL, g_fontTiny);
    lx += 84;
    drawPillBadge(hdc, lx, legY, lx + 64, legY + 19, "# Wall",
                  CLR_BTN_BG, CLR_TEXT_MUTED, CLR_TEXT_MUTED, g_fontTiny);
    lx += 70;
    drawPillBadge(hdc, lx, legY, lx + 76, legY + 19, "S1-S3 Stairs",
                  CLR_VIOLET_BG, CLR_VIOLET_STAIR, CLR_VIOLET_STAIR, g_fontTiny);
    lx += 82;
    drawPillBadge(hdc, lx, legY, lx + 114, legY + 19, "L1/L2 Lifts (-4E,-3T)",
                  CLR_BTN_BG, CLR_HEADER_PLUM, CLR_HEADER_PLUM, g_fontTiny);
    lx += 120;
    drawPillBadge(hdc, lx, legY, lx + 76, legY + 19, "Player Hero",
                  CLR_GOLD_BG, CLR_GOLD, CLR_AMBER_TEXT, g_fontTiny);

    // 1. Floor tags & vertical Stairs (strictly from g_connections)
    int stairNum = 0;
    for (int f = 1; f <= MAX_FLOORS; ++f) {
        RECT r1 = g_roomRects[f - 1][0];
        int tagX1 = g_leftPanelRect.left + 14;
        int tagX2 = tagX1 + 32;
        int tagCy = (r1.top + r1.bottom) / 2;
        char fBuf[8];
        safeCopyStr(fBuf, sizeof(fBuf), "F");
        appendInt(fBuf, sizeof(fBuf), f);
        drawPillBadge(hdc, tagX1, tagCy - 12, tagX2, tagCy + 12, fBuf,
                      CLR_HEADER_PLUM, CLR_PLUM_DARK, CLR_CARD_WHITE, g_fontSmallBold);

        if (f < MAX_FLOORS) {
            for (int r = 1; r <= MAX_ROOMS; ++r) {
                if (getConnection(f, r, f + 1, r) == CONN_STAIR) {
                    stairNum += 1;
                    RECT rLo = g_roomRects[f - 1][r - 1];
                    RECT rHi = g_roomRects[f][r - 1];
                    int cyLo = (rLo.top + rLo.bottom) / 2;
                    int cyHi = (rHi.top + rHi.bottom) / 2;
                    int sx = rLo.left - 18;
                    drawLineStyled(hdc, rHi.left, cyHi, sx, cyHi, CLR_VIOLET_STAIR, 2, PS_SOLID);
                    drawLineStyled(hdc, sx, cyHi, sx, cyLo, CLR_VIOLET_STAIR, 3, PS_SOLID);
                    drawLineStyled(hdc, sx, cyLo, rLo.left, cyLo, CLR_VIOLET_STAIR, 2, PS_SOLID);

                    int midY = (cyHi + cyLo) / 2;
                    char sLbl[8];
                    safeCopyStr(sLbl, sizeof(sLbl), "S");
                    appendInt(sLbl, sizeof(sLbl), stairNum);
                    drawPillBadge(hdc, sx - 13, midY - 10, sx + 13, midY + 10, sLbl,
                                  CLR_VIOLET_BG, CLR_VIOLET_STAIR, CLR_VIOLET_STAIR, g_fontTiny);
                }
            }
        }
    }

    // 2. Lift 1 shaft strictly from g_connections
    {
        bool hasLift1 = false;
        int minL1F = MAX_FLOORS + 1;
        int maxL1F = 0;
        for (int f1 = 1; f1 <= MAX_FLOORS; ++f1) {
            for (int r1 = 1; r1 <= MAX_ROOMS; ++r1) {
                for (int f2 = 1; f2 <= MAX_FLOORS; ++f2) {
                    for (int r2 = 1; r2 <= MAX_ROOMS; ++r2) {
                        if (getConnection(f1, r1, f2, r2) == CONN_LIFT1) {
                            hasLift1 = true;
                            if (f1 < minL1F) minL1F = f1;
                            if (f1 > maxL1F) maxL1F = f1;
                        }
                    }
                }
            }
        }
        if (hasLift1 && minL1F < maxL1F) {
            RECT topR2 = g_roomRects[maxL1F - 1][1];
            RECT topR3 = g_roomRects[maxL1F - 1][2];
            RECT botR2 = g_roomRects[minL1F - 1][1];
            int shaftX = (topR2.right + topR3.left) / 2;
            int topY = (topR2.top + topR2.bottom) / 2;
            int botY = (botR2.top + botR2.bottom) / 2;

            for (int f = minL1F; f <= maxL1F; ++f) {
                bool dockLeft = false;
                bool dockRight = false;
                for (int of = 1; of <= MAX_FLOORS; ++of) {
                    for (int oroom = 1; oroom <= MAX_ROOMS; ++oroom) {
                        if (getConnection(f, 2, of, oroom) == CONN_LIFT1) dockLeft = true;
                        if (getConnection(f, 3, of, oroom) == CONN_LIFT1) dockRight = true;
                    }
                }
                RECT rr2 = g_roomRects[f - 1][1];
                RECT rr3 = g_roomRects[f - 1][2];
                int cy = (rr2.top + rr2.bottom) / 2;
                if (dockLeft)  drawLineStyled(hdc, rr2.right, cy, shaftX, cy, CLR_HEADER_PLUM, 2, PS_SOLID);
                if (dockRight) drawLineStyled(hdc, shaftX, cy, rr3.left, cy, CLR_HEADER_PLUM, 2, PS_SOLID);
            }

            fillRoundBox(hdc, shaftX - 8, topY - 4, shaftX + 8, botY + 4, 6,
                         CLR_BTN_BG, CLR_HEADER_PLUM, 2);
            int midY = (topY + botY) / 2;
            drawPillBadge(hdc, shaftX - 14, midY - 10, shaftX + 14, midY + 10, "L1",
                          CLR_HEADER_PLUM, CLR_GOLD, CLR_CARD_WHITE, g_fontTiny);
        }
    }

    // 3. Lift 2 shaft on right side of R4 strictly from g_connections & state flags
    {
        bool lift2Online = g_fuseInstalled && g_liftPass;
        bool lift2Emg = !lift2Online && g_emergencyCard && g_emergencyTrips > 0;
        COLORREF l2Color = lift2Online ? CLR_EMERALD : (lift2Emg ? CLR_GOLD : CLR_CORAL);
        COLORREF l2Bg    = lift2Online ? CLR_EMERALD_BG : (lift2Emg ? CLR_GOLD_BG : CLR_CORAL_BG);
        COLORREF l2Text  = lift2Online ? CLR_EMERALD : (lift2Emg ? CLR_AMBER_TEXT : CLR_CORAL);

        bool hasL2[MAX_FLOORS];
        int minL2F = MAX_FLOORS + 1;
        int maxL2F = 0;
        for (int f = 1; f <= MAX_FLOORS; ++f) {
            hasL2[f - 1] = false;
            for (int other = 1; other <= MAX_FLOORS; ++other) {
                if (other != f && getConnection(f, 4, other, 4) == CONN_LIFT2) {
                    hasL2[f - 1] = true;
                    break;
                }
            }
            if (hasL2[f - 1]) {
                if (f < minL2F) minL2F = f;
                if (f > maxL2F) maxL2F = f;
            }
        }

        if (minL2F < maxL2F) {
            RECT topR = g_roomRects[maxL2F - 1][3];
            RECT botR = g_roomRects[minL2F - 1][3];
            int shaftX = topR.right + 28;
            int topY = (topR.top + topR.bottom) / 2;
            int botY = (botR.top + botR.bottom) / 2;

            fillRoundBox(hdc, shaftX - 7, topY - 4, shaftX + 7, botY + 4, 6,
                         CLR_CARD_CREAM, l2Color, 2);

            for (int f = minL2F; f <= maxL2F; ++f) {
                RECT rr = g_roomRects[f - 1][3];
                int cy = (rr.top + rr.bottom) / 2;
                if (hasL2[f - 1]) {
                    drawLineStyled(hdc, rr.right, cy, shaftX - 7, cy, l2Color, 2, PS_SOLID);
                    drawPillBadge(hdc, shaftX - 15, cy - 11, shaftX + 15, cy + 11, "L2",
                                  l2Bg, l2Color, l2Text, g_fontTiny);
                } else {
                    drawPillBadge(hdc, shaftX - 11, cy - 8, shaftX + 11, cy + 8, "::",
                                  CLR_CARD_WHITE, CLR_BORDER_LILAC, CLR_TEXT_MUTED, g_fontTiny);
                }
            }
        }
    }

    // 4. Horizontal connections between adjacent rooms R1-R2, R2-R3, R3-R4
    for (int f = 1; f <= MAX_FLOORS; ++f) {
        for (int r = 1; r < MAX_ROOMS; ++r) {
            int conn = getConnection(f, r, f, r + 1);
            if (conn == CONN_NONE) continue;

            RECT leftR  = g_roomRects[f - 1][r - 1];
            RECT rightR = g_roomRects[f - 1][r];
            int x1 = leftR.right;
            int x2 = rightR.left;
            int cx = (x1 + x2) / 2;
            int cy = (leftR.top + leftR.bottom) / 2;

            if (conn == CONN_DOOR) {
                drawLineStyled(hdc, x1, cy, x2, cy, CLR_EMERALD, 3, PS_SOLID);
                drawPillBadge(hdc, cx - 11, cy - 9, cx + 11, cy + 9, "D",
                              CLR_EMERALD_BG, CLR_EMERALD, CLR_EMERALD, g_fontTiny);
            } else if (conn == CONN_WINDOW) {
                drawLineStyled(hdc, x1, cy, x2, cy, CLR_TEAL_WINDOW, 2, PS_DASH);
                drawPillBadge(hdc, cx - 11, cy - 9, cx + 11, cy + 9, "W",
                              CLR_TEAL_BG, CLR_TEAL_WINDOW, CLR_TEAL_WINDOW, g_fontTiny);
            } else if (conn == CONN_LOCKED_DOOR) {
                COLORREF lClr = g_doorUnlocked ? CLR_EMERALD : CLR_CORAL;
                drawLineStyled(hdc, x1, cy, x2, cy, lClr, 3, PS_SOLID);
                drawPadlockBadge(hdc, cx, cy, g_doorUnlocked);
            } else if (conn == CONN_WALL) {
                fillRectSolid(hdc, cx - 3, leftR.top + 10, cx + 3, leftR.bottom - 10, CLR_TEXT_MUTED);
                drawPillBadge(hdc, cx - 10, cy - 9, cx + 10, cy + 9, "#",
                              CLR_BTN_BG, CLR_TEXT_MUTED, CLR_TEXT_MAIN, g_fontTiny);
            }
        }
    }

    // 5. Room cards (5 floors x 4 rooms) with centered enlarged sprites
    for (int f = 1; f <= MAX_FLOORS; ++f) {
        for (int r = 1; r <= MAX_ROOMS; ++r) {
            RECT rc = g_roomRects[f - 1][r - 1];
            bool isPlayer = (f == g_floor && r == g_room);
            bool isReach = g_roomReachable[f - 1][r - 1];
            bool isHover = (g_hoverFloor == f && g_hoverRoom == r);
            bool isInsp  = g_inspected[f - 1][r - 1];

            float tint = getPanelTintAmount();
            COLORREF fillClr = (tint > 0.0f) ? lerpColor(CLR_CARD_CREAM, CLR_DANGER_ROOM, tint * 0.55f) : CLR_CARD_CREAM;
            COLORREF bordClr = (tint > 0.0f) ? lerpColor(CLR_BORDER_LILAC, CLR_CORAL, tint * 0.75f) : CLR_BORDER_LILAC;
            int bordW = 1;

            if (isPlayer) {
                fillClr = CLR_CARD_PLAYER;
                bordClr = CLR_GOLD;
                bordW = 3;
            } else if (isReach) {
                fillClr = isHover ? RGB(0xDC, 0xF5, 0xE8) : CLR_CARD_REACH;
                bordClr = g_roomUsesEmg[f - 1][r - 1] ? CLR_GOLD : CLR_EMERALD;
                bordW = isHover ? 3 : 2;
            } else if (isInsp) {
                fillClr = (tint > 0.0f) ? lerpColor(CLR_CARD_INSP, CLR_DANGER_ROOM, tint * 0.55f) : CLR_CARD_INSP;
                bordClr = isHover ? CLR_PLUM_SOFT : bordClr;
                bordW = isHover ? 2 : 1;
            } else if (isHover) {
                fillClr = CLR_BTN_BG;
                bordClr = CLR_PLUM_SOFT;
                bordW = 2;
            }

            fillRoundBox(hdc, rc.left, rc.top, rc.right, rc.bottom, 10, fillClr, bordClr, bordW);

            // Top strip: room tag + status pill
            char tag[12];
            buildRoomTag(tag, sizeof(tag), f, r);
            drawTextBox(hdc, rc.left + 8, rc.top + 3, rc.left + 64, rc.top + 20,
                        tag, g_fontSmallBold, isPlayer ? CLR_AMBER_TEXT : CLR_HEADER_PLUM,
                        DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            if (isPlayer) {
                drawPillBadge(hdc, rc.right - 66, rc.top + 3, rc.right - 6, rc.top + 19,
                              "*P* YOU", CLR_GOLD, CLR_AMBER_TEXT, CLR_TEXT_MAIN, g_fontTiny);
            } else if (isReach) {
                const char* goTxt = "MOVE";
                COLORREF gBg = CLR_EMERALD;
                COLORREF gBd = CLR_EMERALD;
                COLORREF gTx = CLR_CARD_WHITE;
                if (g_roomConnType[f - 1][r - 1] == CONN_NONE && g_godMode) {
                    goTxt = "WARP";
                    gBg = CLR_GOLD; gBd = CLR_AMBER_TEXT; gTx = CLR_TEXT_MAIN;
                } else if (g_roomUsesEmg[f - 1][r - 1]) {
                    goTxt = "EMG";
                    gBg = CLR_GOLD; gBd = CLR_AMBER_TEXT; gTx = CLR_TEXT_MAIN;
                }
                drawPillBadge(hdc, rc.right - 52, rc.top + 3, rc.right - 6, rc.top + 19,
                              goTxt, gBg, gBd, gTx, g_fontTiny);
            } else if (isInsp) {
                drawPillBadge(hdc, rc.right - 46, rc.top + 3, rc.right - 6, rc.top + 19,
                              "SEEN", CLR_BTN_BG, CLR_BORDER_LILAC, CLR_PLUM_SOFT, g_fontTiny);
            }

            // Room Name strip directly below tag
            drawTextBox(hdc, rc.left + 8, rc.top + 20, rc.right - 8, rc.top + 37,
                        g_roomNames[f - 1][r - 1], g_fontSmall, CLR_TEXT_MAIN,
                        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

            // Centered enlarged vector sprites
            drawRoomVisualSprites(hdc, f, r, rc, isPlayer);
        }
    }
}

static void drawProgressRow(HDC hdc, int x1, int y, int x2,
                            const char* label, int value, int maxVal, COLORREF barClr) {
    drawTextBox(hdc, x1, y, x1 + 64, y + 20, label, g_fontBold, CLR_TEXT_MAIN,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    char valBuf[32];
    valBuf[0] = '\0';
    appendInt(valBuf, sizeof(valBuf), value);
    appendStr(valBuf, sizeof(valBuf), " / ");
    appendInt(valBuf, sizeof(valBuf), maxVal);
    drawTextBox(hdc, x2 - 84, y, x2, y + 20, valBuf, g_fontSmallBold, CLR_TEXT_MAIN,
                DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    int trackX1 = x1 + 66;
    int trackX2 = x2 - 88;
    int trackY1 = y + 5;
    int trackY2 = y + 16;
    fillRoundBox(hdc, trackX1, trackY1, trackX2, trackY2, 6, CLR_TRACK_GRAY, CLR_BORDER_LILAC, 1);

    int clamped = clampInt(value, 0, maxVal);
    if (maxVal > 0 && clamped > 0) {
        int fillW = ((trackX2 - trackX1 - 2) * clamped) / maxVal;
        if (fillW < 6) fillW = 6;
        fillRoundBox(hdc, trackX1 + 1, trackY1 + 1, trackX1 + 1 + fillW, trackY2 - 1,
                     5, barClr, barClr, 0);
    }
}

static void drawRescueSpriteCard(HDC hdc, int x1, int y1, int x2, int y2,
                                 int kind, bool active, const char* title, const char* status) {
    COLORREF bg = active ? CLR_EMERALD_BG : CLR_CARD_CREAM;
    COLORREF bd = active ? CLR_EMERALD : (kind == 2 ? CLR_BORDER_LILAC : CLR_CORAL);
    COLORREF st = active ? CLR_EMERALD : (kind == 2 ? CLR_TEXT_MUTED : CLR_CORAL);

    fillRoundBox(hdc, x1, y1, x2, y2, 10, bg, bd, active ? 2 : 1);

    int spCx = x1 + 19;
    int spCy = (y1 + y2) / 2;
    if (kind == 0) {
        drawPassengerSprite(hdc, spCx, spCy, 13, active);
    } else if (kind == 1) {
        drawCatSprite(hdc, spCx, spCy, 13, active);
    } else {
        drawKeySprite(hdc, spCx, spCy, 13, true, active);
    }

    drawTextBox(hdc, x1 + 36, y1 + 4, x2 - 4, spCy + 1, title, g_fontTiny, CLR_TEXT_MAIN,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    drawTextBox(hdc, x1 + 36, spCy - 1, x2 - 4, y2 - 4, status, g_fontTiny, st,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static void drawSidebar(HDC hdc) {
    // ------------------------------------------------------------------------
    // Card 1: Telemetry & Resource Bars
    // ------------------------------------------------------------------------
    fillRoundBox(hdc, g_teleCardRect.left, g_teleCardRect.top,
                 g_teleCardRect.right, g_teleCardRect.bottom, 12,
                 getPanelSurfaceColor(), getPanelBorderColor(), 1);
    int tx1 = g_teleCardRect.left + 14;
    int tx2 = g_teleCardRect.right - 14;
    drawTextBox(hdc, tx1, g_teleCardRect.top + 6, tx2, g_teleCardRect.top + 26,
                "MISSION TELEMETRY", g_fontSection, CLR_HEADER_PLUM,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    COLORREF eClr = (g_energy > 50) ? CLR_EMERALD : ((g_energy > 20) ? CLR_GOLD : CLR_CORAL);
    int timeCap = (g_time > DEFAULT_TIME) ? MAX_TIME : DEFAULT_TIME;
    COLORREF tClr = (g_time > 20) ? CLR_EMERALD : ((g_time > 10) ? CLR_GOLD : CLR_CORAL);
    COLORREF sClr = (g_score >= MAX_TOTAL_SCORE) ? CLR_EMERALD : CLR_GOLD;

    int barArea = (g_teleCardRect.bottom - g_teleCardRect.top) - 34;
    int stepY = barArea / 3;
    if (stepY < 20) stepY = 20;
    int ry = g_teleCardRect.top + 28;
    drawProgressRow(hdc, tx1, ry, tx2, "Energy", g_energy, MAX_RESOURCE, eClr);
    drawProgressRow(hdc, tx1, ry + stepY, tx2, "Time", g_time, timeCap, tClr);
    drawProgressRow(hdc, tx1, ry + 2 * stepY, tx2, "Score", g_score, MAX_TOTAL_SCORE, sClr);

    // ------------------------------------------------------------------------
    // Card 2: Clues & Rescue Sprite Tracker
    // ------------------------------------------------------------------------
    fillRoundBox(hdc, g_cluesCardRect.left, g_cluesCardRect.top,
                 g_cluesCardRect.right, g_cluesCardRect.bottom, 12,
                 getPanelSurfaceColor(), getPanelBorderColor(), 1);
    int cx1 = g_cluesCardRect.left + 14;
    int cx2 = g_cluesCardRect.right - 14;
    drawTextBox(hdc, cx1, g_cluesCardRect.top + 6, cx2, g_cluesCardRect.top + 24,
                "CLUES & RESCUE TRACKER", g_fontSection, CLR_HEADER_PLUM,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    int row1Y = g_cluesCardRect.top + 28;
    int pillH = 26;
    drawTextBox(hdc, cx1, row1Y, cx1 + 48, row1Y + pillH, "Clues:", g_fontBold, CLR_TEXT_MAIN,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    const bool clueFound[3] = { g_clue4, g_clue2, g_clue7 };
    const char* clueDigit[3] = { "4", "2", "7" };
    int slotX = cx1 + 48;
    for (int i = 0; i < 3; ++i) {
        drawPillBadge(hdc, slotX, row1Y, slotX + 28, row1Y + pillH,
                      clueFound[i] ? clueDigit[i] : "_",
                      clueFound[i] ? CLR_GOLD_BG : CLR_BTN_BG,
                      clueFound[i] ? CLR_GOLD : CLR_BORDER_LILAC,
                      clueFound[i] ? CLR_AMBER_TEXT : CLR_TEXT_MUTED,
                      g_fontBold);
        slotX += 32;
    }

    // Lift 2 Status + EmgTrips
    char l2Buf[48];
    COLORREF l2Bg = CLR_CORAL_BG;
    COLORREF l2Bd = CLR_CORAL;
    COLORREF l2Tx = CLR_CORAL;
    if (g_fuseInstalled && g_liftPass) {
        safeCopyStr(l2Buf, sizeof(l2Buf), "Lift2: ONLINE (Emg:");
        appendInt(l2Buf, sizeof(l2Buf), g_emergencyTrips);
        appendStr(l2Buf, sizeof(l2Buf), ")");
        l2Bg = CLR_EMERALD_BG; l2Bd = CLR_EMERALD; l2Tx = CLR_EMERALD;
    } else if (g_emergencyCard && g_emergencyTrips > 0) {
        safeCopyStr(l2Buf, sizeof(l2Buf), "Lift2: EMG (Emg:");
        appendInt(l2Buf, sizeof(l2Buf), g_emergencyTrips);
        appendStr(l2Buf, sizeof(l2Buf), ")");
        l2Bg = CLR_GOLD_BG; l2Bd = CLR_GOLD; l2Tx = CLR_AMBER_TEXT;
    } else {
        safeCopyStr(l2Buf, sizeof(l2Buf), "Lift2: OFFLINE (Emg:");
        appendInt(l2Buf, sizeof(l2Buf), g_emergencyTrips);
        appendStr(l2Buf, sizeof(l2Buf), ")");
    }
    drawPillBadge(hdc, slotX + 6, row1Y, cx2, row1Y + pillH, l2Buf, l2Bg, l2Bd, l2Tx, g_fontTiny);

    // Row 2: Sprite status cards for Passenger, Cat, and Train Key
    int row2Y1 = row1Y + pillH + 8;
    int row2Y2 = g_cluesCardRect.bottom - 8;
    int cardW = (cx2 - cx1 - 12) / 3;
    drawRescueSpriteCard(hdc, cx1, row2Y1, cx1 + cardW, row2Y2,
                         0, g_passengerRescued, "Passenger", g_passengerRescued ? "RESCUED" : "INJURED");
    drawRescueSpriteCard(hdc, cx1 + cardW + 6, row2Y1, cx1 + 2 * cardW + 6, row2Y2,
                         1, g_catSecured, "Cat", g_catSecured ? "SECURED" : "STRANDED");
    drawRescueSpriteCard(hdc, cx1 + 2 * cardW + 12, row2Y1, cx2, row2Y2,
                         2, g_trainKey, "Train Key", g_trainKey ? "READY" : "LOCKED");

    // ------------------------------------------------------------------------
    // Card 3: Visual Inventory Sprite Cards
    // ------------------------------------------------------------------------
    fillRoundBox(hdc, g_invCardRect.left, g_invCardRect.top,
                 g_invCardRect.right, g_invCardRect.bottom, 12,
                 getPanelSurfaceColor(), getPanelBorderColor(), 1);

    int ix1 = g_invCardRect.left + 14;
    int ix2 = g_invCardRect.right - 14;
    int invDisplayCap = (g_inventoryCount > UI_INVENTORY_DISPLAY_CAP) ? MAX_INVENTORY : UI_INVENTORY_DISPLAY_CAP;
    char invTitle[48];
    safeCopyStr(invTitle, sizeof(invTitle), "INVENTORY (");
    appendInt(invTitle, sizeof(invTitle), g_inventoryCount);
    appendStr(invTitle, sizeof(invTitle), " / ");
    appendInt(invTitle, sizeof(invTitle), invDisplayCap);
    appendStr(invTitle, sizeof(invTitle), ")");
    drawTextBox(hdc, ix1, g_invCardRect.top + 6, ix1 + 190, g_invCardRect.top + 26,
                invTitle, g_fontSection, CLR_HEADER_PLUM, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    drawTextBox(hdc, ix1 + 180, g_invCardRect.top + 6, ix2, g_invCardRect.top + 26,
                "Click item to USE", g_fontSmall, CLR_TEXT_MUTED, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    if (g_inventoryCount == 0) {
        drawTextBox(hdc, ix1, g_invCardRect.top + 32, ix2, g_invCardRect.bottom - 10,
                    "[Empty] - Explore rooms and COLLECT items.",
                    g_fontBody, CLR_TEXT_MUTED, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
    } else {
        for (int i = 0; i < g_invHitCount; ++i) {
            RECT rc = g_invRects[i];
            bool hov = (g_hoverInv == i);
            COLORREF bg = g_invUsable[i] ? (hov ? CLR_EMERALD_BG : CLR_BTN_BG)
                                         : (hov ? CLR_BTN_HOVER : CLR_CARD_CREAM);
            COLORREF bd = g_invUsable[i] ? CLR_EMERALD : CLR_BORDER_LILAC;
            COLORREF tx = g_invUsable[i] ? CLR_HEADER_PLUM : CLR_TEXT_MAIN;

            fillRoundBox(hdc, rc.left, rc.top, rc.right, rc.bottom, 8, bg, bd, 1);

            int sprR = ((rc.bottom - rc.top) >= 26) ? 10 : 8;
            int sprCx = rc.left + 15;
            int sprCy = (rc.top + rc.bottom) / 2;
            drawInventoryItemSprite(hdc, g_inventory[i], sprCx, sprCy, sprR);

            int txtRight = g_invUsable[i] ? (rc.right - 34) : (rc.right - 6);
            drawTextBox(hdc, rc.left + 30, rc.top, txtRight, rc.bottom,
                        g_inventory[i], g_fontSmallBold, tx,
                        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (g_invUsable[i]) {
                drawPillBadge(hdc, rc.right - 32, rc.top + 4, rc.right - 4, rc.bottom - 4,
                              "USE", CLR_EMERALD, CLR_EMERALD, CLR_CARD_WHITE, g_fontTiny);
            }
        }
    }

    // ------------------------------------------------------------------------
    // Card 4: Quick Actions & Context USE Controls
    // ------------------------------------------------------------------------
    fillRoundBox(hdc, g_actionsCardRect.left, g_actionsCardRect.top,
                 g_actionsCardRect.right, g_actionsCardRect.bottom, 12,
                 getPanelSurfaceColor(), getPanelBorderColor(), 1);

    int ax1 = g_actionsCardRect.left + 14;
    int ax2 = g_actionsCardRect.right - 14;
    drawTextBox(hdc, ax1, g_actionsCardRect.top + 6, ax2, g_actionsCardRect.top + 25,
                "QUICK ACTIONS", g_fontSection, CLR_HEADER_PLUM, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    if (g_btnCount > 7) {
        int subY = g_btnRects[7].top - 18;
        drawTextBox(hdc, ax1, subY, ax2, subY + 17,
                    "USE ITEMS & 427 KEYPAD", g_fontSmallBold, CLR_PLUM_SOFT,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    for (int i = 0; i < g_btnCount; ++i) {
        RECT rc = g_btnRects[i];
        bool hov = (g_hoverBtn == i);
        COLORREF bg = CLR_BTN_BG;
        COLORREF bd = CLR_BORDER_LILAC;
        COLORREF tx = CLR_TEXT_MAIN;

        switch (g_btnKinds[i]) {
            case BTN_KIND_PRIMARY:
                bg = hov ? CLR_PLUM_DARK : CLR_HEADER_PLUM;
                bd = CLR_PLUM_DARK;
                tx = CLR_CARD_WHITE;
                break;
            case BTN_KIND_EMERALD:
                bg = hov ? RGB(0x16, 0x73, 0x48) : CLR_EMERALD;
                bd = CLR_EMERALD;
                tx = CLR_CARD_WHITE;
                break;
            case BTN_KIND_GOLD:
                bg = hov ? RGB(0xD4, 0x97, 0x2A) : CLR_GOLD;
                bd = CLR_AMBER_TEXT;
                tx = CLR_TEXT_MAIN;
                break;
            case BTN_KIND_CORAL:
                bg = hov ? CLR_CORAL : CLR_CORAL_BG;
                bd = CLR_CORAL;
                tx = hov ? CLR_CARD_WHITE : CLR_CORAL;
                break;
            default:
                bg = hov ? CLR_BTN_HOVER : CLR_BTN_BG;
                bd = hov ? CLR_PLUM_SOFT : CLR_BORDER_LILAC;
                tx = CLR_TEXT_MAIN;
                break;
        }
        fillRoundBox(hdc, rc.left, rc.top, rc.right, rc.bottom, 8, bg, bd, 1);
        drawTextBox(hdc, rc.left + 3, rc.top, rc.right - 3, rc.bottom,
                    g_btnLabels[i], g_fontSmallBold, tx,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
}

static void drawBottomBar(HDC hdc) {
    fillRoundBox(hdc, g_bottomBarRect.left, g_bottomBarRect.top,
                 g_bottomBarRect.right, g_bottomBarRect.bottom, 12,
                 getPanelSurfaceColor(), getPanelBorderColor(), 1);

    // 3-Line Rolling Feedback Log Container
    int fbX1 = g_bottomBarRect.left + 12;
    int fbY1 = g_bottomBarRect.top + 6;
    int fbX2 = g_bottomBarRect.right - 12;
    int fbY2 = g_editFrameRect.top - 6;

    fillRoundBox(hdc, fbX1, fbY1, fbX2, fbY2, 8, CLR_CARD_CREAM, CLR_BORDER_LILAC, 1);

    int innerH = (fbY2 - fbY1) - 4;
    int rowH = innerH / MAX_LOG_LINES;
    if (rowH < 18) rowH = 18;

    for (int i = 0; i < MAX_LOG_LINES; ++i) {
        if (i >= g_logCount) break;
        bool isLatest = (i == g_logCount - 1);
        bool ok = g_logOk[i];

        int ry1 = fbY1 + 2 + i * rowH;
        int ry2 = ry1 + rowH - 2;
        if (ry2 > fbY2 - 2) ry2 = fbY2 - 2;

        COLORREF pillBg = isLatest ? (ok ? CLR_EMERALD : CLR_CORAL)
                                   : (ok ? CLR_EMERALD_BG : CLR_CORAL_BG);
        COLORREF pillBd = ok ? CLR_EMERALD : CLR_CORAL;
        COLORREF pillTx = isLatest ? CLR_CARD_WHITE : pillBd;
        COLORREF msgClr = ok ? (isLatest ? CLR_EMERALD : CLR_TEXT_MAIN)
                             : (isLatest ? CLR_CORAL : RGB(0x9E, 0x35, 0x42));

        if (isLatest) {
            fillRoundBox(hdc, fbX1 + 3, ry1, fbX2 - 3, ry2, 6,
                         ok ? CLR_EMERALD_BG : CLR_CORAL_BG, pillBd, 1);
        }

        drawPillBadge(hdc, fbX1 + 6, ry1 + 2, fbX1 + 80, ry2 - 2,
                      ok ? "OK" : "REJECTED",
                      pillBg, pillBd, pillTx, g_fontTiny);

        drawTextBox(hdc, fbX1 + 88, ry1, fbX2 - 8, ry2,
                    g_logMsgs[i], isLatest ? g_fontSmallBold : g_fontSmall, msgClr,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    drawTextBox(hdc, fbX1, g_editFrameRect.top, g_editFrameRect.left - 6, g_editFrameRect.bottom,
                "CMD >", g_fontSection, CLR_HEADER_PLUM, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    fillRoundBox(hdc, g_editFrameRect.left, g_editFrameRect.top,
                 g_editFrameRect.right, g_editFrameRect.bottom, 8,
                 CLR_CARD_WHITE, CLR_PLUM_SOFT, 1);

    COLORREF exBg = g_hoverExec ? CLR_PLUM_DARK : CLR_HEADER_PLUM;
    fillRoundBox(hdc, g_execBtnRect.left, g_execBtnRect.top,
                 g_execBtnRect.right, g_execBtnRect.bottom, 8,
                 exBg, CLR_PLUM_DARK, 1);
    drawTextBox(hdc, g_execBtnRect.left, g_execBtnRect.top,
                g_execBtnRect.right, g_execBtnRect.bottom,
                "EXECUTE", g_fontBold, CLR_CARD_WHITE, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    COLORREF clBg = g_hoverClear ? CLR_BTN_HOVER : CLR_BTN_BG;
    fillRoundBox(hdc, g_clearBtnRect.left, g_clearBtnRect.top,
                 g_clearBtnRect.right, g_clearBtnRect.bottom, 8,
                 clBg, CLR_BORDER_LILAC, 1);
    drawTextBox(hdc, g_clearBtnRect.left, g_clearBtnRect.top,
                g_clearBtnRect.right, g_clearBtnRect.bottom,
                "CLEAR", g_fontSmallBold, CLR_TEXT_MAIN, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void drawModalButtons(HDC hdc) {
    for (int i = 0; i < g_modalBtnCount; ++i) {
        RECT rc = g_modalBtnRects[i];
        bool hov = (g_hoverModalBtn == i);
        bool primary = (i == 0);
        COLORREF bg = primary ? (hov ? CLR_PLUM_DARK : CLR_HEADER_PLUM)
                              : (hov ? CLR_BTN_HOVER : CLR_BTN_BG);
        COLORREF bd = primary ? CLR_PLUM_DARK : CLR_BORDER_LILAC;
        COLORREF tx = primary ? CLR_CARD_WHITE : CLR_TEXT_MAIN;

        fillRoundBox(hdc, rc.left, rc.top, rc.right, rc.bottom, 10, bg, bd, 1);
        drawTextBox(hdc, rc.left, rc.top, rc.right, rc.bottom,
                    g_modalBtnLabels[i], g_fontBold, tx, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

static void drawOutcomeModal(HDC hdc) {
    dimOffscreenBuffer();

    RECT mc = g_modalCardRect;
    fillRoundBox(hdc, mc.left, mc.top, mc.right, mc.bottom, 16,
                 CLR_CARD_WHITE, CLR_HEADER_PLUM, 2);

    const char* title = "SIMULATION ENDED";
    const char* sub = "Session summary recorded.";
    COLORREF bannerClr = CLR_HEADER_PLUM;
    switch (g_outcome) {
        case OUTCOME_VICTORY_FULL:
            title = "FULL MISSION VICTORY!";
            sub = "All objectives, rescues, and Last Train extraction complete!";
            bannerClr = CLR_EMERALD;
            break;
        case OUTCOME_VICTORY_PARTIAL:
            title = "MISSION COMPLETE (EXTRACTION)";
            sub = "The Last Train departed safely with partial mission objectives.";
            bannerClr = CLR_GOLD;
            break;
        case OUTCOME_DEFEAT_ENERGY:
            title = "MISSION FAILED - ENERGY DEPLETED";
            sub = "Energy reached 0 before boarding The Last Train.";
            bannerClr = CLR_CORAL;
            break;
        case OUTCOME_DEFEAT_TIME:
            title = "MISSION FAILED - TIME EXPIRED";
            sub = "Time ran out before boarding The Last Train.";
            bannerClr = CLR_CORAL;
            break;
        case OUTCOME_QUIT:
            title = "SESSION TERMINATED BY USER";
            sub = "Simulation closed gracefully.";
            bannerClr = CLR_HEADER_PLUM;
            break;
        default:
            break;
    }

    COLORREF bannerTxt = (g_outcome == OUTCOME_VICTORY_PARTIAL) ? CLR_TEXT_MAIN : CLR_CARD_WHITE;
    fillRoundBox(hdc, mc.left + 12, mc.top + 12, mc.right - 12, mc.top + 86, 12,
                 bannerClr, bannerClr, 0);

    // Custom outcome sprite artwork in modal banner
    if (g_outcome == OUTCOME_VICTORY_FULL || g_outcome == OUTCOME_VICTORY_PARTIAL) {
        drawTrainSprite(hdc, mc.left + 52, mc.top + 49, 22, 11, true, true);
        drawCatSprite(hdc, mc.right - 46, mc.top + 49, 15, true);
        drawPassengerSprite(hdc, mc.right - 84, mc.top + 49, 15, g_passengerRescued);
    } else if (g_outcome == OUTCOME_DEFEAT_ENERGY) {
        drawEnergyPackSprite(hdc, mc.left + 48, mc.top + 49, 16);
    } else if (g_outcome == OUTCOME_DEFEAT_TIME) {
        drawClockTokenSprite(hdc, mc.left + 48, mc.top + 49, 16);
    } else {
        drawPlayerSprite(hdc, mc.left + 48, mc.top + 49, 16);
    }

    drawTextBox(hdc, mc.left + 96, mc.top + 18, mc.right - 96, mc.top + 54,
                title, g_fontTitle, bannerTxt, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    drawTextBox(hdc, mc.left + 96, mc.top + 54, mc.right - 96, mc.top + 78,
                sub, g_fontBody, bannerTxt, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // Big Score Box
    int scY1 = mc.top + 96;
    int scY2 = scY1 + 74;
    fillRoundBox(hdc, mc.left + 24, scY1, mc.right - 24, scY2, 10,
                 CLR_BG_LAVENDER, CLR_BORDER_LILAC, 1);

    char scoreStr[32];
    safeCopyStr(scoreStr, sizeof(scoreStr), "Final Score: ");
    appendInt(scoreStr, sizeof(scoreStr), g_score);
    appendStr(scoreStr, sizeof(scoreStr), " / ");
    appendInt(scoreStr, sizeof(scoreStr), MAX_TOTAL_SCORE);
    drawTextBox(hdc, mc.left + 32, scY1 + 4, mc.right - 32, scY1 + 44,
                scoreStr, g_fontBigScore, CLR_HEADER_PLUM, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    char statStr[160];
    safeCopyStr(statStr, sizeof(statStr), "Location: F");
    appendInt(statStr, sizeof(statStr), g_floor);
    appendStr(statStr, sizeof(statStr), "-R");
    appendInt(statStr, sizeof(statStr), g_room);
    appendStr(statStr, sizeof(statStr), "   |   Energy: ");
    appendInt(statStr, sizeof(statStr), g_energy);
    appendStr(statStr, sizeof(statStr), "/");
    appendInt(statStr, sizeof(statStr), MAX_RESOURCE);
    appendStr(statStr, sizeof(statStr), "   |   Time: ");
    appendInt(statStr, sizeof(statStr), g_time);
    appendStr(statStr, sizeof(statStr), "   |   Steps: ");
    appendInt(statStr, sizeof(statStr), g_steps);
    drawTextBox(hdc, mc.left + 32, scY1 + 44, mc.right - 32, scY2 - 6,
                statStr, g_fontBold, CLR_TEXT_MAIN, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // 12-item Objective Checklist
    int listY = scY2 + 10;
    drawTextBox(hdc, mc.left + 26, listY, mc.right - 26, listY + 20,
                "OBJECTIVE CHECKLIST", g_fontSection, CLR_HEADER_PLUM, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    listY += 24;

    const bool done[12] = {
        g_hasMasterKey, g_clue4, g_clue2, g_clue7,
        g_fuseInstalled, g_liftPass, g_cabinetUnlocked, g_trainKey,
        g_passengerRescued, g_catSecured, g_trainBoarded, g_fullVictory
    };
    const char* labels[12] = {
        "Master Key (10)", "Clue Digit 4 (10)", "Clue Digit 2 (10)", "Clue Digit 7 (10)",
        "Fuse Installed (20)", "Lift Pass (20)", "Cabinet 427 (30)", "Train Key (10)",
        "Passenger Rescued (100)", "Cat Secured (100)", "Train Boarded (100)", "Full Bonus (100)"
    };

    int listBot = mc.bottom - 84;
    int rowStep = (listBot - listY) / 6;
    if (rowStep < 22) rowStep = 22;
    if (rowStep > 30) rowStep = 30;
    int pillRowH = rowStep - 5;
    if (pillRowH < 18) pillRowH = 18;

    int colW = (mc.right - mc.left - 64) / 2;
    for (int i = 0; i < 12; ++i) {
        int col = i / 6;
        int row = i % 6;
        int rx = mc.left + 24 + col * (colW + 16);
        int ry = listY + row * rowStep;
        drawPillBadge(hdc, rx, ry, rx + colW, ry + pillRowH,
                      labels[i],
                      done[i] ? CLR_EMERALD_BG : CLR_CARD_CREAM,
                      done[i] ? CLR_EMERALD : CLR_BORDER_LILAC,
                      done[i] ? CLR_EMERALD : CLR_TEXT_MUTED,
                      g_fontSmallBold);
    }

    char outInfo[160];
    safeCopyStr(outInfo, sizeof(outInfo), "Summary report saved to: ");
    appendStr(outInfo, sizeof(outInfo), g_guiSummaryPath);
    drawTextBox(hdc, mc.left + 24, mc.bottom - 80, mc.right - 24, mc.bottom - 56,
                outInfo, g_fontSmall, CLR_TEXT_MUTED, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    drawModalButtons(hdc);
}

static void drawHelpModal(HDC hdc) {
    dimOffscreenBuffer();

    RECT mc = g_modalCardRect;
    fillRoundBox(hdc, mc.left, mc.top, mc.right, mc.bottom, 16,
                 CLR_CARD_WHITE, CLR_HEADER_PLUM, 2);

    fillRoundBox(hdc, mc.left + 12, mc.top + 12, mc.right - 12, mc.top + 64, 12,
                 CLR_HEADER_PLUM, CLR_HEADER_PLUM, 0);
    drawTextBox(hdc, mc.left + 24, mc.top + 14, mc.right - 24, mc.top + 42,
                "HELP & COMMAND REFERENCE", g_fontTitle, CLR_CARD_WHITE, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    drawTextBox(hdc, mc.left + 24, mc.top + 40, mc.right - 24, mc.top + 60,
                "Click adjacent rooms/buttons or enter text commands below (Press ESC to close)",
                g_fontSmall, RGB(0xDF, 0xD3, 0xF2), DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    const char* helpText =
        "GUI INTERACTIONS:\n"
        "  * Click any emerald/gold highlighted room card on the Blueprint to MOVE.\n"
        "  * Click inventory sprite cards to trigger USE <ITEM> directly.\n"
        "  * Use Quick Action buttons for INSPECT, COLLECT, SAVE, LOAD, BOARD TRAIN,\n"
        "    QUIT, and context USE controls including USE CABINET 427.\n\n"
        "TEXT COMMANDS (Command Input Box):\n"
        "  MOVE <F#-R#>        Move to connected room (or LEFT/RIGHT/UP/DOWN)\n"
        "  INSPECT             Inspect current room (-1 E, -1 T) & find Clues 4/2/7\n"
        "  COLLECT [ITEM]      Pick up item (MASTER_KEY, ENERGY_PACK, TOOLKIT, FUSE,\n"
        "                      LIFT_PASS, MEDKIT, EMERGENCY_CARD, CAT_CARRIER, OBS_TOKEN)\n"
        "  USE <TARGET> [ARG]  MASTER_KEY, FUSE, CABINET 427, MEDKIT, CAT_CARRIER,\n"
        "                      or TRAIN_KEY at F5-R2 Platform\n"
        "  SAVE / LOAD         Persist or resume session state (./out/savegame.txt)\n"
        "  QUIT                End simulation and write summary report\n\n"
        "MOVEMENT COSTS:\n"
        "  Door/Stairs: -2E, -1T  |  Window: -3E, -2T  |  Lift 1 & Lift 2: -4E, -3T";

    drawTextBox(hdc, mc.left + 24, mc.top + 74, mc.right - 24, mc.bottom - 58,
                helpText, g_fontMono, CLR_TEXT_MAIN, DT_LEFT | DT_TOP | DT_WORDBREAK);

    drawModalButtons(hdc);
}

static void drawDangerVignette(HDC hdc, int clientW, int clientH) {
    if (g_dangerLevel <= 0.25f) return;

    float vig = clampFloat((g_dangerLevel - 0.25f) / 0.75f, 0.0f, 1.0f);
    float pulseBoost = (g_dangerLevel >= 0.70f) ? g_dangerPulse : 0.0f;

    if (g_bufBits != nullptr && g_bufW > 0 && g_bufH > 0) {
        GdiFlush();
        int w = (clientW < g_bufW) ? clientW : g_bufW;
        int h = (clientH < g_bufH) ? clientH : g_bufH;
        int edgeBand = 14 + (int)(36.0f * vig + 8.0f * pulseBoost);
        float maxAlpha = clampFloat(0.24f + 0.44f * vig + 0.14f * pulseBoost, 0.0f, 0.80f);
        int vr = (int)GetRValue(CLR_VIGNETTE_RED);
        int vg = (int)GetGValue(CLR_VIGNETTE_RED);
        int vb = (int)GetBValue(CLR_VIGNETTE_RED);

        for (int y = 0; y < h; ++y) {
            int dy = (y < h - 1 - y) ? y : (h - 1 - y);
            for (int x = 0; x < w; ++x) {
                int dx = (x < w - 1 - x) ? x : (w - 1 - x);
                int d = (dx < dy) ? dx : dy;
                if (d >= edgeBand) {
                    if (dy >= edgeBand && x < w - edgeBand) {
                        x = w - edgeBand - 1;
                    }
                    continue;
                }
                float t = 1.0f - (float)d / (float)edgeBand;
                float alpha = maxAlpha * t * t;
                float inv = 1.0f - alpha;
                DWORD px = g_bufBits[y * g_bufW + x];
                int r = (int)(((px >> 16) & 0xFF) * inv + vr * alpha);
                int g = (int)(((px >> 8) & 0xFF) * inv + vg * alpha);
                int b = (int)((px & 0xFF) * inv + vb * alpha);
                if (r > 255) r = 255;
                if (g > 255) g = 255;
                if (b > 255) b = 255;
                g_bufBits[y * g_bufW + x] = ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
            }
        }
    }

    COLORREF liveEdge = lerpColor(CLR_CORAL, RGB(240, 36, 56), pulseBoost * 0.85f);
    int outerRings = 2 + (int)(4.0f * vig + 0.5f) + ((g_dangerLevel >= 0.70f) ? 2 : 0);
    for (int i = 0; i < outerRings; ++i) {
        float ringFade = 1.0f - (float)i / (float)(outerRings + 1);
        float blendT = clampFloat((0.35f + 0.65f * vig) * ringFade, 0.0f, 1.0f);
        COLORREF ringClr = lerpColor(CLR_DANGER_BORD, liveEdge, blendT);
        HBRUSH br = CreateSolidBrush(ringClr);
        if (br != nullptr) {
            RECT rr = { i, i, clientW - i, clientH - i };
            if (rr.right > rr.left && rr.bottom > rr.top) {
                FrameRect(hdc, &rr, br);
            }
            DeleteObject(br);
        }
    }

    int panelRings = 1 + (int)(2.5f * vig + 0.5f);
    for (int i = 0; i < panelRings; ++i) {
        float ringFade = 1.0f - (float)i / (float)(panelRings + 1);
        float blendT = clampFloat((0.30f + 0.70f * vig) * ringFade, 0.0f, 1.0f);
        COLORREF panelRingClr = lerpColor(CLR_DANGER_BORD, liveEdge, blendT);
        HBRUSH br = CreateSolidBrush(panelRingClr);
        if (br != nullptr) {
            RECT pr = {
                g_leftPanelRect.left - 1 - i,
                g_leftPanelRect.top - 1 - i,
                g_leftPanelRect.right + 1 + i,
                g_leftPanelRect.bottom + 1 + i
            };
            if (pr.left >= 0 && pr.top >= 0 && pr.right <= clientW && pr.bottom <= clientH) {
                FrameRect(hdc, &pr, br);
            }
            DeleteObject(br);
        }
    }
}

static void renderFrame(HDC targetDC, int clientW, int clientH) {
    ensureBackBuffer(targetDC, clientW, clientH);
    if (g_bufDC == nullptr) return;

    g_dangerLevel = computeDangerLevel();
    updateDangerPulseTimer();

    computeReachabilityMatrix();
    computeLayout(clientW, clientH);

    if (g_hEdit != nullptr) {
        bool wantVisible = !(g_showHelpOverlay || g_showOutcomeOverlay);
        bool isVisible = (IsWindowVisible(g_hEdit) != FALSE);
        if (wantVisible != isVisible) {
            ShowWindow(g_hEdit, wantVisible ? SW_SHOW : SW_HIDE);
        }
    }

    COLORREF canvasBg = lerpColor(CLR_BG_LAVENDER, CLR_DANGER_BG, g_dangerLevel);
    fillRectSolid(g_bufDC, 0, 0, clientW, clientH, canvasBg);
    drawHeaderBar(g_bufDC, clientW);
    drawBlueprintPanel(g_bufDC);
    drawSidebar(g_bufDC);
    drawBottomBar(g_bufDC);
    drawDangerVignette(g_bufDC, clientW, clientH);

    if (g_showOutcomeOverlay) {
        drawOutcomeModal(g_bufDC);
    } else if (g_showHelpOverlay) {
        drawHelpModal(g_bufDC);
    }

    BitBlt(targetDC, 0, 0, clientW, clientH, g_bufDC, 0, 0, SRCCOPY);
}

static void triggerRepaint() {
    if (g_hwnd != nullptr) {
        InvalidateRect(g_hwnd, nullptr, FALSE);
    }
}

// ============================================================================
// Command Execution & Input History
// ============================================================================
static void recordCommandHistory(const char* cmd) {
    if (cmd == nullptr || cmd[0] == '\0') return;
    if (g_cmdHistCount > 0 && strEquals(g_cmdHistory[g_cmdHistCount - 1], cmd)) {
        g_cmdHistCursor = g_cmdHistCount;
        return;
    }
    if (g_cmdHistCount >= MAX_CMD_HIST) {
        for (int i = 0; i < MAX_CMD_HIST - 1; ++i) {
            safeCopyStr(g_cmdHistory[i], sizeof(g_cmdHistory[i]), g_cmdHistory[i + 1]);
        }
        g_cmdHistCount = MAX_CMD_HIST - 1;
    }
    safeCopyStr(g_cmdHistory[g_cmdHistCount], sizeof(g_cmdHistory[g_cmdHistCount]), cmd);
    g_cmdHistCount++;
    g_cmdHistCursor = g_cmdHistCount;
}

static void executeGuiCommand(const char* rawCmd) {
    if (rawCmd == nullptr) return;
    char clean[256];
    safeCopyStr(clean, sizeof(clean), rawCmd);
    trimSpaces(clean);
    if (clean[0] == '\0') return;

    if (g_showOutcomeOverlay) return;

    recordCommandHistory(clean);
    g_showHelpOverlay = false;

    int prevAudit = g_auditCount;
    g_feedbackTouched = false;

    processCommandLine(clean, g_guiSavePath);

    if (!g_feedbackTouched && g_auditCount > prevAudit) {
        pushFeedbackLog(g_auditResults[g_auditCount - 1], true);
    }

    refreshExitsSummary();

    if (g_outcome != OUTCOME_IN_PROGRESS || g_running == 0) {
        if (g_outcome == OUTCOME_VICTORY_FULL && g_fullVictory && g_trainBoarded && g_running != 0) {
            g_summaryWritten = true;
            g_showOutcomeOverlay = true;
        } else if (g_running == 0) {
            if (!g_summaryWritten) {
                writeGameSummaryReport(g_guiSummaryPath);
                g_summaryWritten = true;
            }
            displayFinalOutcome();
        }
    }

    triggerRepaint();
}

static void submitCommandFromEditBox() {
    if (g_hEdit == nullptr) return;
    char buf[256];
    GetWindowTextA(g_hEdit, buf, sizeof(buf));
    trimSpaces(buf);
    if (buf[0] == '\0') return;
    SetWindowTextA(g_hEdit, "");
    executeGuiCommand(buf);
}

static void reloadNewGame() {
    initDefaultGameState();
    loadBuildingMap(DEFAULT_MAP_PATH);
    loadInitialStateFromFile(DEFAULT_INIT_PATH);
    g_summaryWritten = false;
    g_showOutcomeOverlay = false;
    g_showHelpOverlay = false;
    g_logCount = 0;
    displayWelcomeBanner();
    refreshExitsSummary();
    triggerRepaint();
    if (g_hEdit != nullptr) {
        ShowWindow(g_hEdit, SW_SHOW);
        SetFocus(g_hEdit);
    }
}

static void loadSaveFromModal() {
    char msg[MAX_MSG_LEN];
    if (loadGameStateFromFile(g_guiSavePath)) {
        g_summaryWritten = false;
        g_showOutcomeOverlay = false;
        g_showHelpOverlay = false;
        safeCopyStr(msg, sizeof(msg), "Resumed saved game from ");
        appendStr(msg, sizeof(msg), g_guiSavePath);
        appendStr(msg, sizeof(msg), ".");
        resetFeedbackLog(msg, true);
        refreshExitsSummary();
        triggerRepaint();
        if (g_hEdit != nullptr) {
            ShowWindow(g_hEdit, SW_SHOW);
            SetFocus(g_hEdit);
        }
    } else {
        safeCopyStr(msg, sizeof(msg), "No valid save file found at ");
        appendStr(msg, sizeof(msg), g_guiSavePath);
        appendStr(msg, sizeof(msg), ".");
        pushFeedbackLog(msg, false);
        triggerRepaint();
    }
}

// ============================================================================
// Hit Testing & Mouse Handling
// ============================================================================
static void updateHoverState(int mx, int my) {
    int oldF = g_hoverFloor;
    int oldR = g_hoverRoom;
    int oldB = g_hoverBtn;
    int oldI = g_hoverInv;
    bool oldE = g_hoverExec;
    bool oldC = g_hoverClear;
    int oldM = g_hoverModalBtn;

    g_hoverFloor = -1;
    g_hoverRoom  = -1;
    g_hoverBtn   = -1;
    g_hoverInv   = -1;
    g_hoverExec  = false;
    g_hoverClear = false;
    g_hoverModalBtn = -1;

    POINT pt;
    pt.x = mx;
    pt.y = my;

    if (g_showOutcomeOverlay || g_showHelpOverlay) {
        for (int i = 0; i < g_modalBtnCount; ++i) {
            if (PtInRect(&g_modalBtnRects[i], pt)) {
                g_hoverModalBtn = i;
                break;
            }
        }
    } else {
        for (int f = 1; f <= MAX_FLOORS; ++f) {
            for (int r = 1; r <= MAX_ROOMS; ++r) {
                if (PtInRect(&g_roomRects[f - 1][r - 1], pt)) {
                    if (!(f == g_floor && r == g_room)) {
                        g_hoverFloor = f;
                        g_hoverRoom = r;
                    }
                    break;
                }
            }
        }
        for (int i = 0; i < g_btnCount; ++i) {
            if (PtInRect(&g_btnRects[i], pt)) {
                g_hoverBtn = i;
                break;
            }
        }
        for (int i = 0; i < g_invHitCount; ++i) {
            if (PtInRect(&g_invRects[i], pt)) {
                g_hoverInv = i;
                break;
            }
        }
        if (PtInRect(&g_execBtnRect, pt)) g_hoverExec = true;
        if (PtInRect(&g_clearBtnRect, pt)) g_hoverClear = true;
    }

    if (oldF != g_hoverFloor || oldR != g_hoverRoom || oldB != g_hoverBtn ||
        oldI != g_hoverInv || oldE != g_hoverExec || oldC != g_hoverClear ||
        oldM != g_hoverModalBtn) {
        triggerRepaint();
    }
}

static void handleLeftClick(int mx, int my) {
    POINT pt;
    pt.x = mx;
    pt.y = my;

    if (g_showOutcomeOverlay || g_showHelpOverlay) {
        for (int i = 0; i < g_modalBtnCount; ++i) {
            if (PtInRect(&g_modalBtnRects[i], pt)) {
                int act = g_modalBtnActions[i];
                if (act == MODAL_ACT_CLOSE_EXIT) {
                    PostMessageA(g_hwnd, WM_CLOSE, 0, 0);
                } else if (act == MODAL_ACT_LOAD_SAVE) {
                    loadSaveFromModal();
                } else if (act == MODAL_ACT_NEW_GAME) {
                    reloadNewGame();
                } else if (act == MODAL_ACT_CLOSE_HELP) {
                    g_showHelpOverlay = false;
                    triggerRepaint();
                    if (g_hEdit != nullptr) SetFocus(g_hEdit);
                }
                return;
            }
        }
        if (g_showHelpOverlay && !PtInRect(&g_modalCardRect, pt)) {
            g_showHelpOverlay = false;
            triggerRepaint();
            if (g_hEdit != nullptr) SetFocus(g_hEdit);
        }
        return;
    }

    // 1. Room click -> MOVE F#-R#
    for (int f = 1; f <= MAX_FLOORS; ++f) {
        for (int r = 1; r <= MAX_ROOMS; ++r) {
            if (PtInRect(&g_roomRects[f - 1][r - 1], pt)) {
                if (f == g_floor && r == g_room) {
                    refreshExitsSummary();
                    pushFeedbackLog(g_exitsSummary, true);
                    triggerRepaint();
                    return;
                }
                int conn = getConnection(g_floor, g_room, f, r);
                if (conn != CONN_NONE || g_godMode) {
                    char cmd[32];
                    safeCopyStr(cmd, sizeof(cmd), "MOVE F");
                    appendInt(cmd, sizeof(cmd), f);
                    appendStr(cmd, sizeof(cmd), "-R");
                    appendInt(cmd, sizeof(cmd), r);
                    executeGuiCommand(cmd);
                } else {
                    char errBuf[MAX_MSG_LEN];
                    safeCopyStr(errBuf, sizeof(errBuf), "No direct connection to F");
                    appendInt(errBuf, sizeof(errBuf), f);
                    appendStr(errBuf, sizeof(errBuf), "-R");
                    appendInt(errBuf, sizeof(errBuf), r);
                    appendStr(errBuf, sizeof(errBuf),
                              ". Click an emerald-highlighted exit to move.");
                    pushFeedbackLog(errBuf, false);
                    triggerRepaint();
                }
                if (g_hEdit != nullptr && IsWindowVisible(g_hEdit)) SetFocus(g_hEdit);
                return;
            }
        }
    }

    // 2. Quick Action / Context USE buttons
    for (int i = 0; i < g_btnCount; ++i) {
        if (PtInRect(&g_btnRects[i], pt)) {
            executeGuiCommand(g_btnCommands[i]);
            if (g_hEdit != nullptr && IsWindowVisible(g_hEdit)) SetFocus(g_hEdit);
            return;
        }
    }

    // 3. Inventory sprite card click -> USE <ITEM> or info tooltip
    for (int i = 0; i < g_invHitCount; ++i) {
        if (PtInRect(&g_invRects[i], pt)) {
            if (g_invUsable[i]) {
                executeGuiCommand(g_invCommands[i]);
            } else if (g_invTooltips[i][0] != '\0') {
                pushFeedbackLog(g_invTooltips[i], true);
                triggerRepaint();
            }
            if (g_hEdit != nullptr && IsWindowVisible(g_hEdit)) SetFocus(g_hEdit);
            return;
        }
    }

    // 4. Bottom EXECUTE / CLEAR buttons
    if (PtInRect(&g_execBtnRect, pt)) {
        submitCommandFromEditBox();
        if (g_hEdit != nullptr && IsWindowVisible(g_hEdit)) SetFocus(g_hEdit);
        return;
    }
    if (PtInRect(&g_clearBtnRect, pt)) {
        if (g_hEdit != nullptr) {
            SetWindowTextA(g_hEdit, "");
            if (IsWindowVisible(g_hEdit)) SetFocus(g_hEdit);
        }
        return;
    }
    if (PtInRect(&g_editFrameRect, pt) && g_hEdit != nullptr && IsWindowVisible(g_hEdit)) {
        SetFocus(g_hEdit);
    }
}

// ============================================================================
// Subclassed Edit Box & Main Window Procedures
// ============================================================================
static LRESULT CALLBACK EditSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN) {
        if (wParam == VK_RETURN) {
            submitCommandFromEditBox();
            return 0;
        }
        if (wParam == VK_ESCAPE && g_showHelpOverlay) {
            g_showHelpOverlay = false;
            triggerRepaint();
            return 0;
        }
        if (wParam == VK_UP && g_cmdHistCount > 0) {
            if (g_cmdHistCursor > 0) g_cmdHistCursor--;
            else g_cmdHistCursor = 0;
            SetWindowTextA(hwnd, g_cmdHistory[g_cmdHistCursor]);
            int len = strLength(g_cmdHistory[g_cmdHistCursor]);
            SendMessageA(hwnd, EM_SETSEL, (WPARAM)len, (LPARAM)len);
            return 0;
        }
        if (wParam == VK_DOWN && g_cmdHistCount > 0) {
            if (g_cmdHistCursor < g_cmdHistCount - 1) {
                g_cmdHistCursor++;
                SetWindowTextA(hwnd, g_cmdHistory[g_cmdHistCursor]);
                int len = strLength(g_cmdHistory[g_cmdHistCursor]);
                SendMessageA(hwnd, EM_SETSEL, (WPARAM)len, (LPARAM)len);
            } else {
                g_cmdHistCursor = g_cmdHistCount;
                SetWindowTextA(hwnd, "");
            }
            return 0;
        }
    } else if (msg == WM_CHAR) {
        if (wParam == '\r' || wParam == '\n') return 0;
    }
    return CallWindowProcA(g_origEditProc, hwnd, msg, wParam, lParam);
}

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_hwnd = hwnd;
            initGdiResources();

            HINSTANCE hInst = (HINSTANCE)GetWindowLongPtrA(hwnd, GWLP_HINSTANCE);
            g_hEdit = CreateWindowExA(
                0, "EDIT", "",
                WS_CHILD | WS_VISIBLE | ES_LEFT | ES_AUTOHSCROLL,
                100, 760, 860, 22,
                hwnd, (HMENU)(UINT_PTR)IDC_CMD_EDIT, hInst, nullptr);

            if (g_hEdit != nullptr) {
                SendMessageA(g_hEdit, WM_SETFONT, (WPARAM)g_fontMono, TRUE);
                SendMessageA(g_hEdit, EM_SETLIMITTEXT, 120, 0);
                g_origEditProc = (WNDPROC)SetWindowLongPtrA(
                    g_hEdit, GWLP_WNDPROC, (LONG_PTR)EditSubclassProc);
            }
            return 0;
        }

        case WM_GETMINMAXINFO: {
            MINMAXINFO* mmi = (MINMAXINFO*)lParam;
            mmi->ptMinTrackSize.x = 1040;
            mmi->ptMinTrackSize.y = 680;
            return 0;
        }

        case WM_SIZE: {
            RECT rc;
            GetClientRect(hwnd, &rc);
            computeLayout(rc.right - rc.left, rc.bottom - rc.top);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_CTLCOLOREDIT: {
            HDC hdcEdit = (HDC)wParam;
            SetTextColor(hdcEdit, CLR_TEXT_MAIN);
            SetBkColor(hdcEdit, CLR_CARD_WHITE);
            return (LRESULT)GetStockObject(WHITE_BRUSH);
        }

        case WM_MOUSEMOVE: {
            if (!g_trackingMouse) {
                TRACKMOUSEEVENT tme;
                ZeroMemory(&tme, sizeof(tme));
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd;
                TrackMouseEvent(&tme);
                g_trackingMouse = true;
            }
            int mx = (int)(short)LOWORD(lParam);
            int my = (int)(short)HIWORD(lParam);
            updateHoverState(mx, my);
            return 0;
        }

        case WM_MOUSELEAVE:
            g_trackingMouse = false;
            updateHoverState(-1, -1);
            return 0;

        case WM_SETCURSOR: {
            if (LOWORD(lParam) == HTCLIENT) {
                bool clickable = (g_hoverFloor > 0 || g_hoverBtn >= 0 ||
                                  g_hoverInv >= 0 || g_hoverExec ||
                                  g_hoverClear || g_hoverModalBtn >= 0);
                SetCursor(LoadCursorA(nullptr, clickable ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            break;
        }

        case WM_LBUTTONDOWN: {
            int mx = (int)(short)LOWORD(lParam);
            int my = (int)(short)HIWORD(lParam);
            handleLeftClick(mx, my);
            return 0;
        }

        case WM_KEYDOWN: {
            if (wParam == VK_ESCAPE) {
                if (g_showHelpOverlay) {
                    g_showHelpOverlay = false;
                    triggerRepaint();
                    if (g_hEdit != nullptr && IsWindowVisible(g_hEdit)) SetFocus(g_hEdit);
                    return 0;
                }
                if (g_showOutcomeOverlay) {
                    PostMessageA(hwnd, WM_CLOSE, 0, 0);
                    return 0;
                }
            } else if (wParam == VK_RETURN && g_showOutcomeOverlay) {
                PostMessageA(hwnd, WM_CLOSE, 0, 0);
                return 0;
            }
            break;
        }

        case WM_TIMER: {
            if (wParam == TIMER_DANGER_PULSE) {
                g_pulsePhase = (g_pulsePhase + 1) % 16;
                int dist = (g_pulsePhase <= 8) ? g_pulsePhase : (16 - g_pulsePhase);
                g_dangerPulse = (float)dist / 8.0f;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            break;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            renderFrame(hdc, rc.right - rc.left, rc.bottom - rc.top);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_CLOSE: {
            if (g_running != 0 && g_outcome == OUTCOME_IN_PROGRESS) {
                g_outcome = OUTCOME_QUIT;
                g_running = 0;
                appendAuditEntry("QUIT", "Window closed by user.");
            }
            if (!g_summaryWritten) {
                writeGameSummaryReport(g_guiSummaryPath);
                g_summaryWritten = true;
            }
            DestroyWindow(hwnd);
            return 0;
        }

        case WM_DESTROY: {
            if (g_pulseTimerActive) {
                KillTimer(hwnd, TIMER_DANGER_PULSE);
                g_pulseTimerActive = false;
            }
            if (g_hEdit != nullptr && g_origEditProc != nullptr) {
                SetWindowLongPtrA(g_hEdit, GWLP_WNDPROC, (LONG_PTR)g_origEditProc);
                g_origEditProc = nullptr;
            }
            cleanupGdiResources();
            g_hwnd = nullptr;
            g_hEdit = nullptr;
            PostQuitMessage(0);
            return 0;
        }

        default:
            break;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

// ============================================================================
// Public Viewer Interface Implementations (viewer_iface.h)
// ============================================================================
void displayWelcomeBanner() {
    resetFeedbackLog(
        "Welcome to The Last Train! Click highlighted adjacent rooms to MOVE, or use Quick Actions & commands.",
        true);
    g_feedbackTouched = true;
    triggerRepaint();
}

void displayHelpMenu() {
    g_showHelpOverlay = true;
    pushFeedbackLog("Showing Help & Controls guide (press ESC or click CLOSE HELP).", true);
    g_feedbackTouched = true;
    triggerRepaint();
}

void displayFacilityMap() {
    computeReachabilityMatrix();
    triggerRepaint();
}

void displayStatusDashboard() {
    refreshExitsSummary();
    triggerRepaint();
}

void displayInventory() {
    if (g_hwnd != nullptr) {
        int invDisplayCap = (g_inventoryCount > UI_INVENTORY_DISPLAY_CAP) ? MAX_INVENTORY : UI_INVENTORY_DISPLAY_CAP;
        char invLine[MAX_MSG_LEN];
        safeCopyStr(invLine, sizeof(invLine), "Inventory (");
        appendInt(invLine, sizeof(invLine), g_inventoryCount);
        appendStr(invLine, sizeof(invLine), "/");
        appendInt(invLine, sizeof(invLine), invDisplayCap);
        appendStr(invLine, sizeof(invLine), "): ");
        if (g_inventoryCount == 0) {
            appendStr(invLine, sizeof(invLine), "Empty");
        } else {
            for (int i = 0; i < g_inventoryCount; ++i) {
                if (i > 0) appendStr(invLine, sizeof(invLine), ", ");
                appendStr(invLine, sizeof(invLine), g_inventory[i]);
            }
        }
        pushFeedbackLog(invLine, true);
        g_feedbackTouched = true;
    }
    triggerRepaint();
}

void displayRoomExits() {
    refreshExitsSummary();
    if (g_hwnd != nullptr) {
        pushFeedbackLog(g_exitsSummary, true);
        g_feedbackTouched = true;
    }
    triggerRepaint();
}

void displayActionFeedback(const char* message, bool isSuccess) {
    if (message == nullptr) return;
    pushFeedbackLog(message, isSuccess);
    g_feedbackTouched = true;
    triggerRepaint();
}

void displayFinalOutcome() {
    if (g_running == 0 || g_outcome != OUTCOME_IN_PROGRESS) {
        g_showOutcomeOverlay = true;
    }
    triggerRepaint();
}

// ============================================================================
// Working Directory Resolver, Startup Error Dialog & GUI Main Loop
// ============================================================================
void ensureProjectWorkingDirectory() {
    if (GetFileAttributesA(DEFAULT_MAP_PATH) != INVALID_FILE_ATTRIBUTES) {
        return;
    }
    char exePath[MAX_PATH];
    DWORD len = GetModuleFileNameA(nullptr, exePath, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return;

    int lastSlash = -1;
    for (int i = 0; exePath[i] != '\0'; ++i) {
        if (exePath[i] == '\\' || exePath[i] == '/') lastSlash = i;
    }
    if (lastSlash <= 0) return;
    exePath[lastSlash] = '\0';

    char probe[MAX_PATH];
    safeCopyStr(probe, sizeof(probe), exePath);
    appendStr(probe, sizeof(probe), "\\data\\building.txt");
    if (GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES) {
        SetCurrentDirectoryA(exePath);
        return;
    }

    if (GetFileAttributesA("./TheLastTrain-26I-2596-26I-2621/data/building.txt") != INVALID_FILE_ATTRIBUTES) {
        SetCurrentDirectoryA("./TheLastTrain-26I-2596-26I-2621");
    }
}

void showGuiStartupError(const char* message) {
    MessageBoxA(nullptr, message, "The Last Train - Startup Error", MB_OK | MB_ICONERROR);
}

int runGuiSimulation(const char* savePath, const char* summaryPath) {
    if (savePath != nullptr) safeCopyStr(g_guiSavePath, sizeof(g_guiSavePath), savePath);
    if (summaryPath != nullptr) safeCopyStr(g_guiSummaryPath, sizeof(g_guiSummaryPath), summaryPath);

    // Enable crisp native DPI rendering on Windows High-DPI displays
    HMODULE hUser32 = GetModuleHandleA("user32.dll");
    if (hUser32 != nullptr) {
        typedef BOOL (WINAPI *SetDpiAwareFn)(void);
        typedef void (*GenericVoidFn)(void);
        GenericVoidFn rawFn = (GenericVoidFn)GetProcAddress(hUser32, "SetProcessDPIAware");
        if (rawFn != nullptr) {
            SetDpiAwareFn pSetDpiAware = (SetDpiAwareFn)rawFn;
            pSetDpiAware();
        }
    }

    g_summaryWritten = false;
    g_showHelpOverlay = false;
    g_showOutcomeOverlay = false;
    g_cmdHistCount = 0;
    g_cmdHistCursor = -1;

    HINSTANCE hInst = GetModuleHandleA(nullptr);
    const char* clsName = "TheLastTrainGuiWndClass";

    WNDCLASSEXA wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = MainWndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursorA(nullptr, IDC_ARROW);
    wc.hIcon         = LoadIconA(nullptr, IDI_APPLICATION);
    wc.hIconSm       = LoadIconA(nullptr, IDI_APPLICATION);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = clsName;

    if (!RegisterClassExA(&wc)) {
        showGuiStartupError("Failed to register Win32 window class.");
        return 1;
    }

    DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    RECT desired;
    SetRect(&desired, 0, 0, 1360, 820);
    AdjustWindowRectEx(&desired, style, FALSE, 0);

    int winW = desired.right - desired.left;
    int winH = desired.bottom - desired.top;

    RECT workArea;
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &workArea, 0);
    int screenW = workArea.right - workArea.left;
    int screenH = workArea.bottom - workArea.top;
    if (winW > screenW) winW = screenW;
    if (winH > screenH) winH = screenH;
    int posX = workArea.left + (screenW - winW) / 2;
    int posY = workArea.top + (screenH - winH) / 2;

    HWND hwnd = CreateWindowExA(
        0, clsName,
        "The Last Train - Rescue & Exploration (2D GUI)",
        style,
        posX, posY, winW, winH,
        nullptr, nullptr, hInst, nullptr);

    if (hwnd == nullptr) {
        showGuiStartupError("Failed to create application window.");
        return 1;
    }

    displayWelcomeBanner();
    refreshExitsSummary();
    displayFacilityMap();
    displayStatusDashboard();

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    if (g_hEdit != nullptr) SetFocus(g_hEdit);

    MSG msg;
    while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    UnregisterClassA(clsName, hInst);
    return (int)msg.wParam;
}
