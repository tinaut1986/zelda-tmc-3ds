/* The X and Y item buttons' tiles, written into OBJ VRAM only while the top
 * screen renders (port/port_hud_xy.h, PLAN P2.6). */

#include "port_fuse_label.h"
#include "port_hud_xy.h"
#include "global.h"
#include "vram.h"
#include "port_gba_mem.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* src/ui.c: the HUD's ammo digits, 8 words a tile (tens 0-9, then ones 0-9). */
extern u32 gUnk_085C4620[];

enum {
    OAM_ENTRIES = 128,
    MAX_OBJS = 32,
    OBJ_VRAM = 0x10000,
    BUTTON_TILE = 0x100, /* the A bubble, sprite 505 frame 0 (gfx group 16) */
};

typedef struct {
    uint8_t index;
    uint16_t attr[3];
} HudXYObj;

typedef struct {
    HudXYObj objs[MAX_OBJS];
    unsigned objCount;
    bool bubble[PORT_HUD_XY_SLOTS];
    const uint8_t* iconTiles[PORT_HUD_XY_ICON_SLOTS];
    uint8_t iconCount[PORT_HUD_XY_ICON_SLOTS];
    int ammo[PORT_HUD_XY_ICON_SLOTS];
    bool layer; /* the L layer's icons are in use too */
    bool shoulder, lit;
    uint16_t pieces[4][4]; /* the game's R, as it would be in OAM */
    unsigned pieceCount;
    const uint8_t* label;
} HudXYFrame;

static HudXYFrame sDrawing;   /* the sprites being drawn this tick */
static HudXYFrame sCommitted; /* the ones in OAM now */

enum { TILE_END = PORT_HUD_XY_TILE_FIRST + PORT_HUD_XY_TILE_COUNT };
static uint8_t sSavedVram[(TILE_END - PORT_HUD_XY_LAYER_TILE_FIRST) * 32u];

static unsigned FirstTile(void) {
    return sCommitted.layer || sCommitted.label != NULL ? PORT_HUD_XY_LAYER_TILE_FIRST
           : sCommitted.shoulder                        ? PORT_HUD_XY_SHOULDER_TILE
                                                        : PORT_HUD_XY_TILE_FIRST;
}
static uint16_t sSavedAttr0[MAX_OBJS];
/* The first tile written this render (TILE_END: none, all of it is hidden); objects with tiles before it are hidden. */
static unsigned sWrittenFirst;
static bool sRendering;

void Port_HudXY_BeginFrame(void) {
    memset(&sDrawing, 0, sizeof(sDrawing));
}

static void AddObjs(unsigned first, unsigned end) {
    for (unsigned i = first; i < end && i < OAM_ENTRIES && sDrawing.objCount < MAX_OBJS; ++i) {
        HudXYObj* obj = &sDrawing.objs[sDrawing.objCount++];
        const uint16_t* attr = (const uint16_t*)&gOAMControls.oam[i];
        obj->index = (uint8_t)i;
        obj->attr[0] = attr[0];
        obj->attr[1] = attr[1];
        obj->attr[2] = attr[2];
    }
}

void Port_HudXY_AddBubble(unsigned slot, unsigned first, unsigned end) {
    if (slot >= PORT_HUD_XY_SLOTS) return;
    sDrawing.bubble[slot] = true;
    AddObjs(first, end);
}

void Port_HudXY_AddIcon(unsigned slot, unsigned first, unsigned end, const void* tiles, unsigned numTiles,
                        int count) {
    if (slot >= PORT_HUD_XY_ICON_SLOTS || tiles == NULL || numTiles == 0 || numTiles > PORT_HUD_XY_ICON_MAX_TILES)
        return;
    if (slot >= PORT_HUD_XY_SLOTS) sDrawing.layer = true;
    sDrawing.iconTiles[slot] = (const uint8_t*)tiles;
    sDrawing.iconCount[slot] = (uint8_t)numTiles;
    sDrawing.ammo[slot] = count;
    AddObjs(first, end);
}

