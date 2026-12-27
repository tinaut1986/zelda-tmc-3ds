#pragma once
/* The graphics the web guide's page draws with (web_guide_3ds.c), taken from the loaded ROM: the pieces of a room's
 * picture as the game stores them (the browser unpacks and paints them) and the items' icons. Only reads ROM data,
 * which never changes once the game runs, so any thread may call it. */
#include <stdbool.h>
#include <stdint.h>

enum {
    WEB_GUIDE_PARTS = 72,            /* the most: the Minish village's zones, 5 x (8 tiles + 3 palettes) and their marks */
    WEB_GUIDE_ICON_SIZE = 24,
    WEB_GUIDE_KINSTONES = 128,       /* icons before this: the item of that number; from it on, the kinstone pieces */
    WEB_GUIDE_KINSTONE_FIRST = 101,  /* the first piece's number in the game */
    WEB_GUIDE_LINK = WEB_GUIDE_KINSTONES + 18, /* Link's face, his marker on the pause map */
    WEB_GUIDE_MARKS,                 /* from it on, the marks of the pause map: its sprites 0x5B to 0x73 */
    WEB_GUIDE_MARK_FIRST = 0x5B,
    WEB_GUIDE_MARK_LAST = 0x73,
    WEB_GUIDE_ICONS = WEB_GUIDE_MARKS + WEB_GUIDE_MARK_LAST - WEB_GUIDE_MARK_FIRST + 1,
    WEB_GUIDE_MARKS_MAX = 16 + 8 + 91
};

/* One piece: where the GBA would load it (0x05000000 on: palettes), the bytes it holds once unpacked, and the bytes
 * as stored. packed: LZ77, as the GBA's BIOS reads it. */
typedef struct {
    const uint8_t* data;
    uint32_t dest, size, stored;
    bool packed;
} WebGuidePart;

typedef enum {
    WEB_GUIDE_ROOM_MAP, /* index: the room. Its header (dest 0), then its metatile maps */
    WEB_GUIDE_TILE_SET, /* index: the room header's tile set. Tiles and palettes */
    WEB_GUIDE_METATILES, /* no index: the area's. What tiles each metatile is made of */
    /* No index. The tiles the town and the Minish village load by where Link is: the regions (dest 0, u16: set, x, y,
     * width, height; 0xFF ends each list), then each set: a mark with no bytes (dest 1 + the set) and its pieces. */
    WEB_GUIDE_ZONES,
    WEB_GUIDE_COMMON, /* no area or index. The palettes every room starts from (LoadGfxGroups) */
    /* No area or index. The tree object that hides a Minish hole: its tiles, its palette and its piece as the ROM
     * has it (dest 0: count, then x, y, shape|size|flips, tile). */
    WEB_GUIDE_TREE
} WebGuideGfx;

/* The number of pieces, 0 when the ROM has no such data. */
unsigned WebGuideRom_Parts(WebGuideGfx what, unsigned area, unsigned index, WebGuidePart out[WEB_GUIDE_PARTS]);
/* An icon centred in its square, RGBA5551 (red in the high bits); all 0 when there is none. Not reentrant. */
void WebGuideRom_Icon(unsigned index, uint16_t out[WEB_GUIDE_ICON_SIZE * WEB_GUIDE_ICON_SIZE]);
/* What the game's map marks: where the story goes next (index: the bit in gSave.map_hints), the wind crests (the bit in
 * the top byte of gSave.windcrests) and what a kinstone fusion opened (the fusion). x and y as the rooms' headers. */
typedef enum { WEB_GUIDE_MARK_HINT, WEB_GUIDE_MARK_CREST, WEB_GUIDE_MARK_FUSION } WebGuideMarkKind;
typedef struct {
    uint8_t kind, index, sprite; /* sprite: WEB_GUIDE_MARK_FIRST to LAST, 0 for the crests */
    uint16_t x, y;
} WebGuideMark;
unsigned WebGuideRom_Marks(WebGuideMark out[WEB_GUIDE_MARKS_MAX]);
/* "usa" or "eu": which list of places goes with the ROM. */
const char* WebGuideRom_Region(void);
