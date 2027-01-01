/* Compact bottom-screen chrome for the 3DS, included by port/port_second_screen.c.
 *
 * The compositor was designed for a 720p Android panel and scaled by
 * u = min(w,h)/720, which on the 3DS's 320x240 left 16 px letters and room for
 * five rows. This file draws the parts that are UI rather than game art at the
 * screen's own size, in the style of the owner's other ports (../sm-3ds
 * bottom_ui.c, ../mzm port_bottom_ui_3ds.c): a slim tab bar on top, the 5x7 font
 * at 1x, and OPTIONS / DEBUG as grids of two-line cells (name over value).
 * The map, items and quest panels keep the game's art, inside the content
 * rectangle this file hands them.
 *
 * Everything here uses the compositor's own SSurf / TargetList / AddTarget and
 * its tap actions, so taps go through Port_SecondScreen_OnTap unchanged. */

#include "ui_font_3ds.h"
#include "tmc3ds_build_config.h"
#include "retro_ach.h"

#include <stdarg.h>
#include <time.h>

/* Colours, RGBA_8888 as the compositor stores them (RGB() above). A theme is
 * a palette; the owner picks one (2026-10-11: proposals rendered with
 * tools/ui-preview, THEME=n). Where the tab bar goes is its own option (TABS). */
typedef struct CcTheme {
    const char* name;
    uint32_t bg, bar, tab, tabEdge, tabOn, tabOnEdge, tabOnText, cell, cellEdge, btn, btnEdge;
    uint32_t text, dim, faint, good, warn, bad, accent;
    /* The status icons (clock, Wi-Fi, battery) sit on `bar`, which can be dark in a light
     * theme: they have their own colours. */
    uint32_t barText, barDim, barFaint, barGood, barWarn, barBad;
    uint8_t backdrop; /* SS_BACKDROP_* the map/items/quest panels sit on */
    uint8_t skin;      /* CC_SKIN_*: how the boxes, panels and backdrop are drawn */
    /* The skin's art: the dark and light ends it is recoloured to (artHi 0: the game's own colours), and the
     * frame round the map. */
    uint32_t backLo, backHi, artLo, artHi, frame, frameHi, frameOut;
    uint32_t page; /* the wood skin's board behind the pages of text */
} CcTheme;

enum { CC_SKIN_FLAT = 0, CC_SKIN_STONE, CC_SKIN_WINDOW, CC_SKIN_WOOD };

static const CcTheme kCcThemes[] = {
    { "SLATE", RGB(16, 20, 26), RGB(10, 13, 18), RGB(32, 40, 52), RGB(60, 74, 92), RGB(40, 112, 68),
      RGB(110, 200, 130), RGB(232, 236, 240), RGB(26, 32, 42), RGB(64, 80, 100), RGB(22, 56, 42),
      RGB(70, 150, 100), RGB(232, 236, 240), RGB(140, 150, 166), RGB(104, 114, 130), RGB(120, 220, 130),
      RGB(240, 200, 80), RGB(240, 110, 100), RGB(110, 200, 240), RGB(232, 236, 240), RGB(140, 150, 166),
      RGB(104, 114, 130), RGB(120, 220, 130), RGB(240, 200, 80), RGB(240, 110, 100), SS_BACKDROP_SLATE, CC_SKIN_FLAT },
    { "PARCHMENT", RGB(226, 212, 172), RGB(88, 60, 36), RGB(196, 176, 128), RGB(120, 92, 60), RGB(54, 112, 56),
      RGB(24, 64, 28), RGB(244, 240, 220), RGB(242, 232, 200), RGB(150, 118, 76), RGB(214, 224, 176),
      RGB(36, 78, 38), RGB(50, 38, 28), RGB(100, 76, 52), RGB(140, 116, 84), RGB(30, 120, 44),
      RGB(160, 100, 14), RGB(176, 46, 36), RGB(36, 86, 156), RGB(244, 236, 214), RGB(210, 190, 150),
      RGB(150, 118, 82), RGB(120, 210, 110), RGB(240, 190, 70), RGB(240, 110, 90), SS_BACKDROP_PARCHMENT, CC_SKIN_FLAT },
    { "NIGHT GOLD", RGB(12, 16, 34), RGB(6, 8, 20), RGB(26, 34, 70), RGB(52, 66, 120), RGB(142, 104, 26),
      RGB(240, 200, 90), RGB(255, 246, 220), RGB(20, 26, 54), RGB(56, 70, 124), RGB(40, 50, 100),
      RGB(110, 130, 210), RGB(236, 236, 246), RGB(140, 148, 180), RGB(106, 114, 156), RGB(120, 220, 150),
      RGB(250, 210, 90), RGB(240, 110, 100), RGB(110, 190, 255), RGB(236, 236, 246), RGB(140, 148, 180),
      RGB(106, 114, 156), RGB(120, 220, 150), RGB(250, 210, 90), RGB(240, 110, 100), SS_BACKDROP_NAVY, CC_SKIN_FLAT },
    { "FOREST", RGB(14, 26, 18), RGB(8, 16, 10), RGB(28, 48, 32), RGB(56, 90, 60), RGB(60, 140, 70),
      RGB(150, 220, 140), RGB(240, 246, 230), RGB(22, 38, 26), RGB(60, 100, 66), RGB(40, 90, 50),
      RGB(110, 180, 110), RGB(236, 240, 224), RGB(150, 170, 140), RGB(116, 140, 116), RGB(150, 230, 120),
      RGB(240, 200, 80), RGB(240, 110, 100), RGB(120, 210, 230), RGB(236, 240, 224), RGB(150, 170, 140),
      RGB(116, 140, 116), RGB(150, 230, 120), RGB(240, 200, 80), RGB(240, 110, 100), SS_BACKDROP_DARK, CC_SKIN_FLAT },
    { .name = "PAUSE", .bg = RGB(248, 240, 160), .bar = RGB(224, 216, 216), .tab = RGB(208, 200, 202),
      .tabEdge = RGB(84, 84, 98), .tabOn = RGB(56, 160, 232), .tabOnEdge = RGB(24, 72, 136),
      .tabOnText = RGB(255, 255, 255), .cell = RGB(228, 220, 220), .cellEdge = RGB(76, 76, 90),
      .btn = RGB(188, 212, 232), .btnEdge = RGB(40, 84, 132), .text = RGB(32, 40, 56), .dim = RGB(80, 84, 104),
      .faint = RGB(120, 116, 104), .good = RGB(0, 104, 32), .warn = RGB(168, 64, 0), .bad = RGB(176, 24, 24),
      .accent = RGB(200, 48, 8), .barText = RGB(40, 48, 64), .barDim = RGB(72, 80, 96), .barFaint = RGB(168, 164, 168),
      .barGood = RGB(24, 160, 48), .barWarn = RGB(224, 136, 0), .barBad = RGB(208, 32, 32),
      .backdrop = SS_BACKDROP_PARCHMENT, .skin = CC_SKIN_STONE, .frame = RGB(200, 196, 200),
      .frameHi = RGB(248, 244, 244), .frameOut = RGB(80, 84, 96) },
    { .name = "PAUSE NIGHT", .bg = RGB(20, 26, 52), .bar = RGB(40, 50, 84), .tab = RGB(58, 70, 120),
      .tabEdge = RGB(8, 10, 24), .tabOn = RGB(56, 112, 200), .tabOnEdge = RGB(168, 208, 255),
      .tabOnText = RGB(255, 255, 255), .cell = RGB(58, 70, 120), .cellEdge = RGB(8, 10, 24),
      .btn = RGB(44, 92, 160), .btnEdge = RGB(8, 14, 40), .text = RGB(240, 242, 250), .dim = RGB(188, 200, 232),
      .faint = RGB(120, 132, 172), .good = RGB(128, 232, 136), .warn = RGB(255, 208, 80), .bad = RGB(255, 120, 104),
      .accent = RGB(255, 184, 40), .barText = RGB(240, 242, 250), .barDim = RGB(176, 188, 220),
      .barFaint = RGB(88, 100, 144), .barGood = RGB(120, 220, 130), .barWarn = RGB(250, 210, 90),
      .barBad = RGB(240, 110, 100), .backdrop = SS_BACKDROP_NAVY, .skin = CC_SKIN_STONE,
      .backLo = RGB(44, 56, 104), .backHi = RGB(16, 22, 48), .artLo = RGB(6, 10, 28), .artHi = RGB(86, 102, 156), .frame = RGB(74, 88, 136),
      .frameHi = RGB(132, 148, 200), .frameOut = RGB(8, 10, 24) },
    { .name = "DIALOGUE", .bg = RGB(28, 52, 112), .bar = RGB(0, 0, 0), .tab = RGB(26, 26, 32),
      .tabEdge = RGB(168, 160, 160), .tabOn = RGB(128, 40, 28), .tabOnEdge = RGB(255, 255, 255),
      .tabOnText = RGB(255, 255, 255), .cell = RGB(0, 0, 0), .cellEdge = RGB(240, 240, 240), .btn = RGB(0, 0, 0),
      .btnEdge = RGB(240, 240, 240), .text = RGB(255, 255, 255), .dim = RGB(168, 176, 192), .faint = RGB(176, 188, 216),
      .good = RGB(96, 240, 96), .warn = RGB(255, 216, 56), .bad = RGB(255, 104, 80), .accent = RGB(255, 216, 56),
      .barText = RGB(255, 255, 255), .barDim = RGB(200, 200, 208), .barFaint = RGB(88, 88, 96),
      .barGood = RGB(96, 240, 96), .barWarn = RGB(255, 216, 56), .barBad = RGB(255, 80, 48),
      .backdrop = SS_BACKDROP_NAVY, .skin = CC_SKIN_WINDOW,
      .backLo = RGB(52, 88, 172), .backHi = RGB(24, 46, 104), .artLo = RGB(0, 0, 0),
      .artHi = RGB(255, 255, 255), .frame = RGB(248, 248, 248), .frameHi = RGB(248, 248, 248),
      .frameOut = RGB(112, 96, 96) },
    { .name = "MINISH", .bg = RGB(40, 104, 48), .bar = RGB(120, 74, 38), .tab = RGB(196, 144, 82),
      .tabEdge = RGB(70, 40, 18), .tabOn = RGB(96, 176, 56), .tabOnEdge = RGB(28, 76, 24),
      .tabOnText = RGB(255, 255, 240), .cell = RGB(238, 206, 146), .cellEdge = RGB(84, 48, 22),
      .btn = RGB(176, 216, 104), .btnEdge = RGB(36, 88, 28), .text = RGB(56, 30, 12), .dim = RGB(92, 54, 24),
      .faint = RGB(112, 70, 34), .good = RGB(8, 84, 16), .warn = RGB(144, 48, 0), .bad = RGB(152, 16, 12),
      .accent = RGB(168, 60, 0), .barText = RGB(255, 244, 212), .barDim = RGB(240, 212, 160),
      .barFaint = RGB(84, 48, 22), .barGood = RGB(136, 232, 80), .barWarn = RGB(255, 208, 64),
      .barBad = RGB(255, 112, 80), .backdrop = SS_BACKDROP_DARK, .skin = CC_SKIN_WOOD,
      .backLo = RGB(46, 116, 52), .backHi = RGB(58, 134, 60), .artLo = RGB(70, 40, 18), .artHi = RGB(168, 112, 60),
      .page = RGB(180, 128, 74), .frame = RGB(168, 112, 60), .frameHi = RGB(212, 160, 96), .frameOut = RGB(70, 40, 18) },
};
enum { CC_THEME_COUNT = (int)(sizeof(kCcThemes) / sizeof(kCcThemes[0])) };
static const CcTheme* sCc = &kCcThemes[0];
static uint8_t sCcTabsBottom; /* OPTIONS -> TABS: the tab bar below the content */

void Port_SecondScreen_3DS_SetUiTheme(int theme) {
    sCc = &kCcThemes[theme >= 0 && theme < CC_THEME_COUNT ? theme : 0];
}

void Port_SecondScreen_3DS_SetUiTabsBottom(int bottom) {
    sCcTabsBottom = bottom ? 1u : 0u;
}

/* For tools/ui-preview: the theme's name and the row a tab tap lands on. */
const char* Port_SecondScreen_3DS_UiThemeName(void) {
    return sCc->name;
}
int Port_SecondScreen_3DS_UiTabCenterY(int height);

#define CC_BG          (sCc->bg)
#define CC_BAR         (sCc->bar)
#define CC_TAB         (sCc->tab)
#define CC_TAB_EDGE    (sCc->tabEdge)
#define CC_TAB_ON      (sCc->tabOn)
#define CC_TAB_ON_EDGE (sCc->tabOnEdge)
#define CC_TAB_ON_TEXT (sCc->tabOnText)
#define CC_CELL        (sCc->cell)
#define CC_CELL_EDGE   (sCc->cellEdge)
#define CC_BTN         (sCc->btn)
#define CC_BTN_EDGE    (sCc->btnEdge)
#define CC_TEXT        (sCc->text)
#define CC_DIM         (sCc->dim)
#define CC_FAINT       (sCc->faint)
#define CC_GOOD        (sCc->good)
#define CC_WARN        (sCc->warn)
#define CC_BAD         (sCc->bad)
#define CC_ACCENT      (sCc->accent)
#define CC_BAR_TEXT    (sCc->barText)
#define CC_BAR_DIM     (sCc->barDim)
#define CC_BAR_FAINT   (sCc->barFaint)
#define CC_BRACKET_RIM RGB(255, 255, 255)

enum {
    CC_TAB_H = 24,     /* tab bar height; the content starts 2 px away from it */
    CC_MARGIN = 3,
    CC_GAP = 3,
    CC_CELL_H = 25,    /* name row + value row */
};

/* Where the tab bar and the content go (OPTIONS -> TABS). */
static int32_t CcTabY(int32_t h) {
    return sCcTabsBottom ? h - CC_TAB_H : 0;
}
static int32_t CcContentTop(void) {
    return sCcTabsBottom ? 0 : CC_TAB_H;
}
static int32_t CcContentBottom(int32_t h) {
    return sCcTabsBottom ? h - CC_TAB_H : h;
}
int Port_SecondScreen_3DS_UiTabCenterY(int height) {
    return CcTabY(height) + CC_TAB_H / 2;
}

/* ---- text: the 5x7 font at 1x, 6 px per character ---- */

/* Every string goes through Port_Text_Tr (the player's in-game language;
 * unknown text passes through) and is read as UTF-8: the font covers Latin-1
 * and draws an accent as a separate mark above the plain letter. */
static int32_t CText(const SSurf* s, int32_t x, int32_t y, uint32_t color, const char* str) {
    int32_t cx = x;
    for (const char* p = Port_Text_Tr(str); *p;) {
        const unsigned char c = Port_Text_Utf8Next(&p);
        const uint8_t* g = UiFont_Glyph(c);
        if (g) {
            for (int32_t gy = 0; gy < kUiGlyphH; gy++) {
                for (int32_t gx = 0; gx < kUiGlyphW; gx++) {
                    if (g[gy] & (0x10u >> gx)) {
                        FillRect(s, cx + gx, y + gy, cx + gx + 1, y + gy + 1, color);
                    }
                }
            }
        }
        const uint8_t* mark = c >= 0x80 ? UiFont_Mark(c) : NULL;
        if (mark) {
            for (int32_t gy = 0; gy < 2; gy++) {
                for (int32_t gx = 0; gx < kUiGlyphW; gx++) {
                    if (mark[gy] & (0x10u >> gx)) {
                        const int32_t my = y - kUiMarkRise + gy;
                        FillRect(s, cx + gx, my, cx + gx + 1, my + 1, color);
                    }
                }
            }
        }
        cx += kUiAdvance;
    }
    return cx - x;
}

static int32_t CTextWidth(const char* str) {
    int32_t n = 0;
    for (const char* p = Port_Text_Tr(str); *p; n++) {
        (void)Port_Text_Utf8Next(&p);
    }
    return n > 0 ? n * kUiAdvance - 1 : 0;
}

static void CTextCentered(const SSurf* s, int32_t cx, int32_t y, uint32_t color, const char* str) {
    CText(s, cx - CTextWidth(str) / 2, y, color, str);
}

/* ---- boxes ---- */

/* Chrome painted now and then: small code, not inlined (3dsx.ld pins how far the read-only data can grow). */
#define CC_COLD __attribute__((noinline, cold))

/* One pixel of a box corner, (cx, cy) counted inward from the corner the
 * flips name: the four corners are one drawing mirrored. */
CC_COLD static void CCornerPixel(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h, int right, int bottom,
                         int32_t cx, int32_t cy, uint32_t color) {
    const int32_t px = right ? x + w - 1 - cx : x + cx;
    const int32_t py = bottom ? y + h - 1 - cy : y + cy;
    FillRect(s, px, py, px + 1, py + 1, color);
}

/* A filled rectangle whose corners follow `inset`: row i from the top and
 * the bottom starts inset[i] pixels in (n rows); the rows between are full. */
CC_COLD static void CRoundFill(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t* inset, int n,
                       uint32_t color) {
    if (w <= 0 || h <= 0) return;
    if (2 * n > h) n = h / 2;
    for (int i = 0; i < n; i++) {
        FillRect(s, x + inset[i], y + i, x + w - inset[i], y + i + 1, color);
        FillRect(s, x + inset[i], y + h - 1 - i, x + w - inset[i], y + h - i, color);
    }
    FillRect(s, x, y + n, x + w, y + h - n, color);
}

/* The rounding of the message window's outer corners (DispMessageFrame,
 * border_type 0): the curve the game draws its windows with. */
static const uint8_t kCcRound[3] = { 3, 1, 1 };
static const uint8_t kCcRoundInner[2] = { 2, 1 };
static const uint8_t kCcRoundCore[1] = { 1 };

/* ---- the boxes of the skins ----
 * Worn stone, a plank or a small message window. What is irregular in them (chips, pits, grain) comes from
 * sCcSeed, which a cell takes from its label: neighbours differ and a cell keeps its marks while it scrolls. */
static uint32_t sCcSeed;

CC_COLD static void CSeedFrom(const char* label) {
    uint32_t h = 2166136261u;
    while (label && *label) h = (h ^ (uint8_t)*label++) * 16777619u;
    sCcSeed = h | 1u;
}

static uint32_t CRand(uint32_t* r) {
    *r = *r * 1664525u + 1013904223u;
    return *r >> 16;
}

/* One side of a worn slab, `len` pixels of it: the dark outline, bitten one pixel in here and there (what is behind
 * shows), and inside it a broken line of light (top, left) or shade. */
CC_COLD static void CStoneSide(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h, int side, uint32_t edge,
                               uint32_t inner, uint32_t* rnd) {
    const int vertical = side >> 1, far = side & 1;
    const int32_t len = vertical ? h : w;
    int32_t left = 6 + (int32_t)(CRand(rnd) % 14u);
    int bite = 0;
    for (int32_t i = 2; i < len - 2; i++) {
        if (--left <= 0) {
            bite = !bite && i < len - 9;
            left = bite ? 2 + (int32_t)(CRand(rnd) % 4u) : 9 + (int32_t)(CRand(rnd) % 22u);
        }
        for (int d = bite; d < bite + 2; d++) {
            if (d > bite && CRand(rnd) % 9u == 0) continue;
            const int32_t px = vertical ? (far ? x + w - 1 - d : x + d) : x + i;
            const int32_t py = vertical ? y + i : (far ? y + h - 1 - d : y + d);
            FillRect(s, px, py, px + 1, py + 1, d == bite ? edge : inner);
        }
    }
}

CC_COLD static void CStoneBox(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t body,
                              uint32_t edge) {
    uint32_t rnd = sCcSeed ^ (uint32_t)(w * 131 + h);
    const uint32_t light = MixColor(body, RGB(255, 255, 255), 120), shade = MixColor(body, edge, 88);
    const uint32_t pit = MixColor(body, edge, 44);
    FillRect(s, x + 1, y + 2, x + w - 1, y + h - 2, body);
    FillRect(s, x + 2, y + 1, x + w - 2, y + h - 1, body);
    for (int32_t n = w * h / 90; n > 0; n--) { /* pits, one or two pixels */
        const int32_t px = x + 3 + (int32_t)(CRand(&rnd) % (uint32_t)(w - 7));
        const int32_t py = y + 3 + (int32_t)(CRand(&rnd) % (uint32_t)(h - 6));
        FillRect(s, px, py, px + 1 + (int32_t)(CRand(&rnd) & 1u), py + 1, pit);
    }
    for (int side = 0; side < 4; side++) CStoneSide(s, x, y, w, h, side, edge, side & 1 ? shade : light, &rnd);
    for (int c = 0; c < 4; c++) CCornerPixel(s, x, y, w, h, c & 1, c >> 1, 1, 1, edge);
    /* A crack running in from the top or the bottom, and a corner broken off. */
    const int bottom = (int)(CRand(&rnd) & 1u), right = (int)(CRand(&rnd) & 1u);
    int32_t cx = w / 3 + (int32_t)(CRand(&rnd) % (uint32_t)(w / 2));
    for (int32_t i = 1; i < 5 + (int32_t)(CRand(&rnd) % 3u) && i < h / 2; i++) {
        CCornerPixel(s, x, y, w, h, 0, bottom, cx, i, i < 4 ? shade : pit);
        if (CRand(&rnd) & 1u) cx -= 1;
    }
    for (int i = 0; i < 3; i++) CCornerPixel(s, x, y, w, h, right, !bottom, 1 + i, 3 - i, edge);
    CCornerPixel(s, x, y, w, h, right, !bottom, 2, 3, shade);
    CCornerPixel(s, x, y, w, h, right, !bottom, 3, 2, shade);
}

CC_COLD static void CPlankBox(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t body,
                              uint32_t edge) {
    uint32_t rnd = sCcSeed ^ (uint32_t)(w * 131 + h);
    const uint32_t light = MixColor(body, RGB(255, 246, 214), 130), shade = MixColor(body, edge, 96);
    const uint32_t grain = MixColor(body, edge, 40);
    CRoundFill(s, x, y, w, h, kCcRoundInner, 2, edge);
    CRoundFill(s, x + 1, y + 1, w - 2, h - 2, kCcRoundCore, 1, body);
    for (int32_t r = 4; r < h - 3; r += 3 + (int32_t)(CRand(&rnd) & 1u)) { /* broken lines of grain */
        for (int32_t c = 2 + (int32_t)(CRand(&rnd) % 12u); c < w - 4;) {
            const int32_t to = c + 9 + (int32_t)(CRand(&rnd) % 30u);
            FillRect(s, x + c, y + r, x + (to < w - 2 ? to : w - 2), y + r + 1, grain);
            c = to + 4 + (int32_t)(CRand(&rnd) % 12u);
        }
    }
    FillRect(s, x + 2, y + 1, x + w - 2, y + 2, light);
    FillRect(s, x + 2, y + h - 2, x + w - 2, y + h - 1, shade); /* the plank's thickness */
    for (int right = 0; right < 2; right++) { /* the ends, split along the grain */
        for (int n = 0; n < (h > 18 ? 2 : 1); n++) {
            const int32_t at = 4 + (int32_t)(CRand(&rnd) % (uint32_t)(h - 8)), len = 2; /* short of the text */
            const int32_t x0 = right ? x + w - 1 - len : x + 1;
            FillRect(s, x0, y + at, x0 + len, y + at + 1, shade);
            const int32_t nx = right ? x + w - 2 : x + 1;
            FillRect(s, nx, y + at, nx + 1, y + at + 1, edge);
        }
    }
}

/* The message window at a cell's size: its white band two pixels wide, the grey rim and the brown line inside. */
CC_COLD static void CMessageBox(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t body,
                                uint32_t edge) {
    CRoundFill(s, x, y, w, h, kCcRound, 3, MixColor(edge, sCc->frameOut, 72));
    CRoundFill(s, x + 1, y + 1, w - 2, h - 2, kCcRoundInner, 2, edge);
    CRoundFill(s, x + 2, y + 2, w - 4, h - 4, kCcRoundCore, 1, MixColor(body, sCc->frameOut, 200));
    CRoundFill(s, x + 3, y + 3, w - 5, h - 5, kCcRoundCore, 1, body);
}

/* Cells, buttons and tabs: the window's rounded corners at 1x in the theme's
 * colours, a one-pixel edge following the curve and a softer line inside it
 * (the pause menu chips' keyline and shade). Geometry only, no game pixels. */
CC_COLD static void CBox(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t body, uint32_t edge) {
    if (w < 8 || h < 8) {
        FillRect(s, x, y, x + w, y + h, edge);
        FillRect(s, x + 1, y + 1, x + w - 1, y + h - 1, body);
        return;
    }
    if (w >= 16 && h >= 14 && sCc->skin != CC_SKIN_FLAT) {
        if (sCc->skin == CC_SKIN_STONE) CStoneBox(s, x, y, w, h, body, edge);
        else if (sCc->skin == CC_SKIN_WOOD) CPlankBox(s, x, y, w, h, body, edge);
        else CMessageBox(s, x, y, w, h, body, edge);
        return;
    }
    CRoundFill(s, x, y, w, h, kCcRound, 3, edge);
    CRoundFill(s, x + 1, y + 1, w - 2, h - 2, kCcRoundInner, 2, MixColor(body, edge, 96));
    CRoundFill(s, x + 2, y + 2, w - 4, h - 4, kCcRoundCore, 1, body);
}

/* The message window's frame (DispMessageFrame, border_type 0) at 1x in the
 * theme's colours: a five-pixel band rounded at the outer corners, a thin
 * rim outside it and a dark line inside. For the windows that open over a
 * panel (toast, busy, modal). */
CC_COLD static void CWindow(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t body, uint32_t band) {
    if (w < 12 || h < 12 || sCc->skin == CC_SKIN_STONE || sCc->skin == CC_SKIN_WOOD) {
        CBox(s, x, y, w, h, body, band);
        return;
    }
    const uint32_t rim = MixColor(band, body, 72);
    const uint32_t inner = MixColor(band, body, 168);
    /* The band with its rounded outer corners (rows 0..2 inset 3, 2, 1). */
    FillRect(s, x + 3, y, x + w - 3, y + h, band);
    FillRect(s, x + 1, y + 2, x + w - 1, y + h - 2, band);
    FillRect(s, x + 2, y + 1, x + w - 2, y + h - 1, band);
    FillRect(s, x, y + 3, x + w, y + h - 3, band);
    /* Rim: the outermost pixel all round, following the rounding. */
    FillRect(s, x + 4, y, x + w - 4, y + 1, rim);
    FillRect(s, x + 4, y + h - 1, x + w - 4, y + h, rim);
    FillRect(s, x, y + 4, x + 1, y + h - 4, rim);
    FillRect(s, x + w - 1, y + 4, x + w, y + h - 4, rim);
    for (int corner = 0; corner < 4; corner++) {
        const int right = corner & 1, bottom = corner >> 1;
        CCornerPixel(s, x, y, w, h, right, bottom, 3, 0, MixColor(rim, band, 128));
        CCornerPixel(s, x, y, w, h, right, bottom, 0, 3, MixColor(rim, band, 128));
        CCornerPixel(s, x, y, w, h, right, bottom, 2, 1, rim);
        CCornerPixel(s, x, y, w, h, right, bottom, 1, 2, rim);
    }
    /* Inner line and body, the inner corner rounded by one pixel. */
    FillRect(s, x + 5, y + 4, x + w - 5, y + h - 4, inner);
    FillRect(s, x + 4, y + 5, x + w - 4, y + h - 5, inner);
    FillRect(s, x + 5, y + 5, x + w - 5, y + h - 5, body);
}