void Port_HudXY_AddShoulder(unsigned first, unsigned end, const void* pieces, unsigned count, bool lit) {
    if (count == 0 || count > 4) return;
    memcpy(sDrawing.pieces, pieces, count * sizeof(sDrawing.pieces[0]));
    sDrawing.pieceCount = count;
    sDrawing.shoulder = true;
    sDrawing.lit = lit;
    AddObjs(first, end);
}

void Port_HudXY_AddLabel(unsigned first, unsigned end, const uint8_t* pixels) {
    sDrawing.label = pixels;
    AddObjs(first, end);
}

void Port_HudXY_CommitOam(void) {
    sCommitted = sDrawing;
}

/* ---- the tiles ---- */

static unsigned GetPixel(const uint8_t* tiles, int x, int y) {
    const uint8_t b = tiles[((y >> 3) * 2 + (x >> 3)) * 32 + (y & 7) * 4 + ((x & 7) >> 1)];
    return (x & 1) ? b >> 4 : b & 15u;
}

static void SetPixel(uint8_t* tiles, int x, int y, unsigned c) {
    uint8_t* b = &tiles[((y >> 3) * 2 + (x >> 3)) * 32 + (y & 7) * 4 + ((x & 7) >> 1)];
    *b = (x & 1) ? (uint8_t)((*b & 0x0f) | (c << 4)) : (uint8_t)((*b & 0xf0) | c);
}

/* The letter of the A bubble sits in columns 7-10, rows 6-10 (4x5, drawn in the
 * outline colour on the face colour). X and Y in the same hand. */
static const char* const kLetters[PORT_HUD_XY_SLOTS][5] = {
    { "#..#", "#..#", ".##.", "#..#", "#..#" },
    { "#..#", "#..#", ".##.", ".##.", ".##." },
};

static void BuildBubble(uint8_t* out, unsigned slot) {
    memcpy(out, (const uint8_t*)gVram + OBJ_VRAM + BUTTON_TILE * 32u, 4u * 32u);
    const unsigned ink = GetPixel(out, 8, 6);  /* the top of the A */
    const unsigned face = GetPixel(out, 7, 5); /* just above it */
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 4; ++x)
            SetPixel(out, 7 + x, 6 + y, kLetters[slot][y][x] == '#' ? ink : face);
}

enum { SHOULDER_W = 24, SHOULDER_H = 16, LAMP = 9 /* yellow in the buttons' palette bank */ };

/* A 16 px tall picture, `stride` wide, into the tiles of an object `tilesWide` wide. */
static void PackPicture(uint8_t* out, const uint8_t* pixels, int stride, int width, int tilesWide) {
    memset(out, 0, (size_t)tilesWide * 2u * 32u);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < width; ++x) {
            uint8_t* b = &out[((y >> 3) * tilesWide + (x >> 3)) * 32 + (y & 7) * 4 + ((x & 7) >> 1)];
            *b |= (uint8_t)((x & 1) ? pixels[y * stride + x] << 4 : pixels[y * stride + x]);
        }
}

/* L: the R's picture mirrored, its letter replaced and its face lit while held
 * (the bottom screen's CShoulderL does the same). */