/* ---- skins ----
 * A theme is a palette plus a skin: the shape of its boxes, panels and backdrop. The flat skin is the plain
 * rounded box; the others take the game's own dressing, decoded from the ROM by port_second_screen_theme.c (the
 * pause menu's Ezlo pattern and stone slab, the message window's frame), or draw it here (wood). */

static void Compact_BoxPainter(uint32_t* pixels, int32_t bufW, int32_t bufH, int32_t stride, int32_t x, int32_t y,
                               int32_t w, int32_t h, int kind);

/* A piece of ROM art recoloured by brightness, black to `lo` and white to `hi`. Drawn in a scratch picture first:
 * the art's transparent pixels keep what is under them. */
static uint32_t sCcScratch[320 * 240];

static uint32_t CRamp(uint32_t c, uint32_t lo, uint32_t hi, int32_t from, int32_t to) {
    const int32_t l = (int32_t)(((c & 0xFF) * 77 + ((c >> 8) & 0xFF) * 150 + ((c >> 16) & 0xFF) * 29) >> 8);
    const int32_t v = (l - from) * 256 / (to - from);
    return MixColor(lo, hi, (uint32_t)(v < 0 ? 0 : v > 256 ? 256 : v));
}

enum { CC_ART_BACKDROP, CC_ART_PLATE, CC_ART_WELL };

CC_COLD static void CArt(const SSurf* s, int art, int32_t x, int32_t y, int32_t w, int32_t h) {
    const int recolour = sCc->artHi != 0;
    if (w <= 0 || h <= 0) return;
    if (recolour && s->w <= 320 && s->h <= 240) {
        for (int32_t r = 0; r < s->h; r++) memset(sCcScratch + r * 320, 0, (size_t)s->w * 4u);
    }
    const bool scratch = recolour && s->w <= 320 && s->h <= 240;
    uint32_t* px = scratch ? sCcScratch : s->px;
    const int32_t stride = scratch ? 320 : s->stride;
    Port_SecondScreenTheme_SetBoxPainter(NULL);
    if (art == CC_ART_BACKDROP) {
        Port_SecondScreenTheme_SetBackdropStyle(SS_BACKDROP_PARCHMENT);
        Port_SecondScreenTheme_DrawBackdrop(px, s->w, s->h, stride, x, y, x + w, y + h, 1);
        Port_SecondScreenTheme_SetBackdropStyle(sCc->backdrop);
    } else if (art == CC_ART_PLATE) {
        Port_SecondScreenTheme_DrawPlate(px, s->w, s->h, stride, x, y, w, h, 1);
    } else {
        Port_SecondScreenTheme_DrawWell(px, s->w, s->h, stride, x, y, w, h, 1);
    }
    Port_SecondScreenTheme_SetBoxPainter(Compact_BoxPainter);
    if (!scratch) return;
    const uint32_t lo = art == CC_ART_BACKDROP ? sCc->backLo : sCc->artLo;
    const uint32_t hi = art == CC_ART_BACKDROP ? sCc->backHi : sCc->artHi;
    for (int32_t r = 0; r < s->h; r++) {
        for (int32_t c = 0; c < s->w; c++) {
            const uint32_t v = sCcScratch[r * 320 + c];
            if (v) s->px[(size_t)r * (size_t)s->stride + c] = CRamp(v, lo, hi, art == CC_ART_BACKDROP ? 190 : 110, 232);
        }
    }
}

/* The wood skin's backdrop, a 32x32 tile of two leaves lying opposite ways, built once: 0 ground, 1 leaf, 2 its
 * lit half, 3 vein and shadow. A leaf is where two discs overlap. */
static uint8_t sCcLeaves[32][32];

CC_COLD static void CLeafTile(void) {
    static uint8_t built;
    if (built) return;
    built = 1;
    for (int n = 0; n < 2; n++) {
        const float ox = n ? 23.0f : 7.5f, oy = n ? 24.0f : 8.5f, c = 0.7071f, sn = n ? -0.7071f : 0.7071f;
        for (int pass = 0; pass < 2; pass++) { /* the shadow, then the leaf */
            for (int y = -14; y <= 14; y++) {
                for (int x = -14; x <= 14; x++) {
                    const float a = (float)x * c + (float)y * sn, b = -(float)x * sn + (float)y * c;
                    const float d0 = a * a + (b - 5.0f) * (b - 5.0f), d1 = a * a + (b + 5.0f) * (b + 5.0f);
                    const int leaf = d0 < 104.0f && d1 < 104.0f, stem = b > -0.7f && b < 0.7f && a > 0.0f && a < 12.0f;
                    if (!leaf && !stem) continue;
                    const int px = ((int)ox + x + (pass ? 0 : 1)) & 31, py = ((int)oy + y + (pass ? 0 : 1)) & 31;
                    sCcLeaves[py][px] = !pass || stem || (b > -0.7f && b < 0.7f) ? 3 : b < 0.0f ? 2 : 1;
                }
            }
        }
    }
}

CC_COLD static void CWoodGrain(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t body, uint32_t dark,
                       int32_t plank) {
    FillRect(s, x, y, x + w, y + h, body);
    const uint32_t grain = MixColor(body, dark, 56), light = MixColor(body, RGB(255, 226, 160), 56);
    for (int32_t r = 0; r < h; r++) {
        const int32_t in = r % plank;
        if (in == plank - 1) FillRect(s, x, y + r, x + w, y + r + 1, MixColor(body, dark, 150));
        else if (in == 0) FillRect(s, x, y + r, x + w, y + r + 1, light);
        else if (in % 4 == 2) {
            /* Broken grain lines, different in every plank. */
            const int32_t seed = (r * 37 + r / plank * 53) % 41;
            for (int32_t c = seed - 40; c < w; c += 41) {
                const int32_t x0 = c < 0 ? 0 : c, x1 = c + 27 > w ? w : c + 27;
                if (x1 > x0) FillRect(s, x + x0, y + r, x + x1, y + r + 1, grain);
            }
        }
    }
}

/* What is behind everything: the whole screen, or the part a panel clears before it draws. */
CC_COLD static void CBackdrop(const SSurf* s, int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > s->w) x1 = s->w;
    if (y1 > s->h) y1 = s->h;
    switch (sCc->skin) {
        case CC_SKIN_STONE:
        case CC_SKIN_WINDOW:
            FillRect(s, x0, y0, x1, y1, CC_BG);
            if (Port_SecondScreenTheme_MenuReady()) CArt(s, CC_ART_BACKDROP, x0, y0, x1 - x0, y1 - y0);
            break;
        case CC_SKIN_WOOD:
            if (x0 == 0 && x1 == s->w && y1 - y0 < s->h) { /* a page of text across the screen: a board, to read on */
                CWoodGrain(s, x0, y0, x1 - x0, y1 - y0, sCc->page, sCc->artLo, 26);
                break;
            }
            FillRect(s, x0, y0, x1, y1, CC_BG);
            CLeafTile();
            for (int32_t y = y0; y < y1; y++) {
                for (int32_t x = x0; x < x1; x++) {
                    const uint8_t k = sCcLeaves[y & 31][x & 31];
                    if (k == 0) continue;
                    s->px[(size_t)y * (size_t)s->stride + x] =
                        k == 1 ? sCc->backLo : k == 2 ? sCc->backHi : MixColor(CC_BG, RGB(0, 0, 0), 48);
                }
            }
            break;
        default: FillRect(s, x0, y0, x1, y1, CC_BG); break;
    }
}

/* The board a panel's cells sit on; returns how far in from its edge they go (0: this skin has none). */
CC_COLD static int32_t CPanel(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h) {
    switch (sCc->skin) {
        case CC_SKIN_STONE:
            if (!Port_SecondScreenTheme_MenuReady()) return 0;
            CArt(s, CC_ART_PLATE, x, y, w, h);
            return 8;
        case CC_SKIN_WINDOW:
            if (Port_SecondScreenTheme_Ready()) Port_SecondScreenTheme_DrawWindow(s->px, s->w, s->h, s->stride, x, y, w, h, 1);
            else CWindow(s, x, y, w, h, CC_CELL, CC_CELL_EDGE);
            return 7;
        case CC_SKIN_WOOD:
            CRoundFill(s, x, y, w, h, kCcRound, 3, sCc->artLo);
            CWoodGrain(s, x + 2, y + 2, w - 4, h - 4, sCc->artHi, sCc->artLo, 26);
            for (int c = 0; c < 4; c++) { /* a nail in each corner */
                const int32_t nx = (c & 1) ? x + w - 7 : x + 4, ny = (c >> 1) ? y + h - 7 : y + 4;
                FillRect(s, nx, ny, nx + 3, ny + 3, sCc->artLo);
                FillRect(s, nx, ny, nx + 2, ny + 2, RGB(214, 206, 180));
            }
            return 8;
        default: return 0;
    }
}

/* The frame over a picture that fills its panel (the map up close). */
CC_COLD static void CPictureFrame(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (sCc->skin == CC_SKIN_FLAT) return;
    const uint32_t ring[4] = { sCc->frameOut, sCc->frameHi, sCc->frame, sCc->frameOut };
    for (int i = 0; i < 4; i++) OutlineRect(s, x + i, y + i, x + w - i, y + h - i, 1, ring[i]);
    for (int c = 0; c < 4; c++) { /* rounded, inside and out */
        for (int i = 0; i < 3; i++) {
            const int right = c & 1, bottom = c >> 1;
            CCornerPixel(s, x, y, w, h, right, bottom, i == 2 ? 0 : i, i == 2 ? 1 : 0, CC_BG);
        }
        CCornerPixel(s, x, y, w, h, c & 1, c >> 1, 1, 1, sCc->frameOut);
        CCornerPixel(s, x, y, w, h, c & 1, c >> 1, 4, 4, sCc->frameOut);
    }
}

/* The pause menu's equip cursor: four corner brackets, white outside. */
CC_COLD static void CBrackets(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color) {
    for (int c = 0; c < 4; c++) {
        const int right = c & 1, bottom = c >> 1;
        for (int32_t i = 0; i < 9; i++) {
            for (int32_t t = 0; t < 4; t++) {
                const uint32_t v = t == 0 || t == 3 || i == 8 ? CC_BRACKET_RIM : color;
                CCornerPixel(s, x, y, w, h, right, bottom, i, t, v);
                CCornerPixel(s, x, y, w, h, right, bottom, t, i, i < 4 && t < 4 ? (i == 0 || t == 0 ? CC_BRACKET_RIM : color) : v);
            }
        }
    }
}

/* The game's recessed stone. Its art is one slot, stretched by repeating eight pixels of it, pits included; the face is
 * drawn again, plain, with a few pits of its own in each slot, as in the pause menu. */
CC_COLD static void CWell(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h) {
    CArt(s, CC_ART_WELL, x, y, w, h);
    if (w < 20 || h < 20) return;
    uint32_t face = Port_SecondScreenTheme_Color(SSC_MENU_STONE_DARK);
    if (sCc->artHi != 0) face = CRamp(face, sCc->artLo, sCc->artHi, 110, 232);
    const uint32_t pit = MixColor(face, RGB(0, 0, 0), 48);
    FillRect(s, x + 5, y + 7, x + w - 5, y + h - 7, face); /* inside the outline and its rounded corners */
    FillRect(s, x + 7, y + 5, x + w - 7, y + h - 4, face);
    uint32_t rnd = 0x9E3779B9u * (uint32_t)(y * 331 + x + 1);
    CRand(&rnd);
    const int32_t halfW = (w - 14) / 2, halfH = (h - 14) / 2;
    const uint32_t bare = CRand(&rnd) % 6u; /* a quarter without a pit, or none */
    for (uint32_t q = 0; q < 4; q++) {
        const int32_t px = x + 7 + (int32_t)(q & 1u) * halfW + (int32_t)(CRand(&rnd) % (uint32_t)(halfW - 1));
        const int32_t py = y + 7 + (int32_t)(q >> 1) * halfH + (int32_t)(CRand(&rnd) % (uint32_t)(halfH - 1));
        const int32_t size = CRand(&rnd) % 3u ? 2 : 1;
        if (q != bare) FillRect(s, px, py, px + size, py + size, pit);
    }
}

/* An item slot: the game's recessed stone, a hollow in the board, or a plain cell. */
CC_COLD static void CSlot(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t edge, int lit) {
    switch (sCc->skin) {
        case CC_SKIN_STONE:
            if (!Port_SecondScreenTheme_MenuReady()) break;
            CWell(s, x, y, w, h);
            if (lit) CBrackets(s, x, y, w, h, CC_ACCENT);
            return;
        case CC_SKIN_WINDOW:
            CRoundFill(s, x, y, w, h, kCcRound, 3, lit ? CC_TAB_ON : CC_TAB);
            if (lit) {
                CRoundFill(s, x + 1, y + 1, w - 2, h - 2, kCcRoundInner, 2, CC_TAB_ON_EDGE);
                CRoundFill(s, x + 2, y + 2, w - 4, h - 4, kCcRoundCore, 1, CC_TAB_ON);
            }
            return;
        case CC_SKIN_WOOD:
            CRoundFill(s, x, y, w, h, kCcRound, 3, lit ? CC_ACCENT : sCc->artLo);
            if (lit) CRoundFill(s, x + 2, y + 2, w - 4, h - 4, kCcRoundInner, 2, sCc->artLo);
            CRoundFill(s, x + (lit ? 3 : 1), y + (lit ? 4 : 3), w - (lit ? 6 : 2), h - (lit ? 7 : 4), kCcRoundInner, 2,
                       CC_CELL);
            return;
        default: break;
    }
    CBox(s, x, y, w, h, CC_CELL, edge);
}

/* ---- round buttons: A, B, X and Y as the console has them ---- */

/* A filled circle of odd diameter 2r + 1 round (cx, cy). */
CC_COLD static void CDisc(const SSurf* s, int32_t cx, int32_t cy, int32_t r, uint32_t color) {
    const float rr = ((float)r + 0.4f) * ((float)r + 0.4f);
    for (int32_t dy = -r; dy <= r; dy++) {
        const int32_t hw = (int32_t)sqrtf(rr - (float)(dy * dy));
        FillRect(s, cx - hw, cy + dy, cx + hw + 1, cy + dy + 1, color);
    }
}

/* The buttons are the game's own, in every theme: the A, B and R of its HUD (sprite 505) have a flat blue-grey face,
 * a white ring, an outline that darkens downwards and a shadow under it. These are their colours. */
#define CC_GAME_OUT_TOP RGB(112, 136, 144)
#define CC_GAME_OUT_MID RGB(80, 96, 104)
#define CC_GAME_FACE RGB(160, 176, 192)
#define CC_GAME_SOFT RGB(208, 216, 232)
#define CC_GAME_RING RGB(248, 248, 248)

/* A round one of radius `r` with room for an item; the selected one has a gold ring. */
CC_COLD static void CRoundButton(const SSurf* s, int32_t cx, int32_t cy, int32_t r, int selected) {
    CDisc(s, cx, cy + 2, r, CC_GAME_OUT_MID);
    CDisc(s, cx, cy + 1, r, RGB(0, 0, 0));
    /* The outline, its sides dark at the bottom, light at the top. */
    const float rr = ((float)r + 0.4f) * ((float)r + 0.4f);
    for (int32_t dy = -r; dy <= r; dy++) {
        const int32_t hw = (int32_t)sqrtf(rr - (float)(dy * dy)), row = dy + r;
        FillRect(s, cx - hw, cy + dy, cx + hw + 1, cy + dy + 1,
                 row * 5 < 2 * r ? CC_GAME_OUT_TOP : row * 5 < 6 * r ? CC_GAME_OUT_MID : RGB(0, 0, 0));
    }
    CDisc(s, cx, cy, r - 1, selected ? RGB(248, 208, 56) : CC_GAME_RING);
    if (selected) CDisc(s, cx, cy, r - 2, RGB(248, 168, 24));
    CDisc(s, cx, cy, r - 3, CC_GAME_SOFT);
    CDisc(s, cx, cy, r - 4, CC_GAME_FACE);
}

/* The letters of the game's bubbles, 4x5; X and Y one wider, as at 4 the X reads as an H. */
CC_COLD static void CGameLetter(const SSurf* s, int32_t x, int32_t y, char letter, uint32_t color) {
    static const struct {
        char letter;
        uint8_t rows[5];
    } kLetters[] = {
        { 'A', { 0x0C, 0x12, 0x12, 0x1E, 0x12 } }, { 'B', { 0x1C, 0x12, 0x1C, 0x12, 0x1C } },
        { 'X', { 0x11, 0x0A, 0x04, 0x0A, 0x11 } }, { 'Y', { 0x11, 0x0A, 0x04, 0x04, 0x04 } },
        { 'Z', { 0x1E, 0x02, 0x0C, 0x10, 0x1E } }, { 'L', { 0x10, 0x10, 0x10, 0x10, 0x1E } }, { 'R', { 0x1C, 0x12, 0x1C, 0x14, 0x12 } },
    };
    for (size_t i = 0; i < sizeof(kLetters) / sizeof(kLetters[0]); i++) {
        if (kLetters[i].letter != letter) continue;
        for (int32_t gy = 0; gy < 5; gy++)
            for (int32_t gx = 0; gx < 5; gx++)
                if (kLetters[i].rows[gy] & (0x10u >> gx)) FillRect(s, x + gx, y + gy, x + gx + 1, y + gy + 1, color);
    }
}

/* The game's small A bubble with its face in the button's colour (A red, B yellow, X blue, Y green, as on the consoles
 * that colour them) and a white letter; `button` 4 is L and 5 is R, in the bubble's own grey. (cx, cy) is its centre. X and
 * Y are 5 pixels wide, so their bubble goes without one of its middle columns: they could not be centred in it else. */
CC_COLD static void CButtonBadge(const SSurf* s, int32_t cx, int32_t cy, int button) {
    static const uint32_t kBadge[4] = { RGB(208, 40, 48), RGB(224, 152, 0), RGB(32, 96, 216), RGB(24, 144, 64) };
    static const char kName[6] = { 'A', 'B', 'X', 'Y', 'L', 'R' };
    const uint32_t color = button < 4 ? kBadge[button] : CC_GAME_FACE;
    const int32_t odd = button == 2 || button == 3;
    const SecondScreenThemeSprite* bubble = Port_SecondScreenTheme_Get(SST_BUTTON_A);
    if (bubble && bubble->px && bubble->w == 16 && bubble->h == 16) {
        const uint32_t face = bubble->px[5 * 16 + 7], soft = bubble->px[3 * 16 + 5];
        for (int32_t y = 0; y < 16; y++)
            for (int32_t x = 0; x < 16; x++) {
                uint32_t c = bubble->px[y * 16 + x];
                if (c == 0) continue;
                /* The face, and the letter on it; the outline's corners use the face's colour too. */
                const int32_t ex = 2 * x - 15, ey = 2 * y - 16;
                if ((c == face && ex * ex + ey * ey <= 90) || (x >= 7 && x < 11 && y >= 6 && y < 11)) c = color;
                else if (c == soft && button < 4) c = MixColor(CC_GAME_RING, color, 110);
                if (odd && x == 8) continue;
                const int32_t px = cx - 8 + x - (odd && x > 8);
                FillRect(s, px, cy - 8 + y, px + 1, cy - 7 + y, c);
            }
    } else { /* no ROM art */
        CDisc(s, cx, cy, 6, RGB(16, 16, 24));
        CDisc(s, cx, cy, 5, color);
    }
    CGameLetter(s, cx - 2 - odd, cy - 2, kName[button], button < 4 ? RGB(255, 255, 255) : CC_GAME_OUT_MID);
}

/* The same bubble drawn out to `w` pixels, with a word in 3x5 letters. (cx, cy) is its centre. */
CC_COLD static void CPillBadge(const SSurf* s, int32_t cx, int32_t cy, int32_t w, const char* word) {
    static const struct {
        char letter;
        uint8_t rows[5];
    } kLetters[] = { { 'S', { 7, 4, 7, 1, 7 } }, { 'E', { 7, 4, 6, 4, 7 } }, { 'L', { 4, 4, 4, 4, 7 } },
                     { 'Z', { 7, 1, 2, 4, 7 } }, { 'R', { 6, 5, 6, 5, 5 } }, { 'C', { 7, 4, 4, 4, 7 } },
                     { 'T', { 7, 2, 2, 2, 2 } } };
    const int32_t x0 = cx - w / 2;
    const SecondScreenThemeSprite* bubble = Port_SecondScreenTheme_Get(SST_BUTTON_A);
    if (bubble && bubble->px && bubble->w == 16 && bubble->h == 16) {
        for (int32_t y = 0; y < 16; y++)
            for (int32_t x = 0; x < w; x++) {
                const int32_t bx = x < 8 ? x : x >= w - 8 ? x - (w - 16) : 8;
                uint32_t c = bubble->px[y * 16 + bx];
                if (c == 0) continue;
                if (bx >= 7 && bx < 11 && y >= 6 && y < 11) c = CC_GAME_FACE; /* the A */
                FillRect(s, x0 + x, cy - 8 + y, x0 + x + 1, cy - 7 + y, c);
            }
    } else { /* no ROM art */
        CBox(s, x0 + 3, cy - 6, w - 6, 12, CC_GAME_FACE, CC_GAME_OUT_MID);
    }
    int32_t lx = cx - ((int32_t)strlen(word) * 4 - 1) / 2;
    for (; *word != 0; word++, lx += 4)
        for (size_t l = 0; l < sizeof(kLetters) / sizeof(kLetters[0]); l++)
            for (int32_t i = 0; kLetters[l].letter == *word && i < 15; i++)
                if (kLetters[l].rows[i / 3] & (4u >> (i % 3)))
                    FillRect(s, lx + i % 3, cy - 2 + i / 3, lx + i % 3 + 1, cy - 1 + i / 3, CC_GAME_OUT_MID);
}

/* SELECT on an item, about as wide as R. */
static void CSelectBadge(const SSurf* s, int32_t cx, int32_t cy) {
    CPillBadge(s, cx, cy, 29, "SEL");
}

/* ZL (`right` 0) and ZR on an item. */
enum { CC_Z_BADGE_W = 19 };
static void CZBadge(const SSurf* s, int32_t cx, int32_t cy, int right) {
    CPillBadge(s, cx, cy, CC_Z_BADGE_W, right ? "ZR" : "ZL");
}

/* L with R (`combo` 0) or with SELECT (1), side by side, the first centred on (cx, cy). */
CC_COLD static void CComboBadges(const SSurf* s, int32_t cx, int32_t cy, int combo) {
    CButtonBadge(s, cx, cy, 4);
    if (combo == 0) CButtonBadge(s, cx + 11, cy, 5);
    else CSelectBadge(s, cx + 18, cy);
}

/* L: the game's R mirrored, with its own letter. Lit while its layer of items is on show, and down while L is held. */
enum { CC_SHOULDER_W = 24, CC_SHOULDER_H = 16 };
CC_COLD static void CShoulderL(const SSurf* s, int32_t x, int32_t y, int lit, int down) {
    const SecondScreenThemeSprite* r = Port_SecondScreenTheme_Get(SST_BUTTON_R);
    const uint32_t lamp = RGB(248, 192, 48);
    if (down) y++;
    if (r && r->px && r->w == CC_SHOULDER_W && r->h == CC_SHOULDER_H) {
        const uint32_t face = r->px[6 * CC_SHOULDER_W + 8], soft = r->px[4 * CC_SHOULDER_W + 8];
        for (int32_t py = 0; py < CC_SHOULDER_H; py++)
            for (int32_t px = 0; px < CC_SHOULDER_W; px++) {
                uint32_t c = r->px[py * CC_SHOULDER_W + px];
                if (c == 0) continue;
                if (px >= 16 && px < 20 && py >= 7 && py < 12) c = face; /* the R */
                /* Only the face lights up, not the outline's corners in its colour: those touch no face. */
                if (lit && c == face && px > 0 && px < CC_SHOULDER_W - 1) {
                    const uint32_t a = r->px[py * CC_SHOULDER_W + px - 1], b = r->px[py * CC_SHOULDER_W + px + 1];
                    if (a == face || b == face || (a == soft && b == soft) || (py >= 6 && px >= 16 && px < 21)) c = lamp;
                }
                const int32_t dx = x + CC_SHOULDER_W - 1 - px;
                FillRect(s, dx, y + py, dx + 1, y + py + 1, c);
            }
    } else {
        CBox(s, x, y, CC_SHOULDER_W, CC_SHOULDER_H, lit ? lamp : CC_GAME_FACE, CC_GAME_OUT_MID);
    }
    CGameLetter(s, x + 5, y + 6, 'L', CC_GAME_OUT_MID);
}

/* What L does with whom Link has in front, a kinstone fusion, lettered as the game's R labels: over the middle of the L at x
 * or from its edge. Not at all if it would run into R's label, which starts at `end`. */
CC_COLD static void CFuseLabel(const SSurf* s, int32_t x, int32_t end, int32_t y, int language) {
    uint8_t px[PORT_FUSE_LABEL_W * PORT_FUSE_LABEL_H];
    const int w = Port_FuseLabel_Build(language, px);
    static const uint32_t kInk[6] = { RGB(80, 96, 104),   RGB(112, 136, 144), RGB(160, 176, 192),
                                      RGB(208, 216, 232), RGB(248, 248, 248), RGB(0, 0, 0) };
    if (w < CC_SHOULDER_W) x += (CC_SHOULDER_W - w) / 2;
    if (x + w > end) return;
    for (int py = 0; py < PORT_FUSE_LABEL_H; py++)
        for (int i = 0; i < w; i++) {
            const uint8_t c = px[py * PORT_FUSE_LABEL_W + i];
            if (c != 0) FillRect(s, x + i, y + py, x + i + 1, y + py + 1, kInk[c - (PORT_FUSE_LABEL_SHADOW - 1)]);
        }
}

/* A two-line cell: the name dimmed on top, the value under it in `valueColor`.
 * action 0 = information only (no tap target, darker edge). */
static void CCell(const SSurf* s, TargetList* tl, int32_t x, int32_t y, int32_t w, int32_t h, const char* name,
                  const char* value, uint32_t valueColor, uint8_t action, uint8_t arg) {
    CSeedFrom(name);
    CBox(s, x, y, w, h, CC_CELL, action ? CC_CELL_EDGE : CC_TAB);
    CText(s, x + 4, y + 4, CC_DIM, name);
    CText(s, x + 4, y + 14, valueColor, value);
    if (action) {
        AddTarget(tl, (float)x, (float)y, (float)(x + w), (float)(y + h), action, arg);
    }
}