static void BuildShoulder(uint8_t* out) {
    static const char* const kL[5] = { "#...", "#...", "#...", "#...", "####" };
    static const uint8_t kW[3][4] = { { 8, 16, 32, 64 }, { 16, 32, 32, 64 }, { 8, 8, 16, 32 } };
    static const uint8_t kH[3][4] = { { 8, 16, 32, 64 }, { 8, 8, 16, 32 }, { 16, 32, 32, 64 } };
    uint8_t r[SHOULDER_H][SHOULDER_W] = { { 0 } }, l[SHOULDER_H][SHOULDER_W];
    const uint8_t* bubble = (const uint8_t*)gVram + OBJ_VRAM + BUTTON_TILE * 32u;
    const unsigned ink = GetPixel(bubble, 8, 6);
    int left = 512, top = 256;
    for (unsigned i = 0; i < sCommitted.pieceCount; ++i) {
        const uint16_t* p = sCommitted.pieces[i];
        if ((p[1] & 0x1ff) < left) left = p[1] & 0x1ff;
        if ((p[0] & 0xff) < top) top = p[0] & 0xff;
    }
    for (unsigned i = 0; i < sCommitted.pieceCount; ++i) {
        const uint16_t* p = sCommitted.pieces[i];
        const unsigned shape = p[0] >> 14, size = p[1] >> 14;
        if (shape == 3) continue;
        const int w = kW[shape][size], h = kH[shape][size], ox = (p[1] & 0x1ff) - left, oy = (p[0] & 0xff) - top;
        const uint8_t* tiles = (const uint8_t*)gVram + OBJ_VRAM + (p[2] & 0x3ffu) * 32u;
        for (int y = 0; y < h && oy + y < SHOULDER_H; ++y)
            for (int x = 0; x < w && ox + x < SHOULDER_W; ++x) {
                const uint8_t b = tiles[((y >> 3) * (w >> 3) + (x >> 3)) * 32 + (y & 7) * 4 + ((x & 7) >> 1)];
                const uint8_t c = (x & 1) ? b >> 4 : b & 15u;
                if (c != 0) r[oy + y][ox + x] = c;
            }
    }
    const uint8_t face = r[6][8], soft = r[4][8];
    for (int y = 0; y < SHOULDER_H; ++y)
        for (int x = 0; x < SHOULDER_W; ++x) {
            uint8_t c = r[y][x];
            if (x >= 16 && x < 20 && y >= 7 && y < 12) c = face; /* the R */
            /* Only the face lights up, not the outline's corners in its colour: those touch no face. */
            if (sCommitted.lit && c == face && x > 0 && x < SHOULDER_W - 1) {
                const uint8_t a = r[y][x - 1], b = r[y][x + 1];
                if (a == face || b == face || (a == soft && b == soft) || (y >= 6 && x >= 16 && x < 21)) c = LAMP;
            }
            l[y][SHOULDER_W - 1 - x] = c;
        }
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 4; ++x)
            if (kL[y][x] == '#') l[6 + y][5 + x] = (uint8_t)ink;
    PackPicture(out, &l[0][0], SHOULDER_W, SHOULDER_W, 4);
}

static bool OamCommitted(void) {
    if (sCommitted.objCount == 0) return false;
    for (unsigned i = 0; i < sCommitted.objCount; ++i) {
        const HudXYObj* obj = &sCommitted.objs[i];
        const uint16_t* attr = &gOamMem[obj->index * 4u];
        if (attr[0] != obj->attr[0] || attr[1] != obj->attr[1] || attr[2] != obj->attr[2]) return false;
    }
    return true;
}

static bool IsOurs(unsigned index) {
    for (unsigned i = 0; i < sCommitted.objCount; ++i)
        if (sCommitted.objs[i].index == index) return true;
    return false;
}

/* Does any other sprite in OAM use the tiles we are about to write? */
static bool OthersUseTilesFrom(unsigned first) {
    static const uint8_t widths[3][4] = { { 8, 16, 32, 64 }, { 16, 32, 32, 64 }, { 8, 8, 16, 32 } };
    static const uint8_t heights[3][4] = { { 8, 16, 32, 64 }, { 8, 8, 16, 32 }, { 16, 32, 32, 64 } };
    const bool oneD = (gIoMem[0] & 0x40u) != 0; /* DISPCNT OBJ 1D mapping */
    for (unsigned i = 0; i < OAM_ENTRIES; ++i) {
        if (IsOurs(i)) continue;
        const uint16_t attr0 = gOamMem[i * 4u], attr1 = gOamMem[i * 4u + 1u], attr2 = gOamMem[i * 4u + 2u];
        if ((attr0 & 0x300u) == 0x200u) continue; /* disabled */
        const unsigned shape = attr0 >> 14, size = attr1 >> 14;
        if (shape >= 3u) continue;
        const unsigned scale = (attr0 & 0x2000u) ? 2u : 1u;
        const unsigned w = widths[shape][size] / 8u, h = heights[shape][size] / 8u;
        const unsigned base = attr2 & 0x3ffu;
        for (unsigned r = 0; r < h; ++r) {
            const unsigned rowStart = oneD ? base + r * w * scale : base + r * 32u;
            const unsigned rowEnd = rowStart + w * scale;
            if (rowStart < TILE_END && rowEnd > first)
                return true;
        }
    }
    return false;
}