/* A one-line button with a centred label. */
static void CButton(const SSurf* s, TargetList* tl, int32_t x, int32_t y, int32_t w, int32_t h, const char* label,
                    uint32_t textColor, uint8_t action, uint8_t arg) {
    CSeedFrom(label);
    CBox(s, x, y, w, h, CC_BTN, CC_BTN_EDGE);
    CTextCentered(s, x + w / 2, y + (h - kUiGlyphH) / 2, textColor, label);
    AddTarget(tl, (float)x, (float)y, (float)(x + w), (float)(y + h), action, arg);
}

/* Column `col` of `cols` across the content width: x and w, the gaps shared out. */
static void CColumn(int32_t width, int cols, int col, int span, int32_t* x, int32_t* w) {
    int32_t inner = width - 2 * CC_MARGIN - (cols - 1) * CC_GAP;
    int32_t x0 = CC_MARGIN + (inner * col) / cols + col * CC_GAP;
    int32_t x1 = CC_MARGIN + (inner * (col + span)) / cols + (col + span - 1) * CC_GAP;
    *x = x0;
    *w = x1 - x0;
}

/* ---- tab bar ---- */
/* mzm's and sm-3ds's layout: 30x20 icon tabs from the left, then the theme
 * button, and the clock, Wi-Fi bars and battery on the right. */

static int CompactTabCount(void) {
    return TMC3DS_DEBUG_TOOLS ? 7 : 6;
}

/* Set by the 3DS glue (port_second_screen_3ds.c) while no game runs (intro,
 * title, file select): every tab still shows; MAP, ITEMS and QUEST paint
 * Compact_PaintNoGame instead of reading the (zeroed) snapshot. */
static uint8_t sCompactNoGame;

enum { CC_TAB_W = 30, CC_TAB_STEP = 34, CC_TAB_X0 = 4 };

/* 13x12 pixel-art icons, '#' = ink. */
static const char* const kIconItems[12] = {
    "......#......", ".....###.....", ".....###.....", ".....###.....", ".....###.....", ".....###.....",
    ".....###.....", "..#########..", "..#########..", ".....###.....", ".....###.....", "....#####....",
};
static const char* const kIconQuest[12] = {
    ".............", "..###...###..", ".#####.#####.", "#############", "#############", "#############",
    ".###########.", "..#########..", "...#######...", "....#####....", ".....###.....", "......#......",
};
static const char* const kIconMap[12] = {
    "####.###.####", "####.###.####", "####.###.####", ".............", "####.....####", "####.....####",
    "####.....####", ".............", "####.###.####", "####.###.####", "####.###.####", ".............",
};
static const char* const kIconOptions[12] = {
    ".............", "...###.......", "#############", "...###.......", ".............", "........###..",
    "#############", "........###..", ".............", ".###.........", "#############", ".###.........",
};
static const char* const kIconDebug[12] = {
    "....#...#....", ".....###.....", "....#####....", "#..#######..#", ".#.###.###.#.", "...###.###...",
    "####.....####", "...###.###...", ".#.###.###.#.", "#..#######..#", "....#####....", ".............",
};

static const char* const kIconStates[12] = {
    "###########..", "#..#####..##.", "#..#####..###", "#..#####..###", "#.........###", "#############",
    "#...........#", "#.#########.#", "#...........#", "#.#########.#", "#...........#", "#############",
};

static const char* const kIconRetro[12] = { /* a trophy */
    "..#########..", "##.#######.##", "#..#######..#", "#..#######..#", ".#.#######.#.", "..#.#####.#..",
    "....#####....", ".....###.....", "......#......", "......#......", "....#####....", "...#######...",
};

static void CIcon(const SSurf* s, int32_t cx, int32_t cy, const char* const* rows, uint32_t color) {
    for (int y = 0; y < 12; y++) {
        for (int x = 0; x < 13; x++) {
            if (rows[y][x] == '#') {
                FillRect(s, cx - 6 + x, cy - 6 + y, cx - 5 + x, cy - 5 + y, color);
            }
        }
    }
}

/* The battery, far right: a 23x13 shell, room for its charge in percent ("100") inside, and a 2x5 nub. The inside is
 * dark in every theme, so that the white number reads on it and on the fill alike. While it charges the shell is lit,
 * steadily, and small lights, as the ones that float about a Zelda forest, are born in it, sway up behind the number and
 * go out just above it, in the free part of the bar around it (CC_FLY_REACH pixels): enough to tell, not to distract
 * (owner). Four or five are up at a time. */
enum { CC_BAT_W = 23, CC_BAT_H = 13, CC_FLY_REACH = 4, CC_FLY_MS = 125 };
enum { CC_FLIES = 7, CC_FLY_LIFE = 26, CC_FLY_CYCLE = 42 }; /* in steps of CC_FLY_MS */
enum { CC_BAT_BOX_W = CC_FLY_REACH + CC_BAT_W + 4, CC_BAT_BOX_H = CC_BAT_H + 2 * CC_FLY_REACH };

static uint32_t sCcBatteryUnder[CC_BAT_BOX_W * CC_BAT_BOX_H]; /* the bar behind the battery and its lights */
static int32_t sCcBatteryY = -1;                               /* the shell's top as last painted; -1: never */
static volatile int sCcFlyStep = -1;                           /* what is on screen, as CFlyStep */

/* Which step of their round the lights are at; -1 when not charging. */
static int CFlyStep(void) {
    uint8_t level = 0, charging = 0;
    int percent = -1;
    if (!Platform3DS_BatteryStatus(&level, &percent, &charging) || !charging) return -1;
    return (int)(Platform3DS_Milliseconds() / CC_FLY_MS % CC_FLY_CYCLE);
}

static void CFlyDot(const SSurf* s, int32_t x, int32_t y, uint32_t color, int alpha) {
    if (x < 0 || y < 0 || x >= s->w || y >= s->h) return;
    uint32_t* px = &s->px[(size_t)y * (size_t)s->stride + (size_t)x];
    *px = MixColor(*px, color, alpha);
}

CC_COLD static void CFireflies(const SSurf* s, int32_t bx, int32_t by, int step) {
    static const struct {
        uint8_t x, start, sway; /* column in the shell, first step, where in the sway it starts */
    } kFlies[CC_FLIES] = { { 5, 0, 0 }, { 16, 6, 3 }, { 10, 12, 6 }, { 19, 18, 1 }, { 3, 24, 5 }, { 13, 30, 2 }, { 18, 36, 7 } };
    static const int8_t kSway[8] = { 0, 1, 2, 1, 0, -1, -2, -1 };
    /* Out of the shell they are over the bar: on a light one, a deeper gold-green. */
    const int light = ((CC_BAR & 0xff) + ((CC_BAR >> 8) & 0xff) + ((CC_BAR >> 16) & 0xff)) > 3 * 150;
    for (int i = 0; i < CC_FLIES; i++) {
        const int age = (step + CC_FLY_CYCLE - kFlies[i].start) % CC_FLY_CYCLE;
        if (age >= CC_FLY_LIFE) continue;
        const int32_t x = bx + kFlies[i].x + kSway[(age / 3 + kFlies[i].sway) & 7];
        const int32_t y = by + 9 - age * 12 / (CC_FLY_LIFE - 1);
        const int left = CC_FLY_LIFE - age;
        const int alpha = age < 4 ? (age + 1) * 51 : left < 8 ? left * 32 : 255;
        const int out = light && y <= by;
        const uint32_t core = out ? RGB(112, 136, 0) : RGB(244, 255, 170), halo = out ? RGB(144, 168, 24) : RGB(190, 240, 90);
        CFlyDot(s, x, y, core, alpha);
        CFlyDot(s, x - 1, y, halo, alpha * 2 / 5);
        CFlyDot(s, x + 1, y, halo, alpha * 2 / 5);
        CFlyDot(s, x, y - 1, halo, alpha * 2 / 5);
        CFlyDot(s, x, y + 1, halo, alpha * 2 / 5);
    }
}

static void CBattery(const SSurf* s, int32_t bx, int32_t by) {
    const int step = CFlyStep();
    const uint32_t frame = step >= 0 ? sCc->barWarn : CC_BAR_DIM;
    FillRect(s, bx + 1, by, bx + CC_BAT_W - 1, by + CC_BAT_H, frame);
    FillRect(s, bx, by + 1, bx + CC_BAT_W, by + CC_BAT_H - 1, frame);
    FillRect(s, bx + CC_BAT_W, by + 4, bx + CC_BAT_W + 2, by + 9, frame);
    FillRect(s, bx + 1, by + 1, bx + CC_BAT_W - 1, by + CC_BAT_H - 1, RGB(28, 30, 38));
    uint8_t level = 0, charging = 0;
    int percent = -1;
    const int known = Platform3DS_BatteryStatus(&level, &percent, &charging);
    if (known) {
        const int share = percent >= 0 ? percent : level * 20;
        const int32_t w = (share * (CC_BAT_W - 2) + 50) / 100;
        const uint32_t fill = charging ? sCc->barGood : share <= 15 ? sCc->barBad : share <= 35 ? sCc->barWarn : sCc->barGood;
        FillRect(s, bx + 1, by + 1, bx + 1 + w, by + CC_BAT_H - 1, MixColor(fill, RGB(0, 0, 0), 116));
    } else {
        FillRect(s, bx + 8, by + 6, bx + 15, by + 7, CC_BAR_FAINT);
    }
    if (step >= 0) CFireflies(s, bx, by, step);
    sCcFlyStep = step;
    if (known && percent >= 0) {
        char num[8];
        snprintf(num, sizeof(num), "%d", percent);
        CText(s, bx + (CC_BAT_W - CTextWidth(num)) / 2, by + 3, RGB(255, 255, 255), num);
    }
}

/* The bar behind the battery, kept (`save`) by a whole paint and put back before the battery alone is painted. */
static void CBatteryUnder(const SSurf* s, int32_t bx, int32_t by, int save) {
    for (int32_t r = 0; r < CC_BAT_BOX_H; r++) {
        uint32_t* row = s->px + (size_t)(by - CC_FLY_REACH + r) * (size_t)s->stride + (bx - CC_FLY_REACH);
        uint32_t* kept = sCcBatteryUnder + r * CC_BAT_BOX_W;
        memcpy(save ? kept : row, save ? row : kept, CC_BAT_BOX_W * sizeof(uint32_t));
    }
}

/* The next step of the lights is due, and nothing else may be: see Port_SecondScreen_3DS_PaintBattery. */
int Port_SecondScreen_3DS_ChargeLightsDue(void) {
    return sCcBatteryY >= 0 && sCcFlyStep >= 0 && CFlyStep() != sCcFlyStep;
}

/* The battery alone, over a copy of the picture on screen: the lights move eight times a second, and a whole
 * paint for each step would cost far more than they are worth. */
void Port_SecondScreen_3DS_PaintBattery(uint32_t* pixels, int width, int height, int strideInPixels) {
    const SSurf s = { pixels, width, height, strideInPixels };
    if (sCcBatteryY < 0) return;
    CBatteryUnder(&s, width - 4 - CC_BAT_W, sCcBatteryY, 0);
    CBattery(&s, width - 4 - CC_BAT_W, sCcBatteryY);
}

static void CStatus(const SSurf* s, int32_t ty) {
    const uint32_t frame = CC_BAR_DIM, dim = CC_BAR_FAINT;
    const int32_t cy = ty + CC_TAB_H / 2;
    const int32_t bx = s->w - 4 - CC_BAT_W, by = cy - 6;
    CBatteryUnder(s, bx, by, 1);
    CBattery(s, bx, by);
    sCcBatteryY = by;
    /* Wi-Fi: three rising bars on the battery's baseline. */
    const int wifi = Platform3DS_WifiStrength();
    const int32_t wx = bx - 18;
    for (int i = 0; i < 3; i++) {
        int32_t h = 3 + i * 2;
        FillRect(s, wx + i * 4, cy + 4 - h, wx + i * 4 + 2, cy + 4, i < wifi ? frame : dim);
    }
    /* Clock, left of the bars. The console clock is local time. */
    char buf[8] = "--:--";
    time_t t = time(NULL);
    struct tm* tm = gmtime(&t);
    if (tm) snprintf(buf, sizeof(buf), "%02d:%02d", tm->tm_hour, tm->tm_min);
    CText(s, wx - 4 - CTextWidth(buf), cy - 3, CC_BAR_TEXT, buf);
}

/* What the status icons last showed: the tab bar is repainted when they change
 * (Port_SecondScreen_3DS_NeedsPeriodicRefresh). */
static int sCompactChromeKey = -1;

static int CompactChromeKey(void) {
    time_t t = time(NULL);
    struct tm* tm = gmtime(&t);
    uint8_t level = 0, charging = 0;
    int percent = -1;
    Platform3DS_BatteryStatus(&level, &percent, &charging);
    if (percent < 0) percent = 101 + level;
    return ((tm ? tm->tm_hour * 60 + tm->tm_min : 0) * 4 + Platform3DS_WifiStrength()) * 256 + percent * 2 +
           (charging ? 1 : 0);
}

static int Compact_ChromeChanged(void) {
    return CompactChromeKey() != sCompactChromeKey;
}

/* The bar's material: planks, or a slab lit from above. */
CC_COLD static void CBarDress(const SSurf* s, int32_t ty) {
    if (sCc->skin == CC_SKIN_WOOD) {
        CWoodGrain(s, 0, ty + (sCcTabsBottom ? 1 : 0), s->w, CC_TAB_H - 1, CC_BAR, sCc->artLo, 12);
    } else if (sCc->skin == CC_SKIN_STONE) {
        FillRect(s, 0, ty + (sCcTabsBottom ? 1 : 0), s->w, ty + (sCcTabsBottom ? 2 : 1),
                 MixColor(CC_BAR, RGB(255, 255, 255), 128));
        FillRect(s, 0, ty + CC_TAB_H - (sCcTabsBottom ? 1 : 2), s->w, ty + CC_TAB_H - (sCcTabsBottom ? 0 : 1),
                 MixColor(CC_BAR, CC_TAB_EDGE, 96));
    }
}

static const uint8_t kCcTabs[7] = { SS_TAB_MAP,   SS_TAB_ITEMS, SS_TAB_QUEST, SS_TAB_STATES,
                                    SS_TAB_RETRO, SS_TAB_SETTINGS, SS_TAB_DEBUG };

/* Where to tap for the tab after (`step` 1) or before (-1) the open one, round the ends. */
CC_COLD void Port_SecondScreen_TabStepAt(int step, int* x, int* y) {
    const int n = CompactTabCount();
    int at = 0;
    UI_LOCK();
    for (int i = 0; i < n; i++)
        if (kCcTabs[i] == sUi.tab) at = i;
    UI_UNLOCK();
    at = (at + step + n) % n;
    *x = CC_TAB_X0 + at * CC_TAB_STEP + CC_TAB_W / 2;
    *y = CcTabY(240) + CC_TAB_H / 2;
}

static void Compact_PaintTabBar(const SSurf* s, TargetList* tl, int activeTab, int settingsPage) {
    static const char* const* const kIcons[7] = { kIconMap,    kIconItems,   kIconQuest,
                                                  kIconStates, kIconRetro,   kIconOptions, kIconDebug };
    int n = CompactTabCount();
    int32_t ty = CcTabY(s->h);
    FillRect(s, 0, ty, s->w, ty + CC_TAB_H, CC_BAR);
    FillRect(s, 0, sCcTabsBottom ? ty : ty + CC_TAB_H - 1, s->w, sCcTabsBottom ? ty + 1 : ty + CC_TAB_H,
              CC_TAB_EDGE);
    CBarDress(s, ty);
    sCompactChromeKey = CompactChromeKey();
    CStatus(s, ty);

    (void)settingsPage;
    for (int i = 0; i < n; i++) {
        int32_t x = CC_TAB_X0 + i * CC_TAB_STEP;
        int on = activeTab == kCcTabs[i];
        sCcSeed = 0x9E3779B9u * (uint32_t)(i + 1);
        CBox(s, x, ty + 2, CC_TAB_W, CC_TAB_H - 4, on ? CC_TAB_ON : CC_TAB, on ? CC_TAB_ON_EDGE : CC_TAB_EDGE);
        CIcon(s, x + CC_TAB_W / 2, ty + CC_TAB_H / 2, kIcons[i], on ? CC_TAB_ON_TEXT : CC_DIM);
        AddTarget(tl, (float)x, (float)ty, (float)(x + CC_TAB_W + 2), (float)(ty + CC_TAB_H), SS_ACT_TAB,
                  kCcTabs[i]);
    }
    /* The theme is picked in OPTIONS (THEME); the tab bar has no shortcut. */
}

/* The pause menu's parchment, slab and wells, where the shared screens ask
 * for them (the quest lists and their wells): this screen's own background
 * and boxes instead, so every tab is drawn the same way. */
static void Compact_BoxPainter(uint32_t* pixels, int32_t bufW, int32_t bufH, int32_t stride, int32_t x, int32_t y,
                               int32_t w, int32_t h, int kind) {
    const SSurf surf = { pixels, bufW, bufH, stride };
    switch (kind) {
        case SS_BOX_BACKDROP: CBackdrop(&surf, x, y, x + w, y + h); break;
        case SS_BOX_PLATE: CBox(&surf, x, y, w, h, CC_CELL, CC_CELL_EDGE); break;
        default: CBox(&surf, x, y, w, h, MixColor(CC_CELL, CC_BG, 128), CC_TAB_EDGE); break;
    }
}

/* The theme picked in the config, and its panel backdrop with it. */
static void Compact_ApplyThemeFromConfig(void) {
    Port_SecondScreenTheme_SetBoxPainter(Compact_BoxPainter);
    Port_SecondScreen_3DS_SetUiTheme(Port_Config_GetUiTheme());
    Port_SecondScreen_3DS_SetUiTabsBottom(Port_Config_GetUiTabsBottom());
    /* The theme owns the panel backdrop; there is no separate option. */
    if (Port_Config_GetSecondScreenBackdrop() != sCc->backdrop) Port_Config_SetSecondScreenBackdrop(sCc->backdrop);
}

static void Compact_NextTheme(void) {
    int next = (int)(sCc - kCcThemes + 1) % CC_THEME_COUNT;
    Port_Config_SetUiTheme(next);
    Port_SecondScreen_3DS_SetUiTheme(next);
    Port_Config_SetSecondScreenBackdrop(sCc->backdrop);
}

static void Compact_ToggleTabsBottom(void) {
    Port_Config_SetUiTabsBottom(!sCcTabsBottom);
    Port_SecondScreen_3DS_SetUiTabsBottom(!sCcTabsBottom);
}

/* Whose port this is and where it comes from: copies are passed on without either. Shown at the title screen and the
 * file select (Compact_PaintNoGame) and at the end of OPTIONS. */
static const char kCreditLine[] = "MINISH CAP 3DS BY TINAUT1986";
static const char kCreditUrl[] = "GITHUB.COM/TINAUT1986/ZELDA-TMC-3DS";

/* ---- OPTIONS ---- */

/* The value of a setting cell and its colour: green for "on", the plain text
 * colour for a choice, dimmed for "off". Shorter words than the old rows, so a
 * value fits a quarter-width cell. */
static uint32_t CompactSettingValue(int setting, char* out, int cap) {
    int on = GetSettingState(setting, out, cap);
    switch (setting) {
        case SS_SET_ASPECT_RATIO:
            return CC_TEXT;
        case SS_SET_DISPLAY_STYLE:
            if (Port_Config_Get3DSDisplayStyle() == PORT_3DS_DISPLAY_PIXEL_PERFECT) snprintf(out, (size_t)cap, "PIXEL P.");
            return CC_TEXT;
        case SS_SET_BACKDROP:
            return CC_TEXT;
        case SS_SET_TURBO:
            return CC_WARN;
        case SS_SET_VOLUME:
            snprintf(out + strlen(out), (size_t)cap - strlen(out), "%%");
            return on ? CC_GOOD : CC_DIM;
        case SS_SET_TOP_HUD:
            return on ? CC_GOOD : CC_WARN;
        case SS_SET_FRAMES:
            return on ? CC_GOOD : (Port_Config_GetFramePacing() == PORT_3DS_PACING_NO_SKIP ? CC_WARN : CC_TEXT);
        default:
            return on ? CC_GOOD : CC_DIM;
    }
}

static int32_t CRowY(int row) {
    return CcContentTop() + 2 + row * (CC_CELL_H + CC_GAP);
}

static void CSettingCellAt(const SSurf* s, TargetList* tl, int32_t y, int col, int span, const char* name,
                           int setting) {
    int32_t x, w;
    char value[24];
    CColumn(s->w, 4, col, span, &x, &w);
    uint32_t color = CompactSettingValue(setting, value, sizeof(value));
    CCell(s, tl, x, y, w, CC_CELL_H, name, value, color, SS_ACT_SETTING, (uint8_t)setting);
}

static void CSettingCell(const SSurf* s, TargetList* tl, int row, int col, int span, const char* name, int setting) {
    CSettingCellAt(s, tl, CRowY(row), col, span, name, setting);
}

/* ---- scrolling lists (OPTIONS, STATES) ----
 * The finger's drag arrives in sUi.dragDy, the scroll bar's position in sUi.scrollFrac
 * (Port_SecondScreen_OnTouchMove); a list keeps its own offset, clamped here. The bar sits in a gutter on
 * the right and its strip is a wider target than it looks. */
enum { CC_SB_GUTTER = 8, CC_SB_GRAB = 12 };

static void CScrollUpdate(float* scroll, float maxScroll) {
    float drag, frac;
    UI_LOCK();
    drag = sUi.dragDy;
    frac = sUi.scrollFrac;
    sUi.dragDx = sUi.dragDy = 0.0f;
    sUi.scrollFrac = -1.0f;
    UI_UNLOCK();
    *scroll -= drag;
    if (frac >= 0.0f) *scroll = frac * maxScroll;
    if (*scroll > maxScroll) *scroll = maxScroll;
    if (*scroll < 0.0f) *scroll = 0.0f;
}

/* Draws the bar in `v` (a view whose top is the screen row `screenTop`) and tells the tap thread where it is. */
static void CScrollBar(const SSurf* v, int32_t screenTop, float scroll, float maxScroll, int32_t totalH) {
    if (maxScroll <= 0.0f) return;
    const int32_t trackH = v->h - 2 * CC_MARGIN;
    int32_t barH = (int32_t)((float)trackH * (float)v->h / (float)totalH);
    if (barH < 14) barH = 14;
    const int32_t barY = CC_MARGIN + (int32_t)((float)(trackH - barH) * scroll / maxScroll);
    FillRect(v, v->w - 6, CC_MARGIN, v->w - 2, CC_MARGIN + trackH, CC_CELL);
    FillRect(v, v->w - 6, barY, v->w - 2, barY + barH, CC_DIM);
    UI_LOCK();
    sUi.sbMax = maxScroll;
    sUi.sbX0 = v->w - CC_SB_GRAB;
    sUi.sbTop = screenTop + CC_MARGIN;
    sUi.sbTrackH = trackH;
    sUi.sbBarH = barH;
    UI_UNLOCK();
}

/* Moves the hit boxes added since `first` (made in a view's coordinates) onto the screen and cuts them to the view. */
static void CScrollTargets(TargetList* tl, int first, int32_t top, int32_t bottom) {
    int kept = first;
    for (int i = first; i < tl->n; i++) {
        TapTarget tt = tl->t[i];
        tt.y0 += top;
        tt.y1 += top;
        if (tt.y0 < top) tt.y0 = top;
        if (tt.y1 > bottom) tt.y1 = bottom;
        if (tt.y0 < tt.y1) tl->t[kept++] = tt;
    }
    tl->n = kept;
}

/* A group heading: its name dimmed, a rule running on to the right. */
static void COptTitle(const SSurf* s, int32_t y, const char* title) {
    /* Straight on the backdrop, not on a cell. */
    const int flat = sCc->skin == CC_SKIN_FLAT;
    int32_t w = CText(s, CC_MARGIN + 1, y, flat ? CC_DIM : CC_TEXT, title);
    FillRect(s, CC_MARGIN + 1 + w + 4, y + 3, s->w - CC_MARGIN - 4, y + 4, CC_CELL_EDGE);
}

/* The OPTIONS list, grouped, scrolled by dragging (Port_SecondScreen_OnTouchMove): the pixels the
 * finger moved arrive in sUi.dragDy. Everything is laid out from y = 2 - scroll in a view of its own, so
 * the tab bar is never painted over and a cell cut by the view is cut cleanly. */
enum {
    OPT_TITLE_H = 12,
    OPT_ROW_H = CC_CELL_H + CC_GAP,
    OPT_FOOTER_H = 4 * 10 + 6,
    /* top margin + 4 group titles + 8 rows of cells + the footer + bottom margin */
    OPT_TOTAL_H = 2 + 4 * OPT_TITLE_H + 8 * OPT_ROW_H + OPT_FOOTER_H + CC_MARGIN,
};
static float sOptScroll;

/* The WEB GUIDE cell shows the address once the server is up, a moment after the tap. */
static char sWebGuidePainted[32];
static int Compact_WebGuideNeedsPaint(void) {
    char now[32];
    WebGuide_Address(now, sizeof(now));
    return strcmp(now, sWebGuidePainted) != 0;
}

static void Compact_PaintOptions(const SSurf* s, TargetList* tl) {
    const int32_t top = CcContentTop(), bottom = CcContentBottom(s->h);
    CBackdrop(s, 0, top, s->w, bottom);
    SSurf v = *s;
    v.px = s->px + (size_t)top * (size_t)s->stride;
    v.h = bottom - top;
    const float maxScroll = (float)(OPT_TOTAL_H - v.h) > 0.0f ? (float)(OPT_TOTAL_H - v.h) : 0.0f;
    CScrollUpdate(&sOptScroll, maxScroll);
    SSurf body = v;
    body.w = v.w - (maxScroll > 0.0f ? CC_SB_GUTTER : 0);

    const int firstTarget = tl->n;
    int32_t y = 2 - (int32_t)sOptScroll;
    const SSurf* t = &body;

    COptTitle(t, y, "SCREEN");
    y += OPT_TITLE_H;
    CSettingCellAt(t, tl, y, 0, 1, "VIEW", SS_SET_ASPECT_RATIO);
    CSettingCellAt(t, tl, y, 1, 1, "STYLE", SS_SET_DISPLAY_STYLE);
    CSettingCellAt(t, tl, y, 2, 1, "FRAMES", SS_SET_FRAMES);
    CSettingCellAt(t, tl, y, 3, 1, "TOP HUD", SS_SET_TOP_HUD);
    y += OPT_ROW_H;
    {
        /* The mode name opens the COLOURS page; GREEN once a grade is on. */
        PortColourGrade grade;
        Port_Config_GetColourGrade(&grade);
        int32_t x, w;
        CColumn(t->w, 4, 0, 1, &x, &w);
        CCell(t, tl, x, y, w, CC_CELL_H, "COLOURS", Port_Text_Tr(Port_ColourModeName(grade.mode)),
              grade.mode != PORT_COLOUR_OFF ? CC_GOOD : CC_DIM, SS_ACT_SETTINGS_PAGE, SS_SETTINGS_COLOURS);
    }
    CSettingCellAt(t, tl, y, 1, 1, "GBA GRID", SS_SET_GBA_GRID);
    CSettingCellAt(t, tl, y, 2, 1, "FRAME", SS_SET_GBA_FRAME);
    CSettingCellAt(t, tl, y, 3, 1, "NEIGHBOURS", SS_SET_NEIGHBOURS);
    y += OPT_ROW_H;
    CSettingCellAt(t, tl, y, 0, 1, "3D WORLD", SS_SET_STEREO_WORLD);
    y += OPT_ROW_H;

    COptTitle(t, y, "GAME");
    y += OPT_TITLE_H;
    CSettingCellAt(t, tl, y, 0, 1, "TURBO", SS_SET_TURBO);
    CSettingCellAt(t, tl, y, 1, 2, "TURBO BUTTON", SS_SET_TURBO_BUTTON);
    CSettingCellAt(t, tl, y, 3, 1, "TURBO MODE", SS_SET_TURBO_MODE);
    y += OPT_ROW_H;
    CSettingCellAt(t, tl, y, 0, 1, "VOLUME", SS_SET_VOLUME);
    CSettingCellAt(t, tl, y, 1, 1, "AUTOSAVE", SS_SET_AUTOSAVE);
    CSettingCellAt(t, tl, y, 2, 2, "HOLD TEXT", SS_SET_HOLD_ADVANCE);
    y += OPT_ROW_H;

    /* The map's switches (MAP FOLLOW) are chips on the map itself. */
    COptTitle(t, y, "INTERFACE");
    y += OPT_TITLE_H;
    {
        int32_t x, w;
        CColumn(t->w, 4, 0, 1, &x, &w);
        CCell(t, tl, x, y, w, CC_CELL_H, "THEME", sCc->name, CC_ACCENT, SS_ACT_THEME, 0);
        CColumn(t->w, 4, 1, 1, &x, &w);
        CCell(t, tl, x, y, w, CC_CELL_H, "TABS", sCcTabsBottom ? "BOTTOM" : "TOP", CC_TEXT, SS_ACT_TABS, 0);
    }
    CSettingCellAt(t, tl, y, 2, 1, "SHOW FPS", SS_SET_SHOW_FPS);
    if (Platform3DS_IsNew3DS()) CSettingCellAt(t, tl, y, 3, 1, "ZL / ZR", SS_SET_Z_TABS);
    y += OPT_ROW_H;

    COptTitle(t, y, "SYSTEM");
    y += OPT_TITLE_H;
    {
        int32_t x, w;
        CColumn(t->w, 4, 0, 2, &x, &w);
        UpdateStatus st;
        Updater_GetStatus(&st);
        const char* value = st.state == UPDATE_AVAILABLE ? "NEW VERSION" : (st.prerelease ? "+ BETAS" : "STABLE");
        CCell(t, tl, x, y, w, CC_CELL_H, "UPDATES", value, st.state == UPDATE_AVAILABLE ? CC_WARN : CC_TEXT,
              SS_ACT_SETTINGS_PAGE, SS_SETTINGS_UPDATE);
    }
    CSettingCellAt(t, tl, y, 2, 2, "WEB GUIDE", SS_SET_WEB_GUIDE);
    WebGuide_Address(sWebGuidePainted, sizeof(sWebGuidePainted));
    y += OPT_ROW_H;
    CSettingCellAt(t, tl, y, 0, 2, "IMPORT GBA SAVE", SS_SET_VC_IMPORT);
    y += OPT_ROW_H;

    /* Footer: who we are and what we are built on. */
    char line[64];
    y += 2;
    CTextCentered(t, t->w / 2, y, CC_TEXT, kCreditLine);
    CTextCentered(t, t->w / 2, y + 10, CC_DIM, kCreditUrl);
    snprintf(line, sizeof(line), "V%s", TMC_PORT_VERSION_LABEL);
    CTextCentered(t, t->w / 2, y + 20, CC_TEXT, line);
    snprintf(line, sizeof(line), "BASED ON ESTEBANPDN %s%s", TMC_UPSTREAM_VERSION,
             TMC3DS_DEBUG_TOOLS ? "  - DEBUG BUILD" : "");
    CTextCentered(t, t->w / 2, y + 30, TMC3DS_DEBUG_TOOLS ? CC_WARN : CC_FAINT, line);

    CScrollBar(&v, top, sOptScroll, maxScroll, OPT_TOTAL_H);
    CScrollTargets(tl, firstTarget, top, bottom);
}

/* ---- COLOURS (OPTIONS -> COLOURS) ----
 * The grade page in the compact idiom: a header row (MODE and the way back),
 * the fields the current mode uses (CUSTOM all six; GBA saturation, shadows and
 * midtones; OFF and VIVID none, a line says so), and the PREVIEW strip. A field
 * is two lines: its name and value, then [-] a bar [+]. The buttons step by one
 * (holding repeats), the bar takes a tap or a drag anywhere along it; the
 * handler clamps at the module's limit. MODE opens a floating preset popup
 * instead of cycling in place; its four rows preview the preset as mini
 * swatches and a tap outside the box closes it without changing anything. The
 * page scrolls by dragging, like OPTIONS, when it is taller than the screen. */
enum {
    COL_ROW_H = CC_CELL_H + CC_GAP,
    COL_FIELD_H = 36, /* name and value, then the 20-line controls */
    COL_FIELD_ROW_H = COL_FIELD_H + CC_GAP,
    COL_CTRL_H = 20,
    COL_BTN_W = 30,
    COL_NOTE_H = 16,
    COL_PREVIEW_H = 30,
};

/* The fields shown in a mode: OFF keeps the raw colours and VIVID is a fixed
 * preset, so they have none; GBA takes saturation and the two zone lifts on
 * top of its fixed curve; CUSTOM uses all six. */
static int ColourFieldShown(unsigned mode, int setting) {
    if (mode == PORT_COLOUR_CUSTOM) return 1;
    if (mode == PORT_COLOUR_GBA)
        return setting == SS_SET_COLOUR_SATURATION || setting == SS_SET_COLOUR_SHADOWS ||
               setting == SS_SET_COLOUR_MIDTONES;
    return 0;
}

/* A field's limits, the same ones ColourStep clamps to. */
static void ColourFieldRange(int setting, int* lo, int* hi) {
    *lo = setting == SS_SET_COLOUR_GAMMA ? -20 : -50;
    *hi = setting == SS_SET_COLOUR_GAMMA ? 20 : 50;
}

static int ColourFieldValue(const PortColourGrade* g, int setting) {
    switch (setting) {
        case SS_SET_COLOUR_BRIGHTNESS: return g->brightness;
        case SS_SET_COLOUR_CONTRAST: return g->contrast;
        case SS_SET_COLOUR_SATURATION: return g->saturation;
        case SS_SET_COLOUR_GAMMA: return g->gamma;
        case SS_SET_COLOUR_SHADOWS: return g->shadows;
        case SS_SET_COLOUR_MIDTONES: return g->midtones;
        default: return 0;
    }
}
static float sColoursScroll;
/* Whether the MODE popup was open on the previous paint, so its swatch strip
 * is remade on every (re)open, not only when the grade changes. */
static int sColourPopupWasOpen;

/* The MODE popup's four preset rows, with a mini-swatch strip per row. The
 * swatches are cached on the grade epoch and the applied mode, and remade
 * whenever the popup opens. */
static void PaintColourModePopup(const SSurf* s, TargetList* tl, int32_t top, int32_t bottom) {
    static const unsigned kModeIds[4] = { PORT_COLOUR_OFF, PORT_COLOUR_GBA, PORT_COLOUR_VIVID,
                                          PORT_COLOUR_CUSTOM };
    static const uint16_t kSwatchColours[4] = { 0x1385, 0x18DC, 0x7FFF, 0x4B3E };
    static uint32_t swatch[4][4];
    static unsigned swatchEpoch, swatchMode;
    static int swatchValid;

    const unsigned epoch = Port_ColourGrade_Epoch();
    const unsigned mode = Port_ColourGrade_Current()->mode;
    if (!swatchValid || swatchEpoch != epoch || swatchMode != mode || !sColourPopupWasOpen) {
        const PortColourGrade current = *Port_ColourGrade_Current();
        for (int m = 0; m < 4; m++) {
            PortColourGrade g = current;
            g.mode = (uint8_t)kModeIds[m];
            for (int c = 0; c < 4; c++) {
                uint8_t rgb[3];
                Port_ColourGrade_ToRgb888(&g, kSwatchColours[c], rgb);
                swatch[m][c] = 0xFF000000u | ((uint32_t)rgb[2] << 16) | ((uint32_t)rgb[1] << 8) | rgb[0];
            }
        }
        swatchValid = 1;
        swatchEpoch = epoch;
        swatchMode = mode;
    }
    sColourPopupWasOpen = 1;

    /* Dim everything under the box: a flat mix of the panel colour toward
     * black, painted over the page rather than behind it. */
    FillRect(s, 0, top, s->w, bottom, MixColor(CC_BG, RGB(0, 0, 0), 160));

    int32_t pw = s->w * 13 / 20, ph = s->h * 7 / 12;
    if (pw > s->w - 16) pw = s->w - 16;
    if (ph > bottom - top - 8) ph = bottom - top - 8;
    const int32_t px = (s->w - pw) / 2;
    const int32_t py = top + (bottom - top - ph) / 2;
    const int32_t px1 = px + pw, py1 = py + ph;
    CBox(s, px, py, pw, ph, CC_CELL, CC_CELL_EDGE);

    /* Header band, then four preset rows and the footer hint. The X at the
     * band's right edge closes the popup without changing the mode. */
    const int32_t headerH = 20;
    FillRect(s, px + 2, py + 2, px1 - 2, py + headerH, CC_BG);
    CTextCentered(s, (px + px1) / 2, py + (headerH - kUiGlyphH) / 2 + 1, CC_ACCENT, "MODE");
    CButton(s, tl, px1 - 2 - 20, py + 2, 20, 16, "X", CC_ACCENT, SS_ACT_COLOUR_MODE_CLOSE, 0);

    const int32_t hintH = 16;
    const int32_t rowH = (py1 - py - headerH - hintH) / 4;
    const int32_t rowX0 = px + 6, rowX1 = px1 - 6;
    const int32_t swW = 12, swH = 14, swGap = 2;
    const int32_t swTotal = 4 * swW + 3 * swGap;
    int currentMode = Port_ColourGrade_Current()->mode;

    for (int m = 0; m < 4; m++) {
        const int32_t ry = py + headerH + m * rowH;
        const int selected = (int)kModeIds[m] == currentMode;
        const int32_t rh = rowH - 2;
        CBox(s, rowX0, ry, rowX1 - rowX0, rh, selected ? MixColor(CC_CELL, CC_GOOD, 24) : CC_CELL,
             selected ? CC_GOOD : CC_CELL_EDGE);
        CText(s, rowX0 + 6, ry + (rh - kUiGlyphH) / 2, selected ? CC_GOOD : CC_TEXT,
              Port_ColourModeName(kModeIds[m]));
        int32_t sx = rowX1 - 4 - swTotal;
        for (int c = 0; c < 4; c++) {
            FillRect(s, sx, ry + (rh - swH) / 2, sx + swW, ry + (rh - swH) / 2 + swH, swatch[m][c]);
            sx += swW + swGap;
        }
        AddTarget(tl, (float)rowX0, (float)ry, (float)rowX1, (float)(ry + rh), SS_ACT_COLOUR_MODE_SET,
                  (uint8_t)kModeIds[m]);
    }

    CTextCentered(s, (px + px1) / 2, py1 - hintH + (hintH - kUiGlyphH) / 2, CC_FAINT,
                  "CLOSE WITH X OR A TAP OUTSIDE");

    /* Added last: DispatchTap takes the first matching target, so a row wins
     * over the backdrop it sits on. */
    AddTarget(tl, 0, top, s->w, bottom, SS_ACT_COLOUR_MODE_CLOSE, 0);
}

static void Compact_PaintColours(const SSurf* s, TargetList* tl, int popupOpen) {
    const int32_t top = CcContentTop(), bottom = CcContentBottom(s->h);
    CBackdrop(s, 0, top, s->w, bottom);
    /* The PREVIEW strip stays at the bottom of the content; only what is above it scrolls. */
    const int32_t previewTop = bottom - COL_PREVIEW_H - CC_MARGIN;
    SSurf v = *s;
    v.px = s->px + (size_t)top * (size_t)s->stride;
    v.h = previewTop - top;
    const PortColourGrade* grade = Port_ColourGrade_Current();
    int fieldCount = 0;
    for (int setting = SS_SET_COLOUR_BRIGHTNESS; setting <= SS_SET_COLOUR_MIDTONES; setting++)
        fieldCount += ColourFieldShown(grade->mode, setting);
    /* top margin + title + the header row + the fields (or the note) + bottom margin */
    const int32_t totalH = 2 + OPT_TITLE_H + COL_ROW_H + (fieldCount ? fieldCount * COL_FIELD_ROW_H : COL_NOTE_H) +
                           CC_MARGIN;
    const float maxScroll = (float)(totalH - v.h) > 0.0f ? (float)(totalH - v.h) : 0.0f;
    CScrollUpdate(&sColoursScroll, maxScroll);
    SSurf body = v;
    body.w = v.w - (maxScroll > 0.0f ? CC_SB_GUTTER : 0);

    const int firstTarget = tl->n;
    int32_t y = 2 - (int32_t)sColoursScroll;
    const SSurf* t = &body;

    COptTitle(t, y, "COLOURS");
    y += OPT_TITLE_H;

    {
        int32_t x, w;
        char value[24];
        const int on = GetSettingState(SS_SET_COLOUR_MODE, value, sizeof(value));
        CColumn(t->w, 4, 0, 2, &x, &w);
        CCell(t, tl, x, y, w, CC_CELL_H, "MODE", value, on ? CC_GOOD : CC_DIM, SS_ACT_COLOUR_MODE_OPEN, 0);
        CColumn(t->w, 4, 2, 2, &x, &w);
        CCell(t, tl, x, y, w, CC_CELL_H, "BACK", "< OPTIONS", CC_TEXT, SS_ACT_SETTINGS_BACK, SS_SETTINGS_ROOT);
    }
    y += COL_ROW_H;

    static const struct {
        const char* name;
        int setting;
    } kFields[] = {
        { "BRIGHTNESS", SS_SET_COLOUR_BRIGHTNESS },
        { "CONTRAST", SS_SET_COLOUR_CONTRAST },
        { "SATURATION", SS_SET_COLOUR_SATURATION },
        { "GAMMA", SS_SET_COLOUR_GAMMA },
        { "SHADOWS", SS_SET_COLOUR_SHADOWS },
        { "MIDTONES", SS_SET_COLOUR_MIDTONES },
    };
    int shown = 0;
    for (int i = 0; i < 6; i++) {
        if (!ColourFieldShown(grade->mode, kFields[i].setting)) continue;
        shown++;
        int32_t x, w;
        char value[24];
        const uint32_t color = CompactSettingValue(kFields[i].setting, value, sizeof(value));
        CColumn(t->w, 1, 0, 1, &x, &w);
        CBox(t, x, y, w, COL_FIELD_H, CC_CELL, CC_TAB);
        CText(t, x + 4, y + 4, CC_DIM, kFields[i].name);
        CText(t, x + w - 4 - CTextWidth(value), y + 4, color, value);

        const int32_t cy = y + COL_FIELD_H - 3 - COL_CTRL_H;
        CButton(t, tl, x + 3, cy, COL_BTN_W, COL_CTRL_H, "-", CC_TEXT, SS_ACT_COLOUR_MINUS,
                (uint8_t)kFields[i].setting);
        CButton(t, tl, x + w - 3 - COL_BTN_W, cy, COL_BTN_W, COL_CTRL_H, "+", CC_TEXT, SS_ACT_COLOUR_PLUS,
                (uint8_t)kFields[i].setting);

        /* The bar: a track, its part from the low end to the value filled, a knob at the value. */
        int lo, hi;
        ColourFieldRange(kFields[i].setting, &lo, &hi);
        const int32_t bx0 = x + 3 + COL_BTN_W + 8, bx1 = x + w - 3 - COL_BTN_W - 8;
        const int32_t by = cy + COL_CTRL_H / 2;
        const int v = ColourFieldValue(grade, kFields[i].setting);
        const int32_t kx = bx0 + (int32_t)((int64_t)(v - lo) * (bx1 - 1 - bx0) / (hi - lo));
        const int32_t mid = bx0 + (bx1 - 1 - bx0) / 2;
        FillRect(t, bx0, by - 2, bx1, by + 2, CC_CELL_EDGE);
        FillRect(t, mid, by - 4, mid + 1, by + 4, CC_DIM); /* the neutral point */
        FillRect(t, kx < mid ? kx : mid, by - 2, kx < mid ? mid : kx + 1, by + 2, color);
        CBox(t, kx - 4, by - 7, 9, 14, CC_BTN, CC_BTN_EDGE);
        /* The bar's target spans the whole control height and the gaps beside the track. */
        AddTarget(tl, (float)(bx0 - 6), (float)cy, (float)(bx1 + 6), (float)(cy + COL_CTRL_H), SS_ACT_COLOUR_BAR,
                  (uint8_t)kFields[i].setting);
        y += COL_FIELD_ROW_H;
    }
    if (!shown) {
        CText(t, CC_MARGIN + 1, y + 4, CC_DIM,
              grade->mode == PORT_COLOUR_VIVID ? "VIVID IS A FIXED PRESET" : "THE GAME'S RAW COLOURS");
        y += COL_NOTE_H;
    }

    /* Eight fixed in-game colours, graded at paint time. */
    static const uint16_t kSwatches[8] = {
        0x1385, 0x1642, 0x0D41, 0x1150, 0x4B3E, 0x7FFF, 0x71C6, 0x18DC
    };
    const int32_t swH = 12, gap = 2;
    SSurf pv = *s;
    pv.px = s->px + (size_t)previewTop * (size_t)s->stride;
    pv.h = bottom - previewTop;
    t = &pv;
    FillRect(t, 0, 0, t->w, 1, CC_CELL_EDGE); /* where the scrolling part ends */
    y = 4;
    const int32_t inner = t->w - 2 * CC_MARGIN;
    int32_t bw = (inner - 7 * gap) / 8;
    if (bw < 1) bw = 1;
    CText(t, CC_MARGIN + 1, y, CC_DIM, "PREVIEW");
    const int32_t swY = y + 11;
    for (int i = 0; i < 8; i++) {
        uint8_t rgb[3];
        Port_ColourGrade_ToRgb888(grade, kSwatches[i], rgb);
        const uint32_t abgr =
            0xFF000000u | ((uint32_t)rgb[2] << 16) | ((uint32_t)rgb[1] << 8) | (uint32_t)rgb[0];
        const int32_t bx = CC_MARGIN + i * (bw + gap);
        FillRect(t, bx, swY, bx + bw, swY + swH, abgr);
    }

    CScrollBar(&v, top, sColoursScroll, maxScroll, totalH);
    CScrollTargets(tl, firstTarget, top, previewTop);

    if (popupOpen) {
        /* The popup is modal over the page: drop the page's targets and add
         * its own, then paint it over everything (the preview included). */
        tl->n = firstTarget;
        PaintColourModePopup(s, tl, top, bottom);
    } else {
        sColourPopupWasOpen = 0; /* the next open remakes the swatch strip */
    }
}

/* ---- toast: one line over the bottom of the content for ~2 s ---- */

static char sToast[96]; /* UTF-8: two bytes a Cyrillic letter */
static uint32_t sToastUntil;
static uint32_t sCompactTick; /* the tick of the frame being painted (PaintInto) */

static void Compact_Toast(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vsnprintf(sToast, sizeof(sToast), fmt, args);
    va_end(args);
    sToastUntil = sCompactTick + 40; /* paint ticks run at ~20 Hz */
}

static uint8_t sToastOnScreen;

#include "ftp_server_3ds.h"
#include "port_debug_actions.h"

/* A notice that holds the toast while it lasts: a build arriving over FTP (the DEBUG tab's
 * server, or the install-only one of a production build). */
static const char* Compact_StandingNotice(void) {
    return FtpServer_Notice();
}

static int Compact_ToastVisible(void) {
    return sToast[0] && (int32_t)(sToastUntil - sCompactTick) > 0;
}

/* Paint while it shows, and once more to take it away. */
/* The notice's line with how far it is: "RECEIVING NEW BUILD 42%", "INSTALLING NEW BUILD 80%",
 * "RESTARTING IN 7 S". `permille` is -1 when the total is not known (the client sent no ALLO):
 * no bar, no percentage. Painting runs every tick while the notice stands, so the changing
 * percent or second is redrawn without any extra trigger. */
static const char* Compact_NoticeLine(char* out, size_t cap, int* permille) {
    const char* notice = Compact_StandingNotice();
    *permille = -1;
    if (!notice) return NULL;
    unsigned long long done = 0, total = 0;
    const int phase = FtpServer_Progress(&done, &total);
    if (phase == 3 && total) {
        *permille = (int)(done * 1000 / total);
        snprintf(out, cap, "%s %u S", notice, (unsigned)((total - done + 999) / 1000));
    } else if (total) {
        *permille = (int)(done >= total ? 1000 : done * 1000 / total);
        snprintf(out, cap, "%s %d%%", notice, *permille / 10);
    } else {
        snprintf(out, cap, "%s...", notice);
    }
    return out;
}

static int Compact_ToastNeedsPaint(void) {
    return Compact_StandingNotice() || Compact_ToastVisible() || sToastOnScreen;
}

static void Compact_PaintToast(const SSurf* s) {
    char line[64];
    int permille;
    const char* notice = Compact_NoticeLine(line, sizeof(line), &permille);
    if (notice) Compact_Toast("%s", notice);
    sToastOnScreen = (uint8_t)Compact_ToastVisible();
    if (!sToastOnScreen) return;
    /* The window's band is five pixels: three more around the text. A progress bar adds a row. */
    const int32_t barH = permille >= 0 ? 6 : 0, barGap = barH ? 4 : 0;
    /* Wide enough for the longest line, so the box does not change size as it counts. */
    int32_t w = CTextWidth(notice ? "RECEIVING NEW BUILD 100%" : sToast), tw = CTextWidth(sToast);
    if (!notice || tw > w) w = tw;
    w += 2 * 8;
    int32_t h = kUiGlyphH + 2 * 8 + barGap + barH;
    int32_t x = (s->w - w) / 2, y = CcContentBottom(s->h) - h - 4;
    CWindow(s, x, y, w, h, CC_BAR, CC_BAR_DIM);
    CTextCentered(s, s->w / 2, y + 8, CC_BAR_TEXT, sToast);
    if (barH) {
        const int32_t bx = x + 8, by = y + 8 + kUiGlyphH + barGap, bw = w - 2 * 8;
        FillRect(s, bx, by, bx + bw, by + barH, CC_BAR_FAINT);
        FillRect(s, bx, by, bx + (int32_t)((int64_t)bw * permille / 1000), by + barH, CC_ACCENT);
    }
}

/* ---- STATES: save states (save_state_3ds.h), as in ../mzm and ../sm-3ds ----
 * A list of cards, newest first, three rows of two per page; a card opens its
 * detail: the screenshot, where and when, and LOAD / SAVE OVER / DELETE, each
 * needing a second tap. Taps run on the main thread, painting on the bottom
 * worker; the shared values below are single words. */

#include "save_state_3ds.h"

/* ---- busy notice: a window over everything while a save state job stops the game ---- */

static uint8_t sBusyOnScreen;

static const char* Compact_BusyText(void) {
    switch (SaveState_PendingJob()) {
        case SAVE_STATE_JOB_SAVE_NEW:
        case SAVE_STATE_JOB_OVERWRITE: return "SAVING STATE";
        case SAVE_STATE_JOB_LOAD: return "LOADING STATE";
        case SAVE_STATE_JOB_DELETE: return "DELETING STATE";
        default: return NULL;
    }
}

/* Paint while it shows, and once more to take it away. */
static int Compact_BusyNeedsPaint(void) {
    return Compact_BusyText() != NULL || sBusyOnScreen;
}

/* ---- install-only FTP (production builds with dev-ftp.txt, ftp_server_3ds.h) ----
 * A bar over the bottom of every tab: what is serving, its address, and CANCEL, which stops it
 * until the game is opened again. Taps under the bar go nowhere but CANCEL. */

enum { DEVFTP_BAR_H = 36 };
static uint8_t sDevFtpOnScreen;
static char sDevFtpAddress[48];

static int Compact_DevFtpNeedsPaint(void) {
    if (!FtpServer_InstallOnly()) return sDevFtpOnScreen;
    char address[48];
    FtpServer_Address(address, sizeof(address));
    return !sDevFtpOnScreen || strcmp(address, sDevFtpAddress) != 0;
}

static void Compact_PaintDevFtp(const SSurf* s, TargetList* tl) {
    sDevFtpOnScreen = (uint8_t)FtpServer_InstallOnly();
    if (!sDevFtpOnScreen) return;
    FtpServer_Address(sDevFtpAddress, sizeof(sDevFtpAddress));
    const int32_t y = CcContentBottom(s->h) - DEVFTP_BAR_H;
    int kept = 0;
    for (int i = 0; i < tl->n; ++i)
        if (tl->t[i].y1 <= y) tl->t[kept++] = tl->t[i];
    tl->n = kept;
    CWindow(s, 2, y, s->w - 4, DEVFTP_BAR_H - 2, CC_BAR, CC_BAR_DIM);
    CText(s, 12, y + 7, CC_WARN, "FTP - INSTALL ONLY");
    CText(s, 12, y + 19, CC_BAR_TEXT, sDevFtpAddress);
    CButton(s, tl, s->w - 12 - 72, y + 7, 72, 20, "CANCEL", CC_TEXT, SS_ACT_DEVFTP_CANCEL, 0);
}

/* Last in the paint: it takes every tap (the target list is emptied) and draws over the panel. */
static void Compact_PaintBusy(const SSurf* s, TargetList* tl) {
    const char* text = Compact_BusyText();
    sBusyOnScreen = (uint8_t)(text != NULL);
    if (!text) return;
    tl->n = 0;
    const int32_t w = 156, h = 56;
    const int32_t x = (s->w - w) / 2, y = (s->h - h) / 2;
    FillRect(s, x - 2, y - 2, x + w + 2, y + h + 2, CC_BG);
    CWindow(s, x, y, w, h, CC_BAR, CC_BAR_DIM);
    CTextCentered(s, s->w / 2, y + 14, CC_BAR_TEXT, text);
    CTextCentered(s, s->w / 2, y + 30, CC_BAR_DIM, "PLEASE WAIT");
    /* A row of dots that fills and empties, so a frozen screen can be told from a slow one. */
    const int lit = (int)((sCompactTick / 2u) % 6u);
    for (int i = 0; i < 5; ++i) {
        const int32_t dx = s->w / 2 - 20 + i * 10;
        FillRect(s, dx, y + 43, dx + 4, y + 47, i < lit ? CC_BAR_TEXT : CC_BAR_FAINT);
    }
}