void Port_HudXY_BeginRender(void) {
    sRendering = false;
    if (!OamCommitted()) return;
    /* A crowded scene took the top of OBJ VRAM: skip L (its label, its layer's icons) this frame, or X/Y too. */
    sWrittenFirst = FirstTile();
    if (OthersUseTilesFrom(sWrittenFirst))
        sWrittenFirst = sWrittenFirst < PORT_HUD_XY_TILE_FIRST && !OthersUseTilesFrom(PORT_HUD_XY_TILE_FIRST)
                            ? PORT_HUD_XY_TILE_FIRST
                            : TILE_END;
    for (unsigned i = 0; i < sCommitted.objCount; ++i) {
        uint16_t* attr0 = &gOamMem[sCommitted.objs[i].index * 4u];
        sSavedAttr0[i] = *attr0;
        if ((sCommitted.objs[i].attr[2] & 0x3ffu) < sWrittenFirst)
            *attr0 = 0x2A0; /* what CopyOAM writes into an unused entry */
    }
    sRendering = true;
    if (sWrittenFirst == TILE_END) return;
    memcpy(sSavedVram, (uint8_t*)gVram + OBJ_VRAM + sWrittenFirst * 32u, (TILE_END - sWrittenFirst) * 32u);
    const bool extras = sWrittenFirst < PORT_HUD_XY_TILE_FIRST;
    if (extras && sCommitted.shoulder) BuildShoulder((uint8_t*)gVram + OBJ_VRAM + PORT_HUD_XY_SHOULDER_TILE * 32u);
    if (extras && sCommitted.label != NULL) {
        uint8_t* tiles = (uint8_t*)gVram + OBJ_VRAM + PORT_HUD_XY_LABEL_TILE * 32u;
        PackPicture(tiles, sCommitted.label, PORT_FUSE_LABEL_W, 32, 4);
        PackPicture(tiles + 8u * 32u, sCommitted.label + 32, PORT_FUSE_LABEL_W, 16, 2);
    }
    for (unsigned slot = 0; slot < (extras ? PORT_HUD_XY_ICON_SLOTS : PORT_HUD_XY_SLOTS); ++slot) {
        if (slot < PORT_HUD_XY_SLOTS && sCommitted.bubble[slot])
            BuildBubble((uint8_t*)gVram + OBJ_VRAM + PORT_HUD_XY_BUBBLE_TILE(slot) * 32u, slot);
        if (sCommitted.iconTiles[slot] != NULL) {
            uint8_t* icon = (uint8_t*)gVram + OBJ_VRAM + PORT_HUD_XY_ICON_TILE(slot) * 32u;
            memcpy(icon, sCommitted.iconTiles[slot], sCommitted.iconCount[slot] * 32u);
            const int count = sCommitted.ammo[slot];
            if (count >= 0 && sCommitted.iconCount[slot] >= 2) {
                unsigned tens = (unsigned)count / 10u;
                if (tens > 9u) tens = 9u;
                memcpy(icon, gUnk_085C4620 + tens * 8u, 32u);
                memcpy(icon + 32, gUnk_085C4620 + ((unsigned)count % 10u + 10u) * 8u, 32u);
            }
        }
    }
}

void Port_HudXY_EndRender(void) {
    if (!sRendering) return;
    memcpy((uint8_t*)gVram + OBJ_VRAM + sWrittenFirst * 32u, sSavedVram, (TILE_END - sWrittenFirst) * 32u);
    for (unsigned i = 0; i < sCommitted.objCount; ++i)
        gOamMem[sCommitted.objs[i].index * 4u] = sSavedAttr0[i];
    sRendering = false;
}