enum {
    STATES_CMD_NEW = 1,
    STATES_CMD_BACK,
    STATES_CMD_LOAD,
    STATES_CMD_OVER,
    STATES_CMD_DELETE,
    STATES_CMD_CARD0 = 16, /* + the card's place in the list */
    STATES_MAX_CARDS = 200,
    STATES_CACHE = 10,     /* pictures kept: what is on screen, and a little more */
    STATES_CARD_THUMB_W = 80,
    STATES_CARD_THUMB_H = 48,
    STATES_ARM_TICKS = 60, /* ~3 s at the ~20 Hz paint rate */
};

static float sStatesScroll;
static volatile uint32_t sStatesOpenId;   /* 0 = the list */
static volatile int sStatesArmed;         /* the command waiting for its second tap */
static volatile uint32_t sStatesArmedAt;
static int sStatesShownCount; /* cards in the list at the last paint: it grows while it is read */
static uint32_t sStatesShownAt;
static uint32_t sStatesToastGen;
static uint8_t sStatesScanAsked;

/* Screenshots: the open state's at full size (bottom worker only), the page's cards scaled
 * down. A card's place is the bottom worker's while EMPTY, SHOWN or NONE; it asks with WANTED,
 * and the save states' reading thread takes it (READING) and gives it back as READY. */
static uint16_t sStatesBig[SAVE_STATE_THUMB_W * SAVE_STATE_THUMB_H];
static uint32_t sStatesBigId;
static uint8_t sStatesBigOk;
static struct {
    uint32_t id;
    uint32_t used; /* the paint it was last drawn in */
    volatile uint32_t state;
    uint16_t px[STATES_CARD_THUMB_W * STATES_CARD_THUMB_H];
} sStatesCards[STATES_CACHE];
enum { CARD_EMPTY, CARD_WANTED, CARD_READING, CARD_READY, CARD_SHOWN, CARD_NONE };
static uint32_t sStatesCardClock;

static uint32_t Rgb565ToColor(uint16_t v) {
    const uint32_t r = (v >> 11) & 31u, g = (v >> 5) & 63u, b = v & 31u;
    return RGB((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2));
}

static void BlitRgb565(const SSurf* s, int32_t x, int32_t y, const uint16_t* px, int w, int h) {
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) FillRect(s, x + i, y + j, x + i + 1, y + j + 1, Rgb565ToColor(px[j * w + i]));
}

/* After a save or a delete: an overwrite replaces a picture under the same id. A place the
 * reading thread has is left: it read it after the job (it waits while one runs). */
static void Compact_StatesInvalidateThumbs(void) {
    sStatesBigId = 0;
    for (int i = 0; i < STATES_CACHE; ++i)
        if (sStatesCards[i].state >= CARD_READY) sStatesCards[i].state = CARD_EMPTY;
}

/* The reading thread: one wanted picture. */
static bool Compact_StatesReadCard(void) {
    static uint16_t big[SAVE_STATE_THUMB_W * SAVE_STATE_THUMB_H];
    for (int i = 0; i < STATES_CACHE; ++i) {
        uint32_t expected = CARD_WANTED;
        if (!__atomic_compare_exchange_n(&sStatesCards[i].state, &expected, CARD_READING, false, __ATOMIC_ACQ_REL,
                                         __ATOMIC_ACQUIRE))
            continue;
        const bool ok = SaveState_ReadThumb(sStatesCards[i].id, big);
        for (int y = 0; ok && y < STATES_CARD_THUMB_H; ++y)
            for (int x = 0; x < STATES_CARD_THUMB_W; ++x)
                sStatesCards[i].px[y * STATES_CARD_THUMB_W + x] =
                    big[(y * SAVE_STATE_THUMB_H / STATES_CARD_THUMB_H) * SAVE_STATE_THUMB_W +
                        x * SAVE_STATE_THUMB_W / STATES_CARD_THUMB_W];
        __atomic_store_n(&sStatesCards[i].state, ok ? CARD_READY : CARD_NONE, __ATOMIC_RELEASE);
        return true;
    }
    return false;
}

/* The picture, or NULL while it is not here; then it is asked for. */
static const uint16_t* Compact_StatesCardThumb(uint32_t id) {
    int slot = -1;
    for (int i = 0; i < STATES_CACHE; ++i) {
        const uint32_t state = __atomic_load_n(&sStatesCards[i].state, __ATOMIC_ACQUIRE);
        if (state != CARD_EMPTY && sStatesCards[i].id == id) {
            sStatesCards[i].used = sStatesCardClock;
            if (state == CARD_READY) sStatesCards[i].state = CARD_SHOWN;
            return state == CARD_READY || state == CARD_SHOWN ? sStatesCards[i].px : NULL;
        }
        if (state == CARD_READING || sStatesCards[i].used == sStatesCardClock) continue;
        if (slot < 0 || sStatesCards[i].used < sStatesCards[slot].used) slot = i;
    }
    if (slot < 0) return NULL;
    uint32_t wanted = CARD_WANTED; /* scrolled past before it was read */
    if (!__atomic_compare_exchange_n(&sStatesCards[slot].state, &wanted, CARD_EMPTY, false, __ATOMIC_ACQ_REL,
                                     __ATOMIC_ACQUIRE) &&
        wanted == CARD_READING)
        return NULL; /* taken this very moment: the next paint asks again */
    sStatesCards[slot].id = id;
    sStatesCards[slot].used = sStatesCardClock;
    __atomic_store_n(&sStatesCards[slot].state, CARD_WANTED, __ATOMIC_RELEASE);
    return NULL;
}

/* A picture that came after the last paint. */
static bool Compact_StatesCardReady(void) {
    for (int i = 0; i < STATES_CACHE; ++i)
        if (sStatesCards[i].state == CARD_READY && sStatesCards[i].used == sStatesCardClock) return true;
    return false;
}

/* The list grew. Past the first page only the count and the scroll bar change: twice a second is
 * enough, and a tap on a card waits for a picture that stands still. */
static bool Compact_StatesGrew(void) {
    if (sStatesOpenId || SaveState_Count() == sStatesShownCount) return false;
    return sStatesShownCount < 6 || (int32_t)(sCompactTick - sStatesShownAt) >= 10;
}

/* A save, load or delete is waiting or running (reading the list stops nothing). */
static bool Compact_StatesJob(void) {
    const SaveStateJob job = SaveState_PendingJob();
    return job != SAVE_STATE_JOB_NONE && job != SAVE_STATE_JOB_SCAN;
}

/* For the tap thread: whether the list (not a state's detail) is up, and whether an argument is a card. */
static int Compact_StatesListShown(void) { return sStatesOpenId == 0; }
static int Compact_StatesIsCard(uint8_t arg) { return arg >= STATES_CMD_CARD0; }

static void Compact_StatesWhen(uint32_t savedAt, char* out, size_t cap) {
    const time_t t = (time_t)savedAt;
    const struct tm* tm = savedAt ? gmtime(&t) : NULL;
    if (tm) snprintf(out, cap, "%02d/%02d %02d:%02d", tm->tm_mday, tm->tm_mon + 1, tm->tm_hour, tm->tm_min);
    else snprintf(out, cap, "--");
}

static const char* Compact_StatesArea(unsigned area, char* buf, size_t cap) {
    const char* name = SaveState_AreaName(area);
    if (!name) {
        snprintf(buf, cap, "%s %02X", Port_Text_Tr("AREA"), area);
        return buf;
    }
    return name;
}

static bool Compact_StatesArmed(int cmd) {
    return sStatesArmed == cmd && (int32_t)(sCompactTick - sStatesArmedAt) < STATES_ARM_TICKS;
}

static void Compact_PaintStatesList(const SSurf* s, TargetList* tl) {
    const int32_t top = CcContentTop() + 2, bottom = CcContentBottom(s->h) - CC_MARGIN;
    int count = SaveState_Count();
    sStatesShownCount = count;
    sStatesShownAt = sCompactTick;
    if (count > STATES_MAX_CARDS) count = STATES_MAX_CARDS;

    const bool canSave = SaveState_CanSave() && !Compact_StatesJob();
    CButton(s, tl, CC_MARGIN, top, 96, 20, "+ NEW STATE", canSave ? CC_ACCENT : CC_FAINT, SS_ACT_STATES,
            STATES_CMD_NEW);
    char line[40];
    snprintf(line, sizeof(line), "%d %s", count, Port_Text_Tr(count == 1 ? "STATE" : "STATES"));
    CText(s, CC_MARGIN + 104, top + 7, CC_DIM, line);

    if (count == 0 && SaveState_Busy()) { /* still reading the list */
        CTextCentered(s, s->w / 2, (top + bottom) / 2 - 2, CC_DIM, "PLEASE WAIT");
        return;
    }
    if (count == 0) {
        CTextCentered(s, s->w / 2, (top + bottom) / 2 - 8, CC_DIM, "NO SAVE STATES YET");
        CTextCentered(s, s->w / 2, (top + bottom) / 2 + 4, CC_FAINT,
                      SaveState_CanSave() ? "+ NEW STATE SAVES ONE" : "LOAD A GAME TO SAVE ONE");
        return;
    }
    /* The cards scroll in a view of their own below the header; three rows fit at rest. */
    const int32_t gridTop = top + 24;
    const int32_t viewH = CcContentBottom(s->h) - gridTop;
    const int32_t cardH = (bottom - gridTop - 2 * CC_GAP) / 3;
    const int rows = (count + 1) / 2;
    const int32_t totalH = rows * (cardH + CC_GAP) - CC_GAP + 2 * CC_MARGIN;
    SSurf v = *s;
    v.px = s->px + (size_t)gridTop * (size_t)s->stride;
    v.h = viewH;
    const float maxScroll = (float)(totalH - viewH) > 0.0f ? (float)(totalH - viewH) : 0.0f;
    CScrollUpdate(&sStatesScroll, maxScroll);
    SSurf body = v;
    body.w = v.w - (maxScroll > 0.0f ? CC_SB_GUTTER : 0);

    ++sStatesCardClock;
    const int firstTarget = tl->n;
    for (int k = 0; k < count; ++k) {
        const int32_t y = CC_MARGIN - (int32_t)sStatesScroll + (k / 2) * (cardH + CC_GAP);
        if (y + cardH <= 0 || y >= viewH) continue; /* off the view: nothing drawn, nothing read */
        SaveStateInfo info;
        if (!SaveState_InfoAt(k, &info)) break;
        int32_t x, w;
        CColumn(body.w, 2, k % 2, 1, &x, &w);
        sCcSeed = 0x9E3779B9u * (uint32_t)(k + 1);
        CBox(&body, x, y, w, cardH, CC_CELL, CC_CELL_EDGE);
        const int32_t ty = y + (cardH - STATES_CARD_THUMB_H) / 2;
        const uint16_t* thumb = info.hasThumb ? Compact_StatesCardThumb(info.id) : NULL;
        if (thumb) BlitRgb565(&body, x + 3, ty, thumb, STATES_CARD_THUMB_W, STATES_CARD_THUMB_H);
        else FillRect(&body, x + 3, ty, x + 3 + STATES_CARD_THUMB_W, ty + STATES_CARD_THUMB_H, CC_BG);
        const int32_t tx = x + STATES_CARD_THUMB_W + 7;
        char when[16], area[16], buf[24];
        Compact_StatesWhen(info.savedAt, when, sizeof(when));
        snprintf(buf, sizeof(buf), "#%d", k + 1);
        CText(&body, tx, y + 5, CC_ACCENT, buf);
        snprintf(area, sizeof(area), "%.11s", Compact_StatesArea(info.area, buf, sizeof(buf)));
        CText(&body, tx, y + 16, info.compatible ? CC_TEXT : CC_BAD, area);
        snprintf(buf, sizeof(buf), "HP %u/%u", info.health / 8u, info.maxHealth / 8u);
        CText(&body, tx, y + 27, CC_DIM, buf);
        CText(&body, tx, y + 38, CC_FAINT, when + 6); /* the time; the date is in the detail */
        AddTarget(tl, (float)x, (float)y, (float)(x + w), (float)(y + cardH), SS_ACT_STATES,
                  (uint8_t)(STATES_CMD_CARD0 + k));
    }
    SaveState_ReadInBackground(Compact_StatesReadCard);
    CScrollBar(&v, gridTop, sStatesScroll, maxScroll, totalH);
    CScrollTargets(tl, firstTarget, gridTop, CcContentBottom(s->h));
}

static void Compact_PaintStatesDetail(const SSurf* s, TargetList* tl, uint32_t id) {
    SaveStateInfo info;
    int number = 0;
    for (int i = 0; i < SaveState_Count(); ++i) {
        if (SaveState_InfoAt(i, &info) && info.id == id) {
            number = i + 1;
            break;
        }
    }
    if (!number) { /* deleted meanwhile */
        sStatesOpenId = 0;
        Compact_PaintStatesList(s, tl);
        return;
    }
    const int32_t top = CcContentTop() + 2;
    if (sStatesBigId != id) {
        sStatesBigOk = info.hasThumb && SaveState_ReadThumb(id, sStatesBig);
        sStatesBigId = id;
    }
    CBox(s, CC_MARGIN, top, SAVE_STATE_THUMB_W + 2, SAVE_STATE_THUMB_H + 2, CC_CELL, CC_CELL_EDGE);
    if (sStatesBigOk) BlitRgb565(s, CC_MARGIN + 1, top + 1, sStatesBig, SAVE_STATE_THUMB_W, SAVE_STATE_THUMB_H);
    else CTextCentered(s, CC_MARGIN + 1 + SAVE_STATE_THUMB_W / 2, top + 56, CC_FAINT, "NO PICTURE");

    const int32_t tx = CC_MARGIN + SAVE_STATE_THUMB_W + 8;
    int32_t ty = top + 2;
    char buf[40], area[24];
    snprintf(buf, sizeof(buf), "%s %d", Port_Text_Tr("STATE"), number);
    CText(s, tx, ty, CC_ACCENT, buf);
    ty += 13;
    const char* name = Compact_StatesArea(info.area, area, sizeof(area));
    snprintf(buf, sizeof(buf), "%.17s", name);
    CText(s, tx, ty, CC_TEXT, buf);
    if (strlen(name) > 17) {
        ty += 10;
        snprintf(buf, sizeof(buf), "%.17s", name + 17);
        CText(s, tx, ty, CC_TEXT, buf);
    }
    ty += 11;
    snprintf(buf, sizeof(buf), "%s %02X", Port_Text_Tr("ROOM"), info.room);
    CText(s, tx, ty, CC_DIM, buf);
    ty += 11;
    snprintf(buf, sizeof(buf), "HP %u/%u  R %u", info.health / 8u, info.maxHealth / 8u, info.rupees);
    CText(s, tx, ty, CC_DIM, buf);
    ty += 11;
    Compact_StatesWhen(info.savedAt, buf, sizeof(buf));
    CText(s, tx, ty, CC_DIM, buf);
    ty += 11;
    snprintf(buf, sizeof(buf), "%.17s", info.build);
    CText(s, tx, ty, CC_FAINT, buf);
    ty += 13;
    if (!info.compatible) {
        CText(s, tx, ty, CC_BAD, "ANOTHER BUILD:");
        CText(s, tx, ty + 10, CC_BAD, "CANNOT LOAD");
    }

    const int32_t by = top + SAVE_STATE_THUMB_H + 8;
    static const char* const kLabels[4] = { "LOAD", "SAVE OVER", "DELETE", "BACK" };
    static const uint8_t kCmds[4] = { STATES_CMD_LOAD, STATES_CMD_OVER, STATES_CMD_DELETE, STATES_CMD_BACK };
    const bool busy = SaveState_Busy();
    for (int i = 0; i < 4; ++i) {
        int32_t x, w;
        CColumn(s->w, 4, i, 1, &x, &w);
        bool enabled = !busy;
        if (kCmds[i] == STATES_CMD_LOAD) enabled = enabled && info.compatible;
        if (kCmds[i] == STATES_CMD_OVER) enabled = enabled && SaveState_CanSave();
        if (kCmds[i] == STATES_CMD_BACK) enabled = true;
        const bool armed = Compact_StatesArmed(kCmds[i]);
        CButton(s, tl, x, by, w, 24, armed ? "SURE?" : kLabels[i], armed ? CC_WARN : (enabled ? CC_TEXT : CC_FAINT),
                SS_ACT_STATES, kCmds[i]);
    }
    CText(s, CC_MARGIN + 1, by + 32, CC_FAINT, "TAP TWICE TO CONFIRM");
}

static void Compact_PaintStates(const SSurf* s, TargetList* tl) {
    CBackdrop(s, 0, CcContentTop(), s->w, CcContentBottom(s->h));
    if (!sStatesScanAsked && SaveState_Request(SAVE_STATE_JOB_SCAN, 0)) sStatesScanAsked = 1;
    /* The result of a save, load or delete, once. */
    const uint32_t gen = SaveState_Generation();
    if (gen != sStatesToastGen) {
        sStatesToastGen = gen;
        char message[48];
        SaveState_LastResult(message, sizeof(message), NULL);
        if (strcmp(message, "STATES READ")) {
            Compact_Toast("%s", message);
            Compact_StatesInvalidateThumbs();
        }
    }
    if (Compact_StatesJob()) Compact_Toast("PLEASE WAIT");
    const uint32_t id = sStatesOpenId;
    if (id) Compact_PaintStatesDetail(s, tl, id);
    else Compact_PaintStatesList(s, tl);
}

/* Repaint while a job runs, a result is due or a picture is still to read. */
static int Compact_StatesNeedsPaint(void) {
    return Compact_StatesJob() || SaveState_Generation() != sStatesToastGen || Compact_StatesCardReady() ||
           Compact_StatesGrew() ||
           (sStatesArmed && (int32_t)(sCompactTick - sStatesArmedAt) < STATES_ARM_TICKS + 2);
}

/* SS_ACT_STATES taps (main thread). */
static void Compact_StatesCommand(int cmd) {
    const uint32_t id = sStatesOpenId;
    if (cmd >= STATES_CMD_CARD0 && cmd < STATES_CMD_CARD0 + STATES_MAX_CARDS) {
        SaveStateInfo info;
        if (SaveState_InfoAt(cmd - STATES_CMD_CARD0, &info)) sStatesOpenId = info.id;
        sStatesArmed = 0;
        return;
    }
    switch (cmd) {
        case STATES_CMD_NEW:
            if (!SaveState_CanSave()) Compact_Toast("LOAD A GAME FIRST");
            else if (SaveState_Request(SAVE_STATE_JOB_SAVE_NEW, 0)) sStatesScroll = 0.0f;
            return;
        case STATES_CMD_BACK:
            sStatesOpenId = 0;
            sStatesArmed = 0;
            return;
        default: break;
    }
    /* LOAD, SAVE OVER, DELETE: the first tap arms, the second does it. */
    if (!Compact_StatesArmed(cmd)) {
        sStatesArmed = cmd;
        sStatesArmedAt = sCompactTick;
        return;
    }
    sStatesArmed = 0;
    if (cmd == STATES_CMD_LOAD) SaveState_Request(SAVE_STATE_JOB_LOAD, id);
    else if (cmd == STATES_CMD_OVER) SaveState_Request(SAVE_STATE_JOB_OVERWRITE, id);
    else if (cmd == STATES_CMD_DELETE && SaveState_Request(SAVE_STATE_JOB_DELETE, id)) sStatesOpenId = 0;
}

/* ---- MAP / ITEMS / QUEST without a game ---- */

static void Compact_PaintNoGame(const SSurf* s) {
    const int32_t top = CcContentTop(), bottom = CcContentBottom(s->h);
    CBackdrop(s, 0, top, s->w, bottom);
    const int32_t y = (top + bottom) / 2 - kUiGlyphH;
    CTextCentered(s, s->w / 2, y, CC_TEXT, "AVAILABLE ONCE A GAME IS LOADED");
    CTextCentered(s, s->w / 2, y + kUiGlyphH + 6, CC_DIM, "OPTIONS AND DEBUG WORK NOW");
    CTextCentered(s, s->w / 2, bottom - 26, CC_TEXT, kCreditLine);
    CTextCentered(s, s->w / 2, bottom - 15, CC_DIM, kCreditUrl);
}

/* ---- the GBA save import, while the top screen's file select asks (vc_save_screen_3ds.c) ---- */

#include "vc_save_screen_3ds.h"

static uint32_t sVcPainted;
static int Compact_VcImportNeedsPaint(void) { return sVcPainted != VcSaveScreen_View()->generation; }

/* A save's hearts as the HUD draws them, ten to a row; the last at `right`. */
CC_COLD static void CHearts(const SSurf* s, int32_t right, int32_t cy, int health, int maxHealth) {
    int count = maxHealth / 8;
    if (count > 20) count = 20;
    if (count < 1) return;
    const SecondScreenThemeSprite* edge = Port_SecondScreenTheme_Get(SST_HEART_EDGE);
    const int cols = count < 10 ? count : 10, rows = (count + 9) / 10;
    const int quarters = health == 1 ? 1 : health / 2, full = quarters / 4, frac = quarters & 3;
    const int32_t x = right - cols * 8, y = cy - rows * 4;
    for (int i = 0; i < count; i++) {
        const int state = i < full ? SST_HEART_FULL : i == full && frac ? SST_HEART_Q1 + (frac - 1) : SST_HEART_EMPTY;
        const SecondScreenThemeSprite* heart = Port_SecondScreenTheme_Get(state);
        if (edge && i % 10 == 0) BlitSprite(s, edge, x - 8, y + (i / 10) * 8, 1);
        if (heart) BlitSprite(s, heart, x + (i % 10) * 8, y + (i / 10) * 8, 1);
    }
}

/* A or B as the console has it, with what it does; `text` has the letter before it ("A: COPY"). */
CC_COLD static void CAnswer(const SSurf* s, TargetList* tl, int32_t x, int32_t y, int32_t w, int button, const char* text) {
    const int32_t h = 26;
    const char* label = strstr(Port_Text_Tr(text), ": ");
    label = label ? label + 2 : text;
    CBox(s, x, y, w, h, CC_BTN, CC_BTN_EDGE);
    const int32_t left = x + (w - 20 - CTextWidth(label)) / 2;
    CButtonBadge(s, left + 7, y + h / 2, button);
    CText(s, left + 20, y + h / 2 - 3, CC_TEXT, label);
    AddTarget(tl, (float)x, (float)y, (float)(x + w), (float)(y + h), SS_ACT_VC_IMPORT, button ? VC_TAP_B : VC_TAP_A);
}

CC_COLD static void Compact_PaintVcImport(const SSurf* s, TargetList* tl) {
    const VcScreenView* view = VcSaveScreen_View();
    sVcPainted = view->generation;
    const int step = view->step;
    const int32_t top = CcContentTop(), bottom = CcContentBottom(s->h), mid = s->w / 2;
    CBackdrop(s, 0, top, s->w, bottom);

    static const struct {
        const char *title, *line, *a, *b;
    } kSteps[] = {
        [VC_SCREEN_ASK] = { "GAME BOY ADVANCE SAVES FOUND", "THE GBA GAME KEEPS ITS OWN.", "A: COPY", "B: SKIP" },
        [VC_SCREEN_PICK] = { "GAME BOY ADVANCE SAVES FOUND", "WHICH ONE DO YOU WANT TO COPY HERE?", "A: CHOOSE", "B: SKIP" },
        [VC_SCREEN_SLOT] = { "IMPORT GBA SAVE", "COPY IT TO WHICH SLOT?", "A: COPY", "B: BACK" },
        [VC_SCREEN_REPLACE] = { "REPLACE THIS SAVE?", "A COPY OF YOUR SAVES IS KEPT FIRST.", "A: REPLACE", "B: BACK" },
        [VC_SCREEN_DONE] = { "SAVE COPIED", NULL, "A: CONTINUE", NULL },
        [VC_SCREEN_FAILED] = { "COPY FAILED", NULL, "A: CONTINUE", NULL },
        [VC_SCREEN_NONE] = { "NO SAVE TO COPY", NULL, "A: CONTINUE", NULL },
    };
    if (step == VC_SCREEN_OFF || step >= (int)(sizeof(kSteps) / sizeof(kSteps[0]))) return;
    const bool files = step != VC_SCREEN_ASK && step != VC_SCREEN_NONE;
    const int32_t rowH = 30, pitch = 34, rowW = 268;
    int32_t y = (top + bottom) / 2 - (files ? 84 : 36);
    CTextCentered(s, mid, y, CC_ACCENT, kSteps[step].title);
    if (kSteps[step].line) CTextCentered(s, mid, y + 14, CC_TEXT, kSteps[step].line);
    y += 30;
    for (int i = 0; files && i < 3; i++, y += pitch) {
        const int32_t x = mid - rowW / 2;
        const int lit = i == view->row;
        CSlot(s, x, y, rowW, rowH, lit ? CC_ACCENT : CC_CELL_EDGE, lit);
        const char number[2] = { (char)('1' + i), 0 };
        CText(s, x + 12, y + rowH / 2 - 3, lit ? CC_ACCENT : CC_DIM, number);
        if (view->files[i].used) {
            CText(s, x + 30, y + rowH / 2 - 3, CC_TEXT, view->files[i].name);
            CHearts(s, x + rowW - 12, y + rowH / 2, view->files[i].health, view->files[i].maxHealth);
        } else {
            CText(s, x + 30, y + rowH / 2 - 3, CC_DIM, "EMPTY");
        }
        if (step == VC_SCREEN_PICK || step == VC_SCREEN_SLOT)
            AddTarget(tl, (float)x, (float)y, (float)(x + rowW), (float)(y + rowH), SS_ACT_VC_IMPORT, (uint8_t)(VC_TAP_ROW0 + i));
    }
    y += 4;
    if (kSteps[step].b) {
        CAnswer(s, tl, mid - 134, y, 130, 0, kSteps[step].a);
        CAnswer(s, tl, mid + 4, y, 130, 1, kSteps[step].b);
    } else {
        CAnswer(s, tl, mid - 65, y, 130, 0, kSteps[step].a);
    }
}

/* ---- DEBUG (debug-tools builds) ---- */

#if TMC3DS_DEBUG_TOOLS
#include "debug_log_3ds.h"
#include "debug_perf_3ds.h"
#include "debug_switches_3ds.h"
#include "port_ppu_gpu_3ds.h"
#include "ftp_server_3ds.h"
#include "port_debug_actions.h"

enum { DBG_PAGE_MAIN, DBG_PAGE_SWITCHES };
static int sDebugPage;

/* SS_ACT_DEBUG arguments. */
enum {
    DBG_CMD_PAGE_MAIN = 1,
    DBG_CMD_PAGE_SWITCHES,
    DBG_CMD_LOG_RUN,
    DBG_CMD_LOG_MODE,
    DBG_CMD_LOG_MARK,
    DBG_CMD_PERF_RUN,
    DBG_CMD_GPU_CHECK,
    DBG_CMD_FTP_RUN,
    DBG_CMD_GOD_MODE, /* the sidebar's heart button (Compact_PaintSidebar) */
    DBG_CMD_INFINITE, /* the sidebar's wallet button beside it */
    DBG_CMD_SWITCH0 = 32, /* + DEBUG_SW_* */
};

/* A cell for something that runs (mzm, sm-3ds): the square button on its right
 * starts it (green triangle) or stops it (red square); the rest of the cell
 * changes its option, or does nothing when `optionCmd` is 0. */
static void CRunCell(const SSurf* s, TargetList* tl, int32_t x, int32_t y, int32_t w, const char* name,
                     const char* value, uint32_t valueColor, int running, uint8_t runCmd, uint8_t optionCmd) {
    const int32_t bw = 18;
    CBox(s, x, y, w, CC_CELL_H, CC_CELL, CC_CELL_EDGE);
    CText(s, x + 4, y + 4, CC_DIM, name);
    CText(s, x + 4, y + 14, valueColor, value);
    int32_t bx = x + w - bw - 2, by = y + 2, bh = CC_CELL_H - 4;
    CBox(s, bx, by, bw, bh, running ? CC_BAR : CC_BTN, running ? sCc->barBad : CC_BTN_EDGE);
    int32_t cx = bx + bw / 2, cy = by + bh / 2;
    if (running) {
        FillRect(s, cx - 3, cy - 3, cx + 4, cy + 4, sCc->barBad);
    } else {
        for (int i = 0; i < 7; i++) FillRect(s, cx - 3 + i, cy - 3 + i / 2, cx - 2 + i, cy + 4 - i / 2, CC_GOOD);
    }
    AddTarget(tl, (float)bx, (float)y, (float)(x + w), (float)(y + CC_CELL_H), SS_ACT_DEBUG, runCmd);
    if (optionCmd) AddTarget(tl, (float)x, (float)y, (float)bx, (float)(y + CC_CELL_H), SS_ACT_DEBUG, optionCmd);
}

static void CSectionTitle(const SSurf* s, int32_t y, const char* title) {
    CText(s, CC_MARGIN + 1, y, CC_FAINT, title);
}

static void Compact_PaintDebugMain(const SSurf* s, TargetList* tl, const SecondScreenSnapshot* snap, uint32_t tick,
                                   uint32_t dumpFlashUntil, uint32_t loadStateFlashUntil, int loadStateResult) {
    char v[8][24];
    double now = Port_PPU_3DS_CurrentFps(), avg = Port_PPU_3DS_AverageFps();
    snprintf(v[0], sizeof(v[0]), "%s", Platform3DS_IsNew3DS() ? "NEW 3DS" : "OLD 3DS");
    snprintf(v[1], sizeof(v[1]), "%.1f", now);
    snprintf(v[2], sizeof(v[2]), "%.1f", avg);
    snprintf(v[3], sizeof(v[3]), "%u%%", Platform3DS_Core1TimeLimit());
    snprintf(v[4], sizeof(v[4]), "%s", Port_Config_WidescreenEnabled() ? "WIDE" : "NATIVE");
    snprintf(v[5], sizeof(v[5]), "%02X / %02X", snap->area, snap->room);
    snprintf(v[6], sizeof(v[6]), "%d,%d", (int)snap->playerX, (int)snap->playerY);
    static const char* const kNames[7] = { "CONSOLE", "FPS NOW", "FPS AVG", "CORE 1", "VIEW", "AREA/ROOM",
                                           "LINK X,Y" };
    for (int i = 0; i < 7; i++) {
        int32_t x, w;
        CColumn(s->w, 4, i % 4, 1, &x, &w);
        uint32_t color = CC_TEXT;
        if (i == 1 || i == 2) {
            double f = i == 1 ? now : avg;
            color = f >= 59.0 ? CC_GOOD : (f >= 50.0 ? CC_WARN : CC_BAD);
        }
        CCell(s, tl, x, CRowY(i / 4), w, CC_CELL_H, kNames[i], v[i], color, 0, 0);
    }
    {
        int32_t x, w;
        CColumn(s->w, 4, 3, 1, &x, &w);
        CCell(s, tl, x, CRowY(1), w, CC_CELL_H, "SWITCHES", "PERF >", CC_ACCENT, SS_ACT_DEBUG,
              DBG_CMD_PAGE_SWITCHES);
    }

    int32_t y = CRowY(2) + 2;
    CSectionTitle(s, y, "RECORD");
    y += 10;
    char value[24];
    int32_t x, w;
    /* SD log: side button runs it, the rest switches BUFFERED / DIRECT. */
    if (DebugLog_Running()) snprintf(value, sizeof(value), "%04d %s", DebugLog_FileNumber(), DebugLog_Direct() ? "DIR" : "BUF");
    else snprintf(value, sizeof(value), "%s", DebugLog_Direct() ? "DIRECT" : "BUFFERED");
    CColumn(s->w, 4, 0, 2, &x, &w);
    CRunCell(s, tl, x, y, w, "SD LOG", value, DebugLog_Running() ? CC_GOOD : CC_DIM, DebugLog_Running(),
             DBG_CMD_LOG_RUN, DBG_CMD_LOG_MODE);
    CColumn(s->w, 4, 2, 2, &x, &w);
    if (DebugPerf_Running())
        snprintf(value, sizeof(value), "%u ROWS %u%%", DebugPerf_Rows(), DebugPerf_Rows() * 100u / DebugPerf_Capacity());
    else
        snprintf(value, sizeof(value), "STOPPED");
    CRunCell(s, tl, x, y, w, "PERF RECORDER", value, DebugPerf_Running() ? CC_GOOD : CC_DIM, DebugPerf_Running(),
             DBG_CMD_PERF_RUN, 0);

    y += CC_CELL_H + CC_GAP + 2;
    CSectionTitle(s, y, "TOOLS");
    y += 10;
    CColumn(s->w, 4, 0, 1, &x, &w);
    CCell(s, tl, x, y, w, CC_CELL_H, "LOG MARK", DebugLog_Running() ? "WRITE" : "LOG OFF",
          DebugLog_Running() ? CC_ACCENT : CC_FAINT, SS_ACT_DEBUG, DBG_CMD_LOG_MARK);
    /* SCREEN DUMP: both screens, the memories and the frame's state as numbered
     * debug/tmc-dump-NNNN-* files, written at the next frame boundary (as
     * ../sm-3ds and ../mzm do). It replaced upstream's L+R+A and its LOAD STATE;
     * the STATES tab restores a game state. */
    const int dumped = (int32_t)(dumpFlashUntil - tick) > 0;
    (void)loadStateFlashUntil;
    (void)loadStateResult;
    CColumn(s->w, 4, 1, 2, &x, &w);
    CCell(s, tl, x, y, w, CC_CELL_H, "SCREEN DUMP", dumped ? "QUEUED" : "TAKE", dumped ? CC_GOOD : CC_ACCENT,
          SS_ACT_DEVELOPER_DUMP, 0);
    CSettingCellAt(s, tl, y, 3, 1, "SHOW FPS", SS_SET_SHOW_FPS);

    /* GPU CHECK: the next frame drawn by both renderers and compared; a frame
     * that differs is saved as debug/tmc-check-NNNN-* (a screen dump takes the
     * check too, into its own set). */
    y += CC_CELL_H + CC_GAP;
    PortPpuGpu3DSStats gpu;
    PortPpuGpu3DS_GetStats(&gpu);
    CColumn(s->w, 4, 0, 2, &x, &w);
    int32_t gpuX = x, gpuW = w;
    /* FTP: the SD card over the network while the game runs (ftp_server_3ds.h). */
    {
        unsigned sent = 0, received = 0;
        bool connected = false;
        FtpServer_Stats(&sent, &received, &connected);
        char address[40];
        FtpServer_Address(address, sizeof(address));
        CColumn(s->w, 4, 2, 2, &x, &w);
        CRunCell(s, tl, x, y, w, connected ? "FTP  CLIENT ON" : "FTP SERVER", address,
                 FtpServer_Running() ? CC_GOOD : CC_DIM, FtpServer_Running(), DBG_CMD_FTP_RUN, 0);
        (void)sent;
        (void)received;
    }
    x = gpuX;
    w = gpuW;
    uint32_t color = CC_ACCENT;
    if (!gpu.initialized) {
        snprintf(value, sizeof(value), "NO GPU RENDERER");
        color = CC_FAINT;
    } else if (gpu.disabled) {
        snprintf(value, sizeof(value), "GPU OFF: FAILED");
        color = CC_BAD;
    } else if (gpu.parityChecks) {
        snprintf(value, sizeof(value), "%llu DONE, %llu PX DIFF", (unsigned long long)gpu.parityChecks,
                 (unsigned long long)gpu.differingPixels);
        color = gpu.differingPixels ? CC_WARN : CC_GOOD;
    } else {
        snprintf(value, sizeof(value), "COMPARE NEXT FRAME");
    }
    CCell(s, tl, x, y, w, CC_CELL_H, "GPU CHECK", value, color, gpu.initialized ? SS_ACT_DEBUG : 0,
          DBG_CMD_GPU_CHECK);
}

static void Compact_PaintDebugSwitches(const SSurf* s, TargetList* tl) {
    int32_t x, w;
    CColumn(s->w, 4, 0, 1, &x, &w);
    CButton(s, tl, x, CRowY(0), w, 16, "< BACK", CC_TEXT, SS_ACT_DEBUG, DBG_CMD_PAGE_MAIN);
    CText(s, x + w + 8, CRowY(0) + 5, CC_DIM, "TAP TO CHANGE, APPLIES AT ONCE");
    int32_t y0 = CRowY(0) + 16 + CC_GAP + 2;
    for (int id = 0; id < DEBUG_SW_COUNT; id++) {
        char value[24];
        DebugSwitch_Value(id, value, sizeof(value));
        CColumn(s->w, 4, id % 4, 1, &x, &w);
        uint32_t color = DebugSwitch_IsDefault(id) ? CC_TEXT : CC_ACCENT;
        CCell(s, tl, x, y0 + (id / 4) * (CC_CELL_H + CC_GAP), w, CC_CELL_H, DebugSwitch_Name(id), value, color,
              SS_ACT_DEBUG, (uint8_t)(DBG_CMD_SWITCH0 + id));
    }
    int32_t y = y0 + ((DEBUG_SW_COUNT + 3) / 4) * (CC_CELL_H + CC_GAP) + 2;
    CText(s, CC_MARGIN + 1, y, CC_FAINT, "WHITE: DEFAULT  BLUE: CHANGED  (TMC3DS.INI)");
    CText(s, CC_MARGIN + 1, y + 10, CC_FAINT, "PLANE TINT LAYERS: BG0 PINK BG1 CYAN BG2 ORANGE BG3 GREEN");
    CText(s, CC_MARGIN + 1, y + 20, CC_FAINT, "SPRITES WHITE, DARKER AT THE BACK. DEPTH: BLUE, BRIGHT IN FRONT");
}

static void Compact_PaintDebug(const SSurf* s, TargetList* tl, const SecondScreenSnapshot* snap, uint32_t tick,
                               uint32_t dumpFlashUntil, uint32_t loadStateFlashUntil, int loadStateResult) {
    CBackdrop(s, 0, CcContentTop(), s->w, CcContentBottom(s->h));
    if (sDebugPage == DBG_PAGE_SWITCHES) {
        Compact_PaintDebugSwitches(s, tl);
    } else {
        Compact_PaintDebugMain(s, tl, snap, tick, dumpFlashUntil, loadStateFlashUntil, loadStateResult);
    }
}

/* SS_ACT_DEBUG taps (main thread, from Port_SecondScreen_OnTap). */
static void Compact_DebugCommand(int cmd) {
    if (cmd >= DBG_CMD_SWITCH0 && cmd < DBG_CMD_SWITCH0 + DEBUG_SW_COUNT) {
        int id = cmd - DBG_CMD_SWITCH0;
        DebugSwitch_Cycle(id);
        char value[24];
        DebugSwitch_Value(id, value, sizeof(value));
        DebugLog_Printf("switch %s -> %s", DebugSwitch_Name(id), value);
        return;
    }
    switch (cmd) {
        case DBG_CMD_PAGE_MAIN: sDebugPage = DBG_PAGE_MAIN; break;
        case DBG_CMD_PAGE_SWITCHES: sDebugPage = DBG_PAGE_SWITCHES; break;
        case DBG_CMD_LOG_RUN:
            if (DebugLog_Running()) {
                int n = DebugLog_FileNumber();
                DebugLog_Stop();
                Port_Config_SetDebugLogOn(false);
                Compact_Toast("LOG %04d SAVED", n);
            } else {
                Port_Config_SetDebugLogOn(true);
                DebugLog_Start();
                if (DebugLog_Running()) Compact_Toast("LOG %04d STARTED", DebugLog_FileNumber());
                else Compact_Toast("CANNOT WRITE THE LOG");
            }
            break;
        case DBG_CMD_LOG_MODE:
            DebugLog_SetDirect(!DebugLog_Direct());
            Port_Config_SetDebugLogDirect(DebugLog_Direct());
            break;
        case DBG_CMD_LOG_MARK:
            if (DebugLog_Running()) Compact_Toast("MARK %d", DebugLog_Mark());
            break;
        case DBG_CMD_PERF_RUN:
            if (DebugPerf_Running()) {
                unsigned rows = DebugPerf_Rows();
                int n = DebugPerf_Stop();
                if (n > 0) Compact_Toast("PERF %04d: %u ROWS", n, rows);
                else Compact_Toast("CANNOT WRITE THE CSV");
            } else if (DebugPerf_Start()) {
                Compact_Toast("RECORDING");
            } else {
                Compact_Toast("NO MEMORY");
            }
            break;
        case DBG_CMD_FTP_RUN:
            if (FtpServer_Running() || Port_Config_DebugFtpOn()) {
                /* Also cancels a restore still waiting for Wi-Fi. */
                FtpServer_Stop();
                Port_Config_SetDebugFtpOn(false);
                Compact_Toast("FTP STOPPED");
            } else if (Port_Config_SetDebugFtpOn(true), FtpServer_Start()) {
                char address[40];
                FtpServer_Address(address, sizeof(address));
                Compact_Toast("FTP %s", address);
            } else {
                char reason[40];
                FtpServer_Address(reason, sizeof(reason));
                Compact_Toast("FTP: %s", reason);
            }
            break;
        case DBG_CMD_GOD_MODE:
            Port_DebugAction_SetGodMode(!Port_Debug_GodModeEnabled());
            DebugLog_Printf("god mode %s", Port_Debug_GodModeEnabled() ? "on" : "off");
            Compact_Toast(Port_Debug_GodModeEnabled() ? "GOD MODE ON" : "GOD MODE OFF");
            break;
        case DBG_CMD_INFINITE:
            Port_DebugAction_SetInfinite(!Port_Debug_InfiniteEnabled());
            DebugLog_Printf("infinite supplies %s", Port_Debug_InfiniteEnabled() ? "on" : "off");
            Compact_Toast(Port_Debug_InfiniteEnabled() ? "SUPPLIES FULL ON" : "SUPPLIES FULL OFF");
            break;
        case DBG_CMD_GPU_CHECK:
            Port_PPU_3DS_RequestGpuCheck();
            DebugLog_Printf("gpu check requested");
            Compact_Toast("GPU CHECK REQUESTED");
            break;
        default: break;
    }
}
#endif

/* ---- modal: a titled box over the content with one or two buttons ---- */

/* Dims what is behind, draws the box and its lines, and replaces the frame's
 * tap targets with its own (a modal takes every tap). `right` may be NULL. */
static void Compact_PaintModal(const SSurf* s, TargetList* tl, const char* title, const char* const* lines,
                               int nLines, const char* left, uint8_t leftAction, const char* right,
                               uint8_t rightAction) {
    tl->n = 0;
    for (int32_t y = 0; y < s->h; y += 2) FillRect(s, 0, y, s->w, y + 1, CC_BG);
    const int32_t w = 260, h = 30 + nLines * 10 + 36;
    const int32_t x = (s->w - w) / 2, y = (s->h - h) / 2;
    CWindow(s, x, y, w, h, CC_CELL, CC_CELL_EDGE);
    CTextCentered(s, s->w / 2, y + 9, CC_ACCENT, title);
    for (int i = 0; i < nLines; ++i) CTextCentered(s, s->w / 2, y + 24 + i * 10, CC_TEXT, lines[i]);
    const int32_t by = y + h - 28, bw = right ? (w - 12 - CC_GAP) / 2 : w - 8;
    CButton(s, tl, x + 4, by, bw, 24, left, CC_TEXT, leftAction, 0);
    if (right) CButton(s, tl, x + 8 + bw + CC_GAP - 4, by, bw, 24, right, CC_WARN, rightAction, 0);
}

/* ---- sidebar, ITEMS, QUEST and the map's chip in the same style ----
 * The game's art that stays is sprites: item icons, hearts, the wallet, the
 * map itself. Every frame, button and cell is drawn here. */

/* A button over the map or a list: label centred in a theme box. */
static void Compact_MapChip(const SSurf* s, const char* label, float cx, float cyBottom, float* out) {
    const int32_t w = CTextWidth(label) + 16, h = 18;
    const int32_t x = (int32_t)cx - w / 2, y = (int32_t)cyBottom - h;
    CBox(s, x, y, w, h, CC_BTN, CC_BTN_EDGE);
    CTextCentered(s, x + w / 2, y + (h - kUiGlyphH) / 2, CC_TEXT, label);
    out[0] = (float)x;
    out[1] = (float)y;
    out[2] = (float)(x + w);
    out[3] = (float)(y + h);
}

/* A small on/off toggle on the map (MAP FOLLOW, CREST PINS, FLOOR BACK moved here from OPTIONS):
 * lit when on, dim when off. `x` is its left edge, or its right edge when `right`. */
static void Compact_MapToggleChip(const SSurf* s, const char* label, bool on, float x, float yBottom, bool right,
                                  float* out) {
    const int32_t w = CTextWidth(label) + 10, h = 15;
    const int32_t px = right ? (int32_t)x - w : (int32_t)x, y = (int32_t)yBottom - h;
    CBox(s, px, y, w, h, on ? CC_TAB_ON : CC_BTN, on ? CC_TAB_ON_EDGE : CC_BTN_EDGE);
    CTextCentered(s, px + w / 2, y + (h - kUiGlyphH) / 2, on ? CC_TAB_ON_TEXT : CC_DIM, label);
    out[0] = (float)px;
    out[1] = (float)y;
    out[2] = (float)(px + w);
    out[3] = (float)(y + h);
}

/* A place name on a plate on the map: the game's own text (already in the player's language) in the bottom UI's
 * font, on a theme box (`lit`: the selected tab's colours). `x`, `y` is its top left; it is 15 px tall. */
static int32_t Compact_MapLabelWidth(const char* name) {
    return CTextWidth(name) + 10;
}

static void Compact_MapLabel(const SSurf* s, const char* name, int32_t x, int32_t y, int lit) {
    const int32_t w = Compact_MapLabelWidth(name);
    CBox(s, x, y, w, COMPACT_MAP_LABEL_H, lit ? CC_TAB_ON : CC_CELL, lit ? CC_TAB_ON_EDGE : CC_CELL_EDGE);
    CText(s, x + 5, y + (COMPACT_MAP_LABEL_H - kUiGlyphH) / 2, lit ? CC_TAB_ON_TEXT : CC_TEXT, name);
}

/* The box around the whole world map: the map is drawn over its inside. */
static void Compact_MapFrame(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h) {
    CBox(s, x, y, w, h, CC_CELL, CC_CELL_EDGE);
}

/* An item button, round as the console's: the item's icon and its ammo, with the button's bubble on its rim; tapping it
 * arms it for the next item tapped. `button` is 0 A, 1 B (the game's two
 * equip slots), 2 X, 3 Y (the port's soft slots, port_softslots.h); with `layer`, the four of L held. */
enum { CC_ROUND_R = 15 };

/* ZL (`right` 0) and ZR: rectangles with slightly round corners, as on the console, in the same finish as the round
 * buttons; the letters at the outer side of the item. (x, y) is its top left. */
enum { CC_Z_W = 33, CC_Z_H = 22, CC_Z_ITEM = 14 /* the item's column in ZL */ };
CC_COLD static void CZButton(const SSurf* s, int32_t x, int32_t y, int right, int selected) {
    uint8_t depth[CC_Z_H + 2][CC_Z_W + 2]; /* how far in a pixel is: 1 the outline, 0 outside */
    memset(depth, 0, sizeof(depth));
    for (int32_t j = 0; j < CC_Z_H; j++)
        for (int32_t i = 0; i < CC_Z_W; i++) {
            const int32_t a = i < CC_Z_W - 1 - i ? i : CC_Z_W - 1 - i, b = j < CC_Z_H - 1 - j ? j : CC_Z_H - 1 - j;
            if (a + b < 3) continue; /* a corner */
            depth[j + 1][i + 1] = 5;
        }
    for (int k = 1; k < 5; k++)
        for (int32_t j = 1; j <= CC_Z_H; j++)
            for (int32_t i = 1; i <= CC_Z_W; i++)
                if (depth[j][i] == 5 && (depth[j - 1][i] == k - 1 || depth[j + 1][i] == k - 1 ||
                                         depth[j][i - 1] == k - 1 || depth[j][i + 1] == k - 1))
                    depth[j][i] = (uint8_t)k;
    const uint32_t fill[6] = { 0, 0, selected ? RGB(248, 208, 56) : CC_GAME_RING, selected ? RGB(248, 168, 24) : CC_GAME_RING,
                               CC_GAME_SOFT, CC_GAME_FACE };
    for (int32_t j = CC_Z_H + 1; j >= 0; j--) /* its shadow, two pixels down */
        for (int32_t i = 0; i < CC_Z_W; i++) {
            const int k = j < CC_Z_H ? depth[j + 1][i + 1] : 0;
            uint32_t c;
            if (k > 1) c = fill[k];
            else if (k == 1) c = j * 5 < CC_Z_H ? CC_GAME_OUT_TOP : j * 5 < 3 * CC_Z_H ? CC_GAME_OUT_MID : RGB(0, 0, 0);
            else if (j >= 1 && depth[j][i + 1] != 0) c = RGB(0, 0, 0);
            else if (j >= 2 && depth[j - 1][i + 1] != 0) c = CC_GAME_OUT_MID;
            else continue;
            FillRect(s, x + i, y + j, x + i + 1, y + j + 1, c);
        }
    const int32_t lx = x + (right ? CC_Z_W - 13 : 4), ly = y + CC_Z_H / 2 - 2;
    CGameLetter(s, lx, ly, 'Z', CC_GAME_OUT_MID);
    CGameLetter(s, lx + 5, ly, right ? 'R' : 'L', CC_GAME_OUT_MID);
}

CC_COLD static void Compact_EquipButton(const SSurf* s, const SecondScreenSnapshot* snap, TargetList* tl, int32_t cx,
                                int32_t cy, int button, int selected, int layer) {
    const int32_t r = CC_ROUND_R;
    /* The selected button: where the items tapped in ITEMS go. */
    const int z = button - PORT_ITEM_BUTTON_ZL; /* ZL and ZR have their letters beside the item */
    const int32_t iconX = z < 0 ? cx - 7 : cx - CC_Z_W / 2 + (z ? CC_Z_W - 16 - CC_Z_ITEM : CC_Z_ITEM);
    const int32_t iconY = z < 0 ? cy - 7 : cy - 8;
    if (z >= 0) CZButton(s, cx - CC_Z_W / 2, cy - CC_Z_H / 2, z, selected);
    else CRoundButton(s, cx, cy, r, selected);
    const int slot = Port_SoftSlots_OfButton(button + (layer ? 4 : 0));
    uint8_t itemId = slot >= 0 ? Port_SoftSlots_GetAssignment(slot) : button == 0 ? snap->equippedA : snap->equippedB;
    if (itemId >= ITEMID_BOTTLE1 && itemId < ITEMID_BOTTLE1 + 4) {
        const uint8_t content = snap->bottleContents[itemId - ITEMID_BOTTLE1];
        if (content != 0) itemId = content;
    }
    if (Port_TurboButton_OwnsSoftSlot(Port_Config_GetTurboButton(), button - 2)) {
        /* Not an item button any more: the turbo's icon stands where the item's would be, as on the top
         * screen's X/Y button (the toast says why a tap does nothing). */
        Port_SecondScreenRender_DrawTurboIcon(s->px, s->w, s->h, s->stride, cx - 7, cy - 7, 1);
    } else if (itemId != 0) {
        Port_SecondScreenRender_DrawItemIcon(s->px, s->w, s->h, s->stride, iconX, iconY, 1, itemId);
        DrawItemAmmoFraction(s, snap, itemId, z < 0 ? cx - 12 : iconX - 1, iconY + (z < 0 ? 11 : 9), 16);
    }
    const int32_t hw = z < 0 ? r : CC_Z_W / 2, hh = z < 0 ? r : CC_Z_H / 2;
    AddTarget(tl, (float)(cx - hw), (float)(cy - hh), (float)(cx + hw + 1), (float)(cy + hh + 1), SS_ACT_RING,
              (uint8_t)(button + 1));
}

/* The columns the heart-row edge tile inks, at its right: the first heart's left outline, which the heart's own
 * tile does not carry. */
static int32_t Compact_HeartEdgeInk(const SecondScreenThemeSprite* edge) {
    if (!edge || !edge->px) return 0;
    for (int32_t c = 0; c < edge->w; c++)
        for (int32_t r = 0; r < edge->h; r++)
            if (edge->px[r * edge->w + c] != 0) /* BlitSprite's transparency */
                return edge->w - c;
    return 0;
}

static int CHasItem(const SecondScreenSnapshot* snap, uint8_t itemId) {
    return ((snap->inventory[itemId >> 2] >> ((itemId & 3) * 2)) & 3) != 0;
}

static void Compact_PaintSidebar(const SSurf* s, const SecondScreenSnapshot* snap, TargetList* tl, int32_t x,
                                 int32_t y, int32_t w, int32_t h, uint32_t tick, int armedRing) {
    (void)tick;
    if (sCc->skin == CC_SKIN_FLAT) FillRect(s, x - 1, y, x, y + h, CC_CELL_EDGE);
    const int32_t ix = x + 3, iw = w - 6;
    int32_t cy = y + 2;

    /* Hearts as the HUD draws them: a row starts with the game's edge tile (the
     * first heart's left outline), then up to eight hearts. */
    int maxHearts = snap->maxHealth / 8;
    if (maxHearts > 20) maxHearts = 20;
    if (maxHearts < 1) maxHearts = 1;
    const SecondScreenThemeSprite* edge = Port_SecondScreenTheme_Get(SST_HEART_EDGE);
    const int32_t edgeInk = Compact_HeartEdgeInk(edge);
    const int32_t hx = ix + edgeInk;
    const int cols = (iw - edgeInk) / 8 < 8 ? (iw - edgeInk) / 8 : 8;
    const int quarters = snap->health == 1 ? 1 : snap->health / 2;
    const int full = quarters / 4, frac = quarters & 3;
    for (int i = 0; i < maxHearts; i++) {
        int state = SST_HEART_EMPTY;
        if (i < full) state = SST_HEART_FULL;
        else if (i == full && frac != 0) state = SST_HEART_Q1 + (frac - 1);
        const SecondScreenThemeSprite* hs = Port_SecondScreenTheme_Get(state);
        if (edgeInk && i % cols == 0) BlitSprite(s, edge, hx - 8, cy + (i / cols) * 8, 1);
        if (hs) BlitSprite(s, hs, hx + (i % cols) * 8, cy + (i / cols) * 8, 1);
    }
    if (quarters > 0 && quarters <= maxHearts * 4) {
        /* HeartUIElement: the last heart with life wears a 16x16 face over its 8x8 tile. */
        const int cur = (quarters + 3) / 4 - 1;
        Port_SecondScreenTheme_DrawHeartInUse(s->px, s->w, s->h, s->stride, hx + (cur % cols) * 8 + 4,
                                              cy + (cur / cols) * 8 + 4, 1,
                                              (uint8_t)(0x71 + ((quarters & 3) == 0 ? 4 : (quarters & 3))));
    }
    cy += ((maxHearts + cols - 1) / cols) * 8 + 4;

    /* L held, or tapped here: the four buttons below show what they do with L. */
    const int held = snap->softLayerHeld != 0;
    UI_LOCK();
    const int layer = held || sUi.softLayerPinned;
    sUi.softLayerShown = (uint8_t)layer;
    UI_UNLOCK();
    /* The charge meter while the HUD is hidden, else L and R at the sidebar's two edges, each with what it does now over
     * its middle, or as near as the edge lets it: R the game's own label (SPEAK, READ, LIFT...), L a fusion. */
    const uint8_t bootsId = Port_SoftSlots_GetAssignment(PORT_SOFTSLOT_L_R);
    const int32_t shoulderL = x + 2, shoulderR = x + w; /* L clear of the line some themes have at x - 1 */
    if (Port_SecondScreenChargeVisible(snap)) {
        const int steps = Port_SecondScreenChargeSteps(snap);
        const int32_t cell = (iw - 9) / 10;
        for (int c = 0; c < 10; c++) {
            int q = steps - c * 4;
            q = q < 0 ? 0 : q > 4 ? 4 : q;
            const int32_t cx = ix + c * (cell + 1);
            FillRect(s, cx, cy, cx + cell, cy + 8, CC_CELL_EDGE);
            FillRect(s, cx + 1, cy + 1, cx + cell - 1, cy + 7, CC_BAR);
            if (q) FillRect(s, cx + 1, cy + 1, cx + 1 + (cell - 2) * q / 4, cy + 7, sCc->barWarn);
        }
    } else {
        const int32_t by = cy + 4; /* the buttons; the labels start at cy, clear of their letters */
        int32_t box[4], span[2];
        CShoulderL(s, shoulderL, by, layer, held);
        if (Port_SecondScreenTheme_RButtonBounds(0, box)) {
            Port_SecondScreenTheme_DrawRButtonAt(s->px, s->w, s->h, s->stride, shoulderR - box[2], by - box[1], 0);
        } else {
            const int32_t rw = 18, rx = shoulderR - rw;
            CBox(s, rx, by, rw, 14, CC_BTN, CC_BTN_EDGE);
            CTextCentered(s, rx + rw / 2, by + 4, CC_TEXT, "R");
        }
        int32_t labelR = shoulderR; /* where R's label starts */
        if (layer && CHasItem(snap, bootsId)) {
            /* With L it runs: the boots over its face, the letter clear of them. */
            Port_SecondScreenRender_DrawItemIcon(s->px, s->w, s->h, s->stride, shoulderR - CC_SHOULDER_W - 2, by - 3, 1, bootsId);
        } else if (Port_SecondScreenTheme_ActionLabelSpan(snap->rActionFrame, span)) {
            const int32_t lw = span[1] - span[0];
            labelR = shoulderR - CC_SHOULDER_W / 2 - lw / 2;
            if (labelR + lw > s->w - 1) labelR = s->w - 1 - lw; /* the screen's edge */
            Port_SecondScreenTheme_DrawActionLabelAt(s->px, s->w, s->h, s->stride, labelR - span[0],
                                                     cy + PORT_FUSE_LABEL_RISE, snap->rActionFrame);
        }
        if (snap->canFuse && !layer) CFuseLabel(s, shoulderL, labelR, cy, snap->language);
        AddTarget(tl, (float)shoulderL, (float)(cy - 2), (float)(shoulderL + CC_SHOULDER_W + 6), (float)(cy + 22),
                  SS_ACT_SOFTLAYER, 0);
    }
    cy += 22;

    /* ZL and ZR where there are and if they are not the tabs' (OPTIONS), then A, B, X and Y as the console has them: a diamond, X on top, Y left,
     * A right, B below. */
    {
        const int selected = armedRing != 0 ? armedRing : 1; /* A until another is picked */
        const int32_t r = CC_ROUND_R, mid = ix + iw / 2 + 1, dy = 28;
        if (Port_ItemButtonCount() > PORT_ITEM_BUTTON_ZL) {
            for (int z = 0; z < 2; z++)
                Compact_EquipButton(s, snap, tl, z ? mid + 1 + CC_Z_W / 2 : mid - 1 - CC_Z_W / 2, cy + CC_Z_H / 2, PORT_ITEM_BUTTON_ZL + z,
                                    selected == PORT_ITEM_BUTTON_ZL + z + 1, 0);
            cy += CC_Z_H + 3;
        }
        const int32_t top = cy + r;
        const int32_t bx[4] = { mid + r + 1, mid, mid, mid - r - 1 }, by[4] = { top + dy, top + 2 * dy, top, top + dy };
        for (int b = 0; b < 4; b++) Compact_EquipButton(s, snap, tl, bx[b], by[b], b, selected == b + 1, layer);
        for (int b = 0; b < 4; b++) CButtonBadge(s, bx[b] - 10, by[b] - 10, b); /* after them all: they overlap */
        /* With L, SELECT plays the ocarina: below, where the console has it. Nothing to tap. */
        const uint8_t ocarinaId = Port_SoftSlots_GetAssignment(PORT_SOFTSLOT_L_SELECT);
        if (layer && CHasItem(snap, ocarinaId)) {
            const int32_t sy = by[1] + r + 9;
            CPillBadge(s, mid - 10, sy, 35, "SELECT");
            Port_SecondScreenRender_DrawItemIcon(s->px, s->w, s->h, s->stride, mid + 10, sy - 7, 1, ocarinaId);
        }
    }

    /* Rupees, and keys in a dungeon, along the bottom. */
    const int dungeon = (snap->areaFlags & SECOND_SCREEN_AR_HAS_KEYS) != 0;
    /* In the HUD's own counter font, three digits as the HUD pads them,
     * yellow when the wallet is full; then the wallet's size, "/300", packed as the top screen shows it. */
    int32_t by = y + h - (dungeon ? 34 : 17);
    const SecondScreenThemeSprite* wallet = Port_SecondScreenTheme_Get(SST_RUPEE_WALLET0 + (snap->walletType & 3));
    if (wallet) BlitSprite(s, wallet, ix, by, 1);
    DrawHudNumber(s, ix + 18 + 3 * 8, by, 1, snap->rupees, 3, snap->walletMax != 0 && snap->rupees >= snap->walletMax);
    if (snap->walletMax != 0) {
        char max[8];
        snprintf(max, sizeof(max), "/%u", (unsigned)snap->walletMax);
        if (DrawHudMax(s, ix + 18 + 3 * 8, by, snap->walletMax, 0) == ix + 18 + 3 * 8)
            CText(s, ix + 18 + 3 * 8 + 1, by + 16 - kUiGlyphH, CC_TEXT, max); /* no HUD digits (no ROM) */
    }
    if (dungeon) {
        const SecondScreenThemeSprite* key = Port_SecondScreenTheme_Get(SST_KEY);
        if (key) BlitSprite(s, key, ix, by + 17, 1);
        DrawHudNumber(s, ix + 18 + 8, by + 17, 1, snap->dungeonKeys, 1, 0);
    }
#if TMC3DS_DEBUG_TOOLS
    /* God mode (debug builds): a heart button above the rupees' right end, its edge lit while Link takes no damage;
     * left of it the infinite supplies, the wallet, lit while the rupees, shells, bombs and arrows are kept full. */
    {
        const int on = Port_Debug_InfiniteEnabled();
        const int32_t gw = 18, gh = 16, gx = ix + iw - 2 * gw - 3, gy = by - gh - 4;
        CBox(s, gx, gy, gw, gh, on ? CC_GOOD : CC_BTN, on ? CC_GOOD : CC_BTN_EDGE);
        if (wallet) BlitSprite(s, wallet, gx + (gw - 16) / 2, gy, 1);
        else CTextCentered(s, gx + gw / 2, gy + (gh - kUiGlyphH) / 2, CC_TEXT, "$");
        AddTarget(tl, (float)gx, (float)gy, (float)(gx + gw), (float)(gy + gh), SS_ACT_DEBUG, DBG_CMD_INFINITE);
    }
    {
        const int on = Port_Debug_GodModeEnabled();
        const int32_t gw = 18, gh = 16, gx = ix + iw - gw, gy = by - gh - 4;
        CBox(s, gx, gy, gw, gh, on ? CC_GOOD : CC_BTN, on ? CC_GOOD : CC_BTN_EDGE);
        const SecondScreenThemeSprite* heart = Port_SecondScreenTheme_Get(on ? SST_HEART_FULL : SST_HEART_EMPTY);
        if (heart) {
            /* With the outline column the HUD's edge tile gives the first heart. */
            const SecondScreenThemeSprite* edge = Port_SecondScreenTheme_Get(SST_HEART_EDGE);
            const int32_t ink = Compact_HeartEdgeInk(edge);
            const int32_t hx = gx + (gw - 8 - ink) / 2 + ink, hy = gy + (gh - 8) / 2;
            if (ink) BlitSprite(s, edge, hx - 8, hy, 1);
            BlitSprite(s, heart, hx, hy, 1);
        }
        AddTarget(tl, (float)gx, (float)gy, (float)(gx + gw), (float)(gy + gh), SS_ACT_DEBUG, DBG_CMD_GOD_MODE);
    }
#endif
}

/* A square cell for an item slot. */
static void Compact_ItemCell(const SSurf* s, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t edge) {
    CSlot(s, x, y, w, h, edge, edge == CC_ACCENT);
}

/* 4 x 4 of cells in the content rectangle; returns the cell size. */
static int32_t Compact_GridCell(float rx0, float ry0, float rx1, float ry1, int32_t* gx, int32_t* gy) {
    const int32_t cw = ((int32_t)(rx1 - rx0) - 3 * CC_GAP) / 4, ch = ((int32_t)(ry1 - ry0) - 3 * CC_GAP) / 4;
    const int32_t cell = cw < ch ? cw : ch;
    *gx = (int32_t)rx0 + ((int32_t)(rx1 - rx0) - (cell * 4 + 3 * CC_GAP)) / 2;
    *gy = (int32_t)ry0 + ((int32_t)(ry1 - ry0) - (cell * 4 + 3 * CC_GAP)) / 2;
    return cell;
}

static void Compact_PaintItems(const SSurf* s, const SecondScreenSnapshot* snap, TargetList* tl, float rx0,
                               float ry0, float rx1, float ry1, uint32_t tick, int armedRing) {
    CBackdrop(s, (int32_t)rx0 - 1, (int32_t)ry0 - 2, (int32_t)rx1 + 1, (int32_t)ry1 + 2);
    int32_t gx, gy;
    {
        const float in = (float)CPanel(s, (int32_t)rx0, (int32_t)ry0, (int32_t)(rx1 - rx0), (int32_t)(ry1 - ry0));
        rx0 += in, ry0 += in, rx1 -= in, ry1 -= in;
    }
    const int32_t cell = Compact_GridCell(rx0, ry0, rx1, ry1, &gx, &gy);
    /* The selected button stays selected (it is not a one-shot assignment),
     * so nothing in the grid blinks for it. */
    (void)armedRing;
    const int pulseSlot = -1;
    const uint8_t softX = Port_SoftSlots_GetAssignment(0), softY = Port_SoftSlots_GetAssignment(1);
    const int turboButton = Port_Config_GetTurboButton();
    for (int slot = 0; slot < SECOND_SCREEN_ITEM_SLOTS; slot++) {
        const int32_t x = gx + (slot % 4) * (cell + CC_GAP), y = gy + (slot / 4) * (cell + CC_GAP);
        const bool equippedA = slot == snap->equippedSlotA, equippedB = slot == snap->equippedSlotB;
        const uint8_t itemId = snap->menuItems[slot];
        /* Lit for any of its buttons: A and B, and X and Y (soft slots) too.
         * A turbo-owned button holds nothing, so its item is not marked. */
        const bool onX = itemId != 0 && itemId == softX && !Port_TurboButton_OwnsSoftSlot(turboButton, 0);
        const bool onY = itemId != 0 && itemId == softY && !Port_TurboButton_OwnsSoftSlot(turboButton, 1);
        uint32_t edge = CC_TAB;
        /* ... and the four with L (kept unlit there, the lantern is listed lit while it burns). */
        bool onLayer[4], anyLayer = false;
        for (int b = 0; b < 4; b++) {
            const uint8_t soft = Port_SoftSlots_GetAssignment(PORT_SOFTSLOT_L_A + b);
            onLayer[b] = itemId != 0 && (itemId == soft || (itemId == ITEMID_LANTERN_ON && soft == ITEMID_LANTERN_OFF)) &&
                         !Port_TurboButton_OwnsSoftSlot(turboButton, b - 2);
            anyLayer |= onLayer[b];
        }
        bool onZ[2]; /* ZL and ZR */
        for (int z = 0; z < 2; z++) {
            const uint8_t soft = Port_SoftSlots_GetAssignment(Port_SoftSlots_OfButton(PORT_ITEM_BUTTON_ZL + z));
            onZ[z] = itemId != 0 && (itemId == soft || (itemId == ITEMID_LANTERN_ON && soft == ITEMID_LANTERN_OFF));
            anyLayer |= onZ[z];
        }
        const int fixed = Port_SoftSlots_FixedSlotOf(itemId); /* the boots and the ocarina: always on theirs */
        if (equippedA || equippedB || onX || onY || anyLayer || fixed >= 0) edge = CC_ACCENT;
        if (slot == pulseSlot) edge = (tick / 12u) & 1u ? CC_WARN : CC_ACCENT;
        Compact_ItemCell(s, x, y, cell, cell, itemId ? (edge == CC_TAB ? CC_CELL_EDGE : edge) : edge);
        if (itemId == 0) continue;
        uint8_t iconId = itemId;
        if (slot >= 12) {
            const uint8_t content = snap->bottleContents[slot - 12];
            if (content != 0) iconId = content;
        }
        int32_t scale = (cell - 6) / 16;
        if (scale < 1) scale = 1;
        if (scale > 3) scale = 3;
        const int32_t ix = x + (cell - 16 * scale) / 2, iy = y + (cell - 16 * scale) / 2 - 2;
        Port_SecondScreenRender_DrawItemIcon(s->px, s->w, s->h, s->stride, ix, iy, scale, iconId);
        DrawItemAmmoFraction(s, snap, itemId, x + 2, y + cell - 10, cell - 4); /* "18/30", the bag's size too */
        /* Its button, along the top: A, B, X or Y, L and one of them, or ZL or ZR. */
        int32_t bx = x + 7;
        if (fixed >= 0) CComboBadges(s, bx, y + 7, fixed - PORT_SOFTSLOT_L_R);
        for (int b = 0; itemId != 0 && b < 4; b++) {
            if (!onLayer[b]) continue;
            CButtonBadge(s, bx, y + 7, 4);
            CButtonBadge(s, bx + 11, y + 7, b);
            bx += 23;
        }
        for (int z = 0; z < 2; z++) {
            if (!onZ[z]) continue;
            CZBadge(s, bx + 2, y + 7, z);
            bx += 16;
        }
        const bool on[4] = { equippedA, equippedB, onX, onY };
        for (int b = 0; b < 4; b++) {
            if (!on[b]) continue;
            CButtonBadge(s, bx, y + 7, b);
            bx += 12;
        }
        AddTarget(tl, (float)x, (float)y, (float)(x + cell), (float)(y + cell), SS_ACT_ITEM, itemId);
    }
}

static void Compact_PaintQuestList(const SSurf* s, const SecondScreenSnapshot* snap, TargetList* tl, float rx0,
                                   float ry0, float rx1, float ry1, int view) {
    CBackdrop(s, (int32_t)rx0 - 1, (int32_t)ry0 - 2, (int32_t)rx1 + 1, (int32_t)ry1 + 2);
    CBox(s, (int32_t)rx0, (int32_t)ry0, (int32_t)(rx1 - rx0), (int32_t)(ry1 - ry0), CC_CELL, CC_CELL_EDGE);
    const int32_t px = (int32_t)rx0 + 3, py = (int32_t)ry0 + 3, pw = (int32_t)(rx1 - rx0) - 6;
    const int32_t ph = (int32_t)(ry1 - ry0) - 6 - 22;
    if (view == SS_QUEST_KINSTONES)
        Port_SecondScreenQuest_DrawKinstones(s->px, s->w, s->h, s->stride, px, py, pw, ph, snap);
    else
        Port_SecondScreenQuest_DrawTechniques(s->px, s->w, s->h, s->stride, px, py, pw, ph, snap);
    CButton(s, tl, (int32_t)rx0 + 3, (int32_t)ry1 - 21, (int32_t)(rx1 - rx0) - 6, 18, "BACK", CC_TEXT,
            SS_ACT_QUESTVIEW, SS_QUEST_MAIN);
}

static void Compact_PaintQuest(const SSurf* s, const SecondScreenSnapshot* snap, TargetList* tl, float rx0,
                               float ry0, float rx1, float ry1, int questView) {
    if (questView == SS_QUEST_KINSTONES || questView == SS_QUEST_TECHNIQUES) {
        Compact_PaintQuestList(s, snap, tl, rx0, ry0, rx1, ry1, questView);
        return;
    }
    CBackdrop(s, (int32_t)rx0 - 1, (int32_t)ry0 - 2, (int32_t)rx1 + 1, (int32_t)ry1 + 2);
    int32_t gx, gy;
    {
        const float in = (float)CPanel(s, (int32_t)rx0, (int32_t)ry0, (int32_t)(rx1 - rx0), (int32_t)(ry1 - ry0));
        rx0 += in, ry0 += in, rx1 -= in, ry1 -= in;
    }
    const int32_t cell = Compact_GridCell(rx0, ry0, rx1, ry1, &gx, &gy);

    /* What each of the sixteen cells holds, as the old grid did. */
    uint8_t icon[16];
    uint16_t count[16];
    uint8_t hasCount[16];
    memset(icon, 0, sizeof(icon));
    memset(count, 0, sizeof(count));
    memset(hasCount, 0, sizeof(hasCount));
    if (snap->tingleTrophy == 1) {
        icon[0] = ITEMID_QST_TINGLE_TROPHY;
    } else if (snap->kinstoneBagOwned) {
        icon[0] = ITEMID_KINSTONE_BAG;
        count[0] = snap->kinstoneFused;
        hasCount[0] = 1;
    }
    if (snap->swordSkills != 0) {
        count[2] = snap->swordSkills;
        hasCount[2] = 1;
    }
    if (snap->carlovMedal == 1) {
        icon[3] = ITEMID_QST_CARLOV_MEDAL;
    } else if (snap->shellsOwned != 0) {
        icon[3] = ITEMID_SHELLS;
        count[3] = snap->shells;
        hasCount[3] = 1;
    }
    for (int i = 0; i < 3; i++) icon[4 + i] = snap->questItems[i];
    if (snap->figurineCount != 0) {
        count[7] = snap->figurineCount;
        hasCount[7] = 1;
    }
    for (int i = 0; i < 4; i++)
        if (snap->elements & (1u << i)) icon[8 + i] = (uint8_t)(ITEMID_EARTH_ELEMENT + i);
    for (int i = 0; i < 3; i++)
        if (snap->passives & (1u << i)) icon[12 + i] = (uint8_t)(ITEMID_GRIP_RING + i);

    for (int slot = 0; slot < 16; slot++) {
        const int32_t x = gx + (slot % 4) * (cell + CC_GAP), y = gy + (slot / 4) * (cell + CC_GAP);
        const bool tappable = (slot == 0 && icon[0] != 0 && icon[0] == ITEMID_KINSTONE_BAG) ||
                              (slot == 2 && hasCount[2]);
        Compact_ItemCell(s, x, y, cell, cell, tappable ? CC_CELL_EDGE : CC_TAB);
        int32_t scale = (cell - 6) / 16;
        if (scale < 1) scale = 1;
        if (scale > 3) scale = 3;
        const int32_t ix = x + (cell - 16 * scale) / 2, iy = y + (cell - 16 * scale) / 2 - 2;
        /* Bag, heart pieces (the game's heart with its n/4) and techniques are
         * the game's own art for those wells. */
        if (slot <= 2 && Port_SecondScreenQuest_DrawCollectionCell(s->px, s->w, s->h, s->stride, slot, x + 2,
                                                                  y + 2, cell - 4, cell - 4, snap)) {
            if (slot == 1) continue;
            if (slot == 2 || (slot == 0 && snap->tingleTrophy != 1)) {
                AddTarget(tl, (float)x, (float)y, (float)(x + cell), (float)(y + cell), SS_ACT_QUESTVIEW,
                          (uint8_t)(slot == 0 ? SS_QUEST_KINSTONES : SS_QUEST_TECHNIQUES));
            }
            continue;
        }
        if (slot == 1) {
            const int hp = snap->heartPieces > 3 ? 3 : snap->heartPieces;
            const SecondScreenThemeSprite* heart = Port_SecondScreenTheme_Get(SST_HEART_EMPTY + hp);
            if (heart) BlitSprite(s, heart, x + (cell - heart->w * 2) / 2, y + (cell - heart->h * 2) / 2 - 2, 2);
            char frac[8];
            snprintf(frac, sizeof(frac), "%d/4", snap->heartPieces);
            CTextCentered(s, x + cell / 2, y + cell - 11, CC_TEXT, frac);
            continue;
        }
        /* The quest page's own items in its palette bank (14, as the pause draws them: the earth element is lilac). */
        if (slot == 2 && hasCount[2])
            Port_SecondScreenRender_DrawItemIcon(s->px, s->w, s->h, s->stride, ix, iy, scale, ITEMID_SMITH_SWORD);
        else if (icon[slot] != 0)
            Port_SecondScreenRender_DrawItemIconBank(s->px, s->w, s->h, s->stride, ix, iy, scale, icon[slot], 0xEu);
        /* Counts in the quest page's own digits, as the pause draws the shells (three digits, up to 999) and the
         * technique count; the fused kinstones and the figurines the same way. */
        if (hasCount[slot]) {
            const int digits = count[slot] > 99 || slot == 3 ? 3 : count[slot] > 9 ? 2 : 1;
            DrawGameDigits(s, x + 2 + 8 * (digits < 2 ? 2 : digits), y + cell - 10, 1, count[slot], slot == 3 ? 3 : 1);
        }
        if (tappable)
            AddTarget(tl, (float)x, (float)y, (float)(x + cell), (float)(y + cell), SS_ACT_QUESTVIEW,
                      (uint8_t)(slot == 0 ? SS_QUEST_KINSTONES : SS_QUEST_TECHNIQUES));
    }
}

/* A dungeon: its name, one button per floor, the floor map beside them. */
static void Compact_PaintDungeonView(const SSurf* s, const SecondScreenSnapshot* snap, TargetList* tl, float rx0,
                                     float ry0, float rx1, float ry1, uint32_t tick,
                                     const SecondScreenDungeonMapInfo* info, int viewFloor) {
    {
        /* Name strip, floor buttons down the left, the floor map beside them. */
        CBackdrop(s, (int32_t)rx0 - 1, (int32_t)ry0 - 2, (int32_t)rx1 + 1, (int32_t)ry1 + 2);
        const char* dname = snap->dungeonIdx < 7 ? kDungeonNames[snap->dungeonIdx] : NULL;
        int32_t top = (int32_t)ry0;
        if (dname) {
            char up[40];
            snprintf(up, sizeof(up), "%s", dname);
            CBox(s, (int32_t)rx0, top, (int32_t)(rx1 - rx0), 16, CC_BAR, CC_TAB_EDGE);
            CTextCentered(s, (int32_t)(rx0 + rx1) / 2, top + 4, CC_BAR_TEXT, up);
            top += 19;
        }
        const int8_t topFloor = snap->dungeonIdx < 7 ? kDungeonTopFloor[snap->dungeonIdx] : 2;
        /* The floor list as DrawDungeonMapActually (src/menu/pauseMenu.c) draws it, at 1x, one
         * button per row: Link's icon on his floor (game x 0x20), the floor's own name sprite
         * (0x34, with the blinking cursor on the floor in view), the boss icon on the boss's floor
         * with the compass (0x46). The game's x offsets are kept; the row is centred in its button
         * by the name sprite's bounds. Their blink follows the panel tick, at the phases
         * BottomMapAnim_Signature already repaints for. */
        /* 22 px buttons, shorter when the floors and the item row below them (22 px) would not fit. */
        const int32_t bw = 64;
        const int32_t nRows = info->floorCount < 8 ? info->floorCount : 8;
        int32_t bh = 22;
        if (nRows > 0 && top + nRows * (bh + 3) + 22 > (int32_t)ry1) bh = ((int32_t)ry1 - top - 22) / nRows - 3;
        if (bh < 14) bh = 14;
        const int linkFloor = Port_SecondScreenDungeonMap_LinkFloor(snap);
        const int bossFloor = Port_SecondScreenDungeonMap_BossFloor(snap);
        const uint32_t linkFrame = (tick & 8u) ? SS_DMAP_FRAME_LINK_FLOOR_A : SS_DMAP_FRAME_LINK_FLOOR_B;
        const uint32_t bossFrame = (tick & 8u) ? SS_DMAP_FRAME_BOSS_FLOOR_A : SS_DMAP_FRAME_BOSS_FLOOR_B;
        const uint32_t cursorFrame =
            (((tick * 3u) >> 4) & 1u) == 0 ? SS_DMAP_FRAME_FLOOR_CURSOR_A : SS_DMAP_FRAME_FLOOR_CURSOR_B;
        /* Game x 15 (left edge of the map icon at 0x18) maps to the button's left edge. */
        const int32_t gx0 = (int32_t)rx0 - 15;
        int32_t by = top;
        for (int i = 0; i < info->floorCount && i < 8; i++) {
            by = top + i * (bh + 3);
            const bool sel = i == viewFloor;
            CBox(s, (int32_t)rx0, by, bw, bh, sel ? CC_TAB_ON : CC_CELL, sel ? CC_TAB_ON_EDGE : CC_CELL_EDGE);
            const int labelFrame = Port_SecondScreenDungeonMap_FloorLabelFrame(snap->dungeonIdx, i);
            int32_t lx0, ly0, lx1, ly1;
            int32_t ay = by + bh / 2;
            if (labelFrame >= 0 && Port_SecondScreenDungeonMap_FrameBounds((uint32_t)labelFrame, &lx0, &ly0, &lx1, &ly1))
                ay = by + (bh - (ly1 - ly0)) / 2 - ly0;
            if (sel)
                Port_SecondScreenDungeonMap_DrawFrame(s->px, s->w, s->h, s->stride, gx0 + 0x34, ay, 1, cursorFrame,
                                                      snap->saveLanguage);
            if (labelFrame < 0 || !Port_SecondScreenDungeonMap_DrawFrame(s->px, s->w, s->h, s->stride, gx0 + 0x34, ay, 1,
                                                                        (uint32_t)labelFrame, snap->saveLanguage)) {
                /* No ROM art: the plain label. */
                const int fl = topFloor - 2 - i;
                char label[8];
                if (fl >= 1) snprintf(label, sizeof(label), "%dF", fl);
                else snprintf(label, sizeof(label), "B%d", 1 - fl);
                CTextCentered(s, (int32_t)rx0 + bw / 2, by + (bh - kUiGlyphH) / 2, sel ? CC_TAB_ON_TEXT : CC_TEXT, label);
            }
            if (i == linkFloor &&
                !Port_SecondScreenDungeonMap_DrawFrame(s->px, s->w, s->h, s->stride, gx0 + 0x20, ay, 1, linkFrame,
                                                       snap->saveLanguage))
                FillRect(s, (int32_t)rx0 + 3, by + 3, (int32_t)rx0 + 6, by + 6, CC_WARN);
            if (i == bossFloor)
                Port_SecondScreenDungeonMap_DrawFrame(s->px, s->w, s->h, s->stride, gx0 + 0x46, ay, 1, bossFrame,
                                                      snap->saveLanguage);
            AddTarget(tl, rx0, (float)by, rx0 + bw, (float)(by + bh), SS_ACT_PLAQUE, (uint8_t)i);
        }
        /* The dungeon items the pause map shows under its floor list (y 0x7e), each only once
         * owned: map (x 0x18), big key (0x2e), compass (0x45), with the OAM command's palette bank
         * of that draw (gOamCmd._8 0x4380, 0x4380, 0x380). */
        {
            static const struct { uint8_t bit, item, pal; int16_t gx; } kDungeonItems[] = {
                { 1, ITEMID_DUNGEON_MAP, 4, 0x18 }, { 4, ITEMID_BIG_KEY, 4, 0x2e }, { 2, ITEMID_COMPASS, 0, 0x45 } };
            const int32_t iy = by + bh + 10;
            for (int k = 0; k < 3; k++) {
                if (!(snap->dungeonItemBits & kDungeonItems[k].bit)) continue;
                Port_SecondScreenDungeonMap_DrawDungeonItem(s->px, s->w, s->h, s->stride, gx0 + kDungeonItems[k].gx, iy, 1,
                                                            kDungeonItems[k].item, kDungeonItems[k].pal,
                                                            snap->saveLanguage);
            }
        }
        const int32_t mx0c = (int32_t)rx0 + bw + 4;
        if (!Port_SecondScreenDungeonMap_Draw(s->px, s->w, s->h, s->stride, mx0c, top, (int32_t)rx1 - mx0c,
                                              (int32_t)ry1 - top, viewFloor, snap, tick)) {
            PaintSchematic(s, snap, mx0c, top, (int32_t)rx1, (int32_t)ry1, tick, 1);
        }
        /* FLOOR BACK (moved here from OPTIONS): the preview returns to Link's floor by itself. */
        float chip[4];
        Compact_MapToggleChip(s, "FLOOR BACK", Port_Config_GetSecondScreenFloorReturn() != 0, rx1 - 4, ry1 - 4, true, chip);
        AddTarget(tl, chip[0], chip[1], chip[2], chip[3], SS_ACT_SETTING, (uint8_t)SS_SET_FLOOR_RETURN);
    }
}

static void Compact_PaintNoMap(const SSurf* s, int x0, int y0, int x1, int y1) {
    CBackdrop(s, x0 - 1, y0 - 2, x1 + 1, y1 + 2);
    CBox(s, x0, y0, x1 - x0, y1 - y0, CC_CELL, CC_CELL_EDGE);
    CTextCentered(s, (x0 + x1) / 2, (y0 + y1) / 2 - 8, CC_TEXT, "NO MAP YET");
    CTextCentered(s, (x0 + x1) / 2, (y0 + y1) / 2 + 4, CC_DIM, "FIND THE HYRULE MAP");
}

/* ---- RETROACHIEVEMENTS (retro_ach.h), as in ../sm-3ds and ../mzm ----
 * The account and the settings on top (LOG IN / LOG OUT, on/off, where the unlock notice
 * shows, its sound, a sample notice), the server's state on one line, then the set as
 * cards with their badges, four a page, in the order picked (SORT, and its direction). A
 * card opens its detail: the badge at full size, points, when it was unlocked, its type and
 * the whole description. Taps run on the main thread, painting on the bottom worker: what
 * is read from retro_ach.c is copied out under its lock. */

enum {
    RA_CMD_ACCOUNT = 1,
    RA_CMD_ENABLE,
    RA_CMD_NOTIFY,
    RA_CMD_SOUND,
    RA_CMD_PREVIEW,
    RA_CMD_SORT,
    RA_CMD_DIR,
    RA_CMD_PREV,
    RA_CMD_NEXT,
    RA_CMD_BACK,
    RA_CMD_CARD0 = 16, /* + the card's place on the page */
    RA_PER_PAGE = 4,
};

static volatile int sRaPage;
static volatile uint32_t sRaOpenId; /* 0 = the list */
static volatile int sRaArmed;       /* LOG OUT waits for its second tap */
static volatile uint32_t sRaArmedAt;
static uint32_t sRaPaintedVersion = 0xFFFFFFFFu;
static uint8_t sRaToastOnScreen;

/* Text as it comes (an achievement's own words are not translated): at most `chars`
 * characters. Returns the width drawn. */
static int32_t CTextRaw(const SSurf* s, int32_t x, int32_t y, uint32_t color, const char* str, int chars) {
    int32_t cx = x;
    for (const char* p = str; *p && chars-- > 0;) {
        const unsigned char c = Port_Text_Utf8Next(&p);
        const uint8_t* g = UiFont_Glyph(c);
        for (int32_t gy = 0; g && gy < kUiGlyphH; gy++)
            for (int32_t gx = 0; gx < kUiGlyphW; gx++)
                if (g[gy] & (0x10u >> gx)) FillRect(s, cx + gx, y + gy, cx + gx + 1, y + gy + 1, color);
        const uint8_t* mark = c >= 0x80 ? UiFont_Mark(c) : NULL;
        for (int32_t gy = 0; mark && gy < 2; gy++)
            for (int32_t gx = 0; gx < kUiGlyphW; gx++)
                if (mark[gy] & (0x10u >> gx))
                    FillRect(s, cx + gx, y - kUiMarkRise + gy, cx + gx + 1, y - kUiMarkRise + gy + 1, color);
        cx += kUiAdvance;
    }
    return cx - x;
}

/* `text` on up to `lines` lines of `chars` characters, broken at spaces, `pitch` px apart.
 * Returns the lines used. */
static int CTextWrapped(const SSurf* s, int32_t x, int32_t y, int chars, int lines, int32_t pitch, uint32_t color,
                        const char* text) {
    int line = 0;
    for (; line < lines && *text; line++) {
        int n = 0, cutChars = 0;
        size_t at = 0, cutAt = 0;
        while (text[at] && n < chars) {
            size_t len = 1;
            while (text[at + len] && (text[at + len] & 0xC0) == 0x80) len++;
            at += len, n++;
            if (text[at] == ' ' || !text[at]) cutChars = n, cutAt = at;
        }
        if (!text[at] || !cutChars) cutAt = at, cutChars = n;
        CTextRaw(s, x, y + line * pitch, color, text, cutChars);
        text += cutAt;
        while (*text == ' ') text++;
    }
    return line;
}

static uint32_t RaTypeColor(RaType t) {
    switch (t) {
        case kRaTypeMissable: return RGB(255, 140, 40);
        case kRaTypeProgression: return RGB(90, 160, 255);
        case kRaTypeWin: return RGB(210, 120, 255);
        default: return CC_DIM;
    }
}

static const char* RaTypeName(RaType t) {
    switch (t) {
        case kRaTypeMissable: return "MISSABLE";
        case kRaTypeProgression: return "PROGRESSION";
        case kRaTypeWin: return "WIN CONDITION";
        default: return "";
    }
}

/* RA's glyph for a special type, 12x12 at (x, y), as on its website: a warning triangle
 * (missable), rising bars (progression), a flag (win condition). */
static void RaTypeIcon(const SSurf* s, int32_t x, int32_t y, RaType t, bool dim) {
    if (t == kRaTypeStandard) return;
    uint32_t c = RaTypeColor(t);
    if (dim) c = MixColor(c, CC_CELL, 128);
    if (t == kRaTypeMissable) {
        for (int r = 0; r < 6; r++) FillRect(s, x + 5 - r, y + r * 2, x + 7 + r, y + r * 2 + 2, c);
        FillRect(s, x + 5, y + 3, x + 7, y + 7, CC_CELL);
        FillRect(s, x + 5, y + 8, x + 7, y + 10, CC_CELL);
    } else if (t == kRaTypeProgression) {
        FillRect(s, x, y + 7, x + 3, y + 12, c);
        FillRect(s, x + 4, y + 4, x + 7, y + 12, c);
        FillRect(s, x + 8, y + 1, x + 11, y + 12, c);
    } else {
        FillRect(s, x + 1, y, x + 3, y + 12, c);
        FillRect(s, x + 3, y + 1, x + 11, y + 7, c);
        static const int8_t kSquares[5][2] = { { 3, 1 }, { 7, 1 }, { 5, 3 }, { 3, 5 }, { 7, 5 } };
        for (int i = 0; i < 5; i++)
            FillRect(s, x + kSquares[i][0], y + kSquares[i][1], x + kSquares[i][0] + 2, y + kSquares[i][1] + 2, CC_CELL);
    }
}

/* The badge (greyed while locked), or while it loads a box with * (unlocked) or ?. */
static void RaBadge(const SSurf* s, int32_t x, int32_t y, int size, const RaAchievement* a) {
    const uint32_t* px = RetroAch_Badge(a->badge, size);
    if (px) {
        for (int j = 0; j < size; j++) {
            if (y + j < 0 || y + j >= s->h) continue;
            uint32_t* row = s->px + (size_t)(y + j) * (size_t)s->stride;
            for (int i = 0; i < size; i++) {
                if (x + i < 0 || x + i >= s->w) continue;
                uint32_t c = px[j * size + i];
                if (!a->unlocked) { /* grey and darker, as RA shows a locked badge */
                    const uint32_t r = c & 0xFF, g = (c >> 8) & 0xFF, b = (c >> 16) & 0xFF;
                    const uint32_t l = (r * 77 + g * 150 + b * 29) >> 9;
                    c = RGB(l, l, l);
                }
                row[x + i] = c;
            }
        }
        return;
    }
    FillRect(s, x, y, x + size, y + size, CC_BG);
    const int m = size / 5;
    FillRect(s, x + m, y + m, x + size - m, y + size - m, a->unlocked ? CC_GOOD : CC_TAB);
    CText(s, x + size / 2 - 2, y + size / 2 - 3, a->unlocked ? CC_BG : CC_DIM, a->unlocked ? "*" : "?");
}

static void RaWhen(uint32_t t, char* out, size_t cap) {
    const time_t tt = (time_t)t;
    const struct tm* tm = t ? gmtime(&tt) : NULL;
    if (tm) snprintf(out, cap, "%04d-%02d-%02d %02d:%02d", tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
                     tm->tm_hour, tm->tm_min);
    else out[0] = 0;
}

static bool Compact_RaArmed(int cmd) {
    return sRaArmed == cmd && (int32_t)(sCompactTick - sRaArmedAt) < STATES_ARM_TICKS;
}

static void Compact_RaStatusLine(char* out, int cap, uint32_t* color) {
    RetroAch_Message(out, cap);
    if (out[0]) {
        *color = CC_WARN;
        return;
    }
    char user[64];
    *color = CC_DIM;
    switch (RetroAch_Status()) {
        case kRaOff: snprintf(out, (size_t)cap, "%s", Port_Text_Tr("ACHIEVEMENTS ARE OFF")); break;
        case kRaNoAccount: snprintf(out, (size_t)cap, "%s", Port_Text_Tr("LOG IN WITH YOUR RA ACCOUNT")); break;
        case kRaConnecting:
            snprintf(out, (size_t)cap, "%s", Port_Text_Tr("CONNECTING..."));
            *color = CC_WARN;
            break;
        case kRaOnline:
            RetroAch_User(user, sizeof(user));
            snprintf(out, (size_t)cap, "%s %s", Port_Text_Tr("ONLINE AS"), user);
            *color = CC_GOOD;
            break;
        case kRaOffline:
            snprintf(out, (size_t)cap, "%s", Port_Text_Tr("OFFLINE: UNLOCKS WILL BE SENT LATER"));
            *color = CC_WARN;
            break;
        case kRaLoginError:
            snprintf(out, (size_t)cap, "%s", Port_Text_Tr("LOGIN FAILED"));
            *color = CC_BAD;
            break;
    }
}

static void Compact_PaintRaList(const SSurf* s, TargetList* tl) {
    const int32_t top = CcContentTop() + 2, bottom = CcContentBottom(s->h) - CC_MARGIN;
    int32_t x, w;
    char buf[64];

    /* Account and settings. */
    const bool loggedIn = RetroAch_LoggedIn();
    const bool armed = Compact_RaArmed(RA_CMD_ACCOUNT);
    CColumn(s->w, 4, 0, 1, &x, &w);
    if (loggedIn) {
        RetroAch_User(buf, sizeof(buf));
        buf[(w - 8) / kUiAdvance < (int)sizeof(buf) ? (w - 8) / kUiAdvance : (int)sizeof(buf) - 1] = 0;
    }
    CCell(s, tl, x, top, w, CC_CELL_H, armed ? "LOG OUT?" : "ACCOUNT", loggedIn ? buf : "LOG IN",
          armed ? CC_WARN : (loggedIn ? CC_TEXT : CC_ACCENT), SS_ACT_RETRO, RA_CMD_ACCOUNT);
    const bool on = RetroAch_Enabled();
    CColumn(s->w, 4, 1, 1, &x, &w);
    CCell(s, tl, x, top, w, CC_CELL_H, "ACTIVE", on ? "ON" : "OFF", on ? CC_GOOD : CC_DIM, SS_ACT_RETRO, RA_CMD_ENABLE);
    CColumn(s->w, 4, 2, 1, &x, &w);
    CCell(s, tl, x, top, w, CC_CELL_H, "NOTICE", RetroAch_NotifyTop() ? "TOP" : "BOTTOM", CC_TEXT, SS_ACT_RETRO,
          RA_CMD_NOTIFY);
    CColumn(s->w, 4, 3, 1, &x, &w);
    const bool snd = RetroAch_Sound();
    CCell(s, tl, x, top, w, CC_CELL_H, "SOUND", snd ? "ON" : "OFF", snd ? CC_GOOD : CC_DIM, SS_ACT_RETRO, RA_CMD_SOUND);

    /* The server's last word, or the connection state; the sample notice on its right. */
    int32_t y = top + CC_CELL_H + CC_GAP;
    uint32_t color;
    Compact_RaStatusLine(buf, sizeof(buf), &color);
    const int32_t testW = 44;
    CTextRaw(s, CC_MARGIN + 1, y + 6, color, buf, (s->w - 2 * CC_MARGIN - testW - 6) / kUiAdvance);
    CButton(s, tl, s->w - CC_MARGIN - testW, y, testW, 20, "TEST", CC_TEXT, SS_ACT_RETRO, RA_CMD_PREVIEW);

    /* Totals, the order and the pages. */
    y += 20 + CC_GAP;
    const int count = RetroAch_Count();
    if (count == 0) {
        const bool loading = on && RetroAch_Status() == kRaOnline;
        char message[64];
        RetroAch_Message(message, sizeof(message));
        CTextCentered(s, s->w / 2, (y + bottom) / 2 - 8, CC_DIM,
                      loading && !message[0] ? "LOADING THE ACHIEVEMENTS..." : "NO ACHIEVEMENTS TO SHOW");
        if (!loggedIn) CTextCentered(s, s->w / 2, (y + bottom) / 2 + 4, CC_FAINT, "TAP ACCOUNT TO LOG IN");
        return;
    }
    const int pages = (count + RA_PER_PAGE - 1) / RA_PER_PAGE;
    int page = sRaPage;
    if (page >= pages) page = sRaPage = pages - 1;
    if (page < 0) page = sRaPage = 0;
    snprintf(buf, sizeof(buf), "%d/%d  %u/%u %s", RetroAch_UnlockedCount(), count, (unsigned)RetroAch_Points(true),
             (unsigned)RetroAch_Points(false), Port_Text_Tr("PTS"));
    CText(s, CC_MARGIN + 1, y + 2, CC_GOOD, buf);
    snprintf(buf, sizeof(buf), "%s %d/%d", Port_Text_Tr("PAGE"), page + 1, pages);
    CText(s, CC_MARGIN + 1, y + 12, CC_FAINT, buf);
    static const char* const kSorts[kRaSortCount] = { "DEFAULT", "TITLE", "POINTS", "RECENT" };
    const int32_t pageX = s->w - CC_MARGIN - 2 * 26 - CC_GAP;
    CButton(s, tl, pageX, y, 26, 20, "<", page > 0 ? CC_TEXT : CC_FAINT, SS_ACT_RETRO, RA_CMD_PREV);
    CButton(s, tl, pageX + 26 + CC_GAP, y, 26, 20, ">", page + 1 < pages ? CC_TEXT : CC_FAINT, SS_ACT_RETRO,
            RA_CMD_NEXT);
    const int32_t dirX = pageX - 8 - 20;
    CButton(s, tl, dirX, y, 20, 20, "", CC_TEXT, SS_ACT_RETRO, RA_CMD_DIR);
    for (int row = 0; row < 4; row++) { /* a chevron: down = descending */
        const int32_t cw = 1 + 2 * (RetroAch_Descending() ? 3 - row : row);
        FillRect(s, dirX + 10 - cw / 2, y + 6 + row * 2, dirX + 10 - cw / 2 + cw, y + 8 + row * 2, CC_ACCENT);
    }
    CButton(s, tl, dirX - CC_GAP - 56, y, 56, 20, kSorts[RetroAch_Sort()], CC_ACCENT, SS_ACT_RETRO, RA_CMD_SORT);

    /* The cards. */
    y += 20 + CC_GAP;
    const int32_t cardH = (bottom - y - (RA_PER_PAGE - 1) * CC_GAP) / RA_PER_PAGE;
    const int32_t cardW = s->w - 2 * CC_MARGIN;
    for (int k = 0; k < RA_PER_PAGE; ++k) {
        RaAchievement a;
        if (!RetroAch_CopyAt(page * RA_PER_PAGE + k, &a)) break;
        const int32_t cy = y + k * (cardH + CC_GAP);
        sCcSeed = 0x9E3779B9u * (uint32_t)(k + 1);
        CBox(s, CC_MARGIN, cy, cardW, cardH, CC_CELL, a.unlocked ? CC_GOOD : CC_CELL_EDGE);
        const int32_t by = cy + (cardH - kRaBadgeSmall) / 2;
        RaBadge(s, CC_MARGIN + 3, by, kRaBadgeSmall, &a);
        const int32_t tx = CC_MARGIN + 3 + kRaBadgeSmall + 6;
        const int chars = (CC_MARGIN + cardW - 20 - tx) / kUiAdvance;
        CTextRaw(s, tx, cy + cardH / 2 - 9, a.unlocked ? CC_GOOD : CC_TEXT, a.title, chars);
        char when[24];
        if (a.unlocked) RaWhen(a.unlock_time, when, sizeof(when));
        snprintf(buf, sizeof(buf), "%u %s%s%s", (unsigned)a.points, Port_Text_Tr("PTS"), a.unlocked && when[0] ? "  " : "",
                 a.unlocked ? when : "");
        CText(s, tx, cy + cardH / 2 + 2, a.unlocked ? CC_DIM : CC_FAINT, buf);
        RaTypeIcon(s, CC_MARGIN + cardW - 16, cy + (cardH - 12) / 2, a.type, !a.unlocked);
        AddTarget(tl, (float)CC_MARGIN, (float)cy, (float)(CC_MARGIN + cardW), (float)(cy + cardH), SS_ACT_RETRO,
                  (uint8_t)(RA_CMD_CARD0 + k));
    }
}

static void Compact_PaintRaDetail(const SSurf* s, TargetList* tl, uint32_t id) {
    RaAchievement a;
    bool found = false;
    for (int i = 0; !found && RetroAch_CopyAt(i, &a); ++i) found = a.id == id;
    if (!found) { /* the list went away (logged out, switched off) */
        sRaOpenId = 0;
        Compact_PaintRaList(s, tl);
        return;
    }
    const int32_t top = CcContentTop() + 2, bottom = CcContentBottom(s->h) - CC_MARGIN;
    const int32_t frame = kRaBadgeBig + 4;
    CBox(s, CC_MARGIN + 2, top + 2, frame, frame, CC_CELL, a.unlocked ? CC_GOOD : CC_CELL_EDGE);
    RaBadge(s, CC_MARGIN + 4, top + 4, kRaBadgeBig, &a);
    const int32_t tx = CC_MARGIN + 2 + frame + 8;
    int32_t y = top + 4;
    const int lines = CTextWrapped(s, tx, y, (s->w - CC_MARGIN - tx) / kUiAdvance, 3, 10, CC_ACCENT, a.title);
    y += lines * 10 + 4;
    char buf[48];
    snprintf(buf, sizeof(buf), "%u %s", (unsigned)a.points, Port_Text_Tr("POINTS"));
    CText(s, tx, y, CC_GOOD, buf);
    y += 11;
    CText(s, tx, y, a.unlocked ? CC_GOOD : CC_DIM, a.unlocked ? "UNLOCKED" : "LOCKED");
    y += 11;
    if (a.unlocked) {
        RaWhen(a.unlock_time, buf, sizeof(buf));
        CText(s, tx, y, CC_DIM, buf);
        y += 11;
    }
    if (a.type != kRaTypeStandard) {
        RaTypeIcon(s, tx, y, a.type, false);
        CText(s, tx + 16, y + 3, RaTypeColor(a.type), RaTypeName(a.type));
    }
    y = top + frame + 10;
    if (y < top + 4 + lines * 10 + 60) y = top + 4 + lines * 10 + 60;
    const int32_t backY = bottom - 22;
    CTextWrapped(s, CC_MARGIN + 3, y, (s->w - 2 * CC_MARGIN - 6) / kUiAdvance, (backY - y - 4) / 10, 10, CC_TEXT,
                 a.description);
    CButton(s, tl, (s->w - 88) / 2, backY, 88, 22, "BACK", CC_TEXT, SS_ACT_RETRO, RA_CMD_BACK);
}

static void Compact_PaintRetroAch(const SSurf* s, TargetList* tl) {
    CBackdrop(s, 0, CcContentTop(), s->w, CcContentBottom(s->h));
    sRaPaintedVersion = RetroAch_Version();
    const uint32_t id = sRaOpenId;
    if (id) Compact_PaintRaDetail(s, tl, id);
    else Compact_PaintRaList(s, tl);
}

/* Repaint when anything retro_ach.c shows changed (a badge arriving too), or while the
 * LOG OUT confirmation runs out. */
static int Compact_RetroAchNeedsPaint(void) {
    return RetroAch_Version() != sRaPaintedVersion ||
           (sRaArmed && (int32_t)(sCompactTick - sRaArmedAt) < STATES_ARM_TICKS + 2);
}

/* SS_ACT_RETRO taps (main thread). */
static void Compact_RetroAchCommand(int cmd) {
    if (cmd >= RA_CMD_CARD0 && cmd < RA_CMD_CARD0 + RA_PER_PAGE) {
        RaAchievement a;
        if (RetroAch_CopyAt(sRaPage * RA_PER_PAGE + (cmd - RA_CMD_CARD0), &a)) sRaOpenId = a.id;
        return;
    }
    if (cmd != RA_CMD_ACCOUNT) sRaArmed = 0;
    switch (cmd) {
        case RA_CMD_ACCOUNT:
            if (!RetroAch_LoggedIn()) {
                RetroAch_PromptLogin(); /* the system keyboard, over both screens */
            } else if (!Compact_RaArmed(cmd)) {
                sRaArmed = cmd; /* LOG OUT needs a second tap */
                sRaArmedAt = sCompactTick;
            } else {
                sRaArmed = 0;
                RetroAch_Logout();
                sRaOpenId = 0;
            }
            break;
        case RA_CMD_ENABLE: RetroAch_SetEnabled(!RetroAch_Enabled()); break;
        case RA_CMD_NOTIFY: RetroAch_SetNotifyTop(!RetroAch_NotifyTop()); break;
        case RA_CMD_SOUND: RetroAch_SetSound(!RetroAch_Sound()); break;
        case RA_CMD_PREVIEW: RetroAch_ShowPreview(); break;
        case RA_CMD_SORT:
            RetroAch_SetSort((RaSort)((RetroAch_Sort() + 1) % kRaSortCount), RetroAch_Descending());
            sRaPage = 0; /* the old page means nothing in a new order */
            break;
        case RA_CMD_DIR:
            RetroAch_SetSort(RetroAch_Sort(), !RetroAch_Descending());
            sRaPage = 0;
            break;
        case RA_CMD_PREV:
            if (sRaPage > 0) --sRaPage;
            break;
        case RA_CMD_NEXT: ++sRaPage; break;
        case RA_CMD_BACK: sRaOpenId = 0; break;
        default: break;
    }
    ++sRaPaintedVersion; /* answer the tap at once */
}

/* The unlock notice on this screen (NOTICE = BOTTOM), over the tab bar on any tab, for as
 * long as RetroAch_Toast says. */
static int Compact_RaToastNeedsPaint(void) {
    return (!RetroAch_NotifyTop() && RetroAch_Toast(NULL)) || sRaToastOnScreen;
}

static void Compact_PaintRaToast(const SSurf* s) {
    RaAchievement a;
    sRaToastOnScreen = (uint8_t)(!RetroAch_NotifyTop() && RetroAch_Toast(&a));
    if (!sRaToastOnScreen) return;
    const int32_t w = s->w - 8, h = 40, x = 4, y = sCcTabsBottom ? s->h - h - 2 : 2;
    CWindow(s, x, y, w, h, CC_BAR, CC_GOOD);
    const uint32_t* badge = RetroAch_Badge(a.badge, kRaBadgeSmall);
    int32_t tx = x + 10;
    if (badge) {
        RaBadge(s, x + 7, y + 6, kRaBadgeSmall, &a);
        tx = x + 7 + kRaBadgeSmall + 6;
    }
    CText(s, tx, y + 9, CC_GOOD, "ACHIEVEMENT UNLOCKED");
    char points[16];
    snprintf(points, sizeof(points), " (+%u)", (unsigned)a.points);
    const int chars = (x + w - 8 - tx) / kUiAdvance - (int)strlen(points);
    const int32_t end = tx + CTextRaw(s, tx, y + 23, CC_BAR_TEXT, a.title, chars);
    CTextRaw(s, end, y + 23, CC_WARN, points, 16);
}
