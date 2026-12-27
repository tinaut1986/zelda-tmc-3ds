#include "web_guide_rom_3ds.h"

#include "area.h"
#include "definitions.h"
#include "gba/syscall.h"
#include "item_ids.h"
#include "kinstone.h"
#include "object.h"
#include "port_config.h"
#include "port_rom.h"
#include "room.h"
#include "sprite.h"
#include "subtask.h"

#include <string.h>

enum {
    ROM_BASE = 0x08000000,
    AREAS = 0x90,
    ROOMS = 64,
    ROOM_HEADER = 10, /* map_x, map_y, width, height, tileSet_id */
    DEFINITION = 12,  /* MapDataDefinition as the ROM packs it: src, dest, size */
    CHAIN_MAX = 16,
};
#define TOP_BIT 0x80000000u /* MAP_MULTIPLE in src, MAP_COMPRESSED in size */

/* Every offset is checked: the tables hold an empty entry for each area or room that does not exist. */
static bool Has(uint32_t offset, uint32_t bytes) {
    return gRomData != NULL && offset != 0 && offset < gRomSize && bytes <= gRomSize - offset;
}

static uint32_t Word(uint32_t offset) {
    uint32_t v = 0;
    if (Has(offset, 4)) memcpy(&v, gRomData + offset, 4);
    return v;
}

static uint32_t Pointer(uint32_t offset) {
    const uint32_t v = Word(offset);
    return v > ROM_BASE && v - ROM_BASE < gRomSize ? v - ROM_BASE : 0;
}

/* How many bytes LZ77 data takes in the ROM; 0 if it runs out of it. */
static uint32_t PackedBytes(uint32_t offset, uint32_t* unpacked) {
    if (!Has(offset, 4) || gRomData[offset] != 0x10) return 0;
    const uint32_t total = Word(offset) >> 8;
    const uint8_t* const start = gRomData + offset;
    const uint8_t* const end = gRomData + gRomSize;
    const uint8_t* p = start + 4;
    for (uint32_t done = 0; done < total;) {
        if (end - p < 17) return 0;
        const unsigned flags = *p++;
        for (unsigned bit = 0x80; bit != 0 && done < total; bit >>= 1) {
            if (flags & bit) {
                done += (p[0] >> 4) + 3u;
                p += 2;
            } else {
                done++;
                p++;
            }
        }
    }
    *unpacked = total;
    return (uint32_t)(p - start);
}

static bool Add(WebGuidePart* out, unsigned* n, uint32_t offset, uint32_t dest, uint32_t size, bool packed) {
    if (*n >= WEB_GUIDE_PARTS) return false;
    uint32_t stored = size;
    if (packed) stored = PackedBytes(offset, &size);
    if (stored == 0 || !Has(offset, stored)) return false;
    out[(*n)++] = (WebGuidePart){ gRomData + offset, dest, size, stored, packed };
    return true;
}

/* LoadPaletteGroup's entries (src/common.c), background palettes only. */
static bool AddPalettes(WebGuidePart* out, unsigned* n, uint32_t group) {
    if (group >= gRomOffsets->paletteGroupsCount) return false;
    uint32_t entry = Pointer(gRomOffsets->paletteGroups + group * 4);
    for (unsigned i = 0; entry != 0 && i < CHAIN_MAX; ++i, entry += 4) {
        const uint32_t v = Word(entry), first = (v >> 16) & 0xFF;
        uint32_t count = (v >> 24) & 0xF;
        if (count == 0) count = 16;
        if (first < 16) {
            if (count > 16 - first) count = 16 - first;
            if (!Add(out, n, gRomOffsets->gfxAndPalettes + (v & 0xFFFF) * 32, 0x05000000u + first * 32, count * 32, false))
                return false;
        }
        if ((v & TOP_BIT) == 0) return true;
    }
    return false;
}

/* src/manager/hyruleTownTileSetManager.c and minishVillageTileSetManager.c, for port/port_zone_tiles.c. */
extern const u16* Port_HyruleTownZoneRegions(u32 slot);
extern void Port_HyruleTownZoneGfx(u32 group, const u8** src1, u32* dest1, const u8** src2, u32* dest2);
extern const u16* Port_MinishVillageZoneRegions(void);
extern const u32* Port_MinishVillageZoneGfx(u32 set);
extern u32 Port_MinishVillageZonePaletteGroup(u32 set);

static void AddRegions(WebGuidePart* out, unsigned* n, const u16* regions) {
    unsigned count = 0;
    while (regions[count] != 0xFF) count += 5;
    const uint32_t bytes = (count + 1) * sizeof(u16);
    out[(*n)++] = (WebGuidePart){ (const uint8_t*)regions, 0, bytes, bytes, false };
}

static unsigned Zones(unsigned area, WebGuidePart* out) {
    enum { CHUNK = 0x1000 };
    static const uint8_t nothing;
    unsigned n = 0;
    if (area == AREA_HYRULE_TOWN) {
        if (gRoomControls.area == AREA_FESTIVAL_TOWN) return 0; /* the tables are then the festival's */
        for (unsigned slot = 0; slot < 3; ++slot) AddRegions(out, &n, Port_HyruleTownZoneRegions(slot));
        for (unsigned set = 0; set < 6; ++set) {
            const u8 *a, *b;
            u32 toA, toB;
            Port_HyruleTownZoneGfx(set, &a, &toA, &b, &toB);
            out[n++] = (WebGuidePart){ &nothing, 1 + set, 0, 0, false };
            if (!Add(out, &n, (uint32_t)(a - gRomData), toA, CHUNK, false) ||
                !Add(out, &n, (uint32_t)(b - gRomData), toB, CHUNK, false)) return 0;
        }
    } else if (area == AREA_MINISH_VILLAGE) {
        AddRegions(out, &n, Port_MinishVillageZoneRegions());
        for (unsigned set = 0; set < 5; ++set) {
            const u32* gfx = Port_MinishVillageZoneGfx(set);
            out[n++] = (WebGuidePart){ &nothing, 1 + set, 0, 0, false };
            for (unsigned i = 0; i < 16; i += 2)
                if (!Add(out, &n, gRomOffsets->gfxAndPalettes + gfx[i], gfx[i + 1], CHUNK, false)) return 0;
            if (!AddPalettes(out, &n, Port_MinishVillageZonePaletteGroup(set))) return 0;
        }
    }
    return n;
}

/* Port helpers over ROM data (src/common.c). */
extern const u8* Port_GetRawPaletteGroupBankData(u32 group, u32 destPaletteNum, u32* outNumColors);
extern void* sub_080AD8F0(u32 sprite, u32 frame);
extern const ObjectDefinition gObjectDefinitions[];
extern const ObjectDefinition gObjectDefinitions_eu[];
extern u32 gFixedTypeGfxData[];

enum { FIELD_PALETTES = 11 }; /* what the game keeps in the first six OBJ palettes while playing */

static const ObjectDefinition* Definition(unsigned object) {
    return &(gRomRegion == ROM_REGION_EU ? gObjectDefinitions_eu : gObjectDefinitions)[object];
}

/* The tree over a Minish hole (TREE_HIDING_PORTAL, src/object/treeHidingPortal.c): its tiles, its palette and its
 * one piece: 64x64, not flipped, with a fixed object palette (0x31, src/affine.c). */
static unsigned Tree(WebGuidePart* out) {
    const ObjectDefinition* def = Definition(TREE_HIDING_PORTAL);
    if (def->bitfield.type != 1 || def->bitfield.gfx_type != 0) return 0;
    const uint32_t entry = gFixedTypeGfxData[def->bitfield.gfx];
    const u8* pieces = sub_080AD8F0(def->data.sprite.spriteIndex, 0);
    if (pieces == NULL || pieces[0] != 1 || (pieces[3] & 0xFD) != 0x31) return 0;
    u32 colours = 0;
    const u8* palette = Port_GetRawPaletteGroupBankData(FIELD_PALETTES, 16u + (pieces[5] >> 4), &colours);
    unsigned n = 0;
    if (palette == NULL || colours < 16 ||
        !Add(out, &n, gRomOffsets->gfxAndPalettes + (entry & 0xFFFFFC), 0x06010000u, ((entry >> 24) & 0x7F) * 0x200,
             (entry & 1) != 0)) return 0;
    out[n++] = (WebGuidePart){ palette, 0x05000000u, 32, 32, false };
    out[n++] = (WebGuidePart){ pieces, 0, 6, 6, false };
    return n;
}

unsigned WebGuideRom_Parts(WebGuideGfx what, unsigned area, unsigned index, WebGuidePart out[WEB_GUIDE_PARTS]) {
    if (gRomOffsets == NULL || area >= AREAS || index >= ROOMS) return 0;
    if (what == WEB_GUIDE_ZONES) return Zones(area, out);
    if (what == WEB_GUIDE_TREE) return Tree(out);
    unsigned n = 0;
    if (what == WEB_GUIDE_COMMON) return AddPalettes(out, &n, 11) && AddPalettes(out, &n, 12) ? n : 0;
    uint32_t chain = 0;
    if (what == WEB_GUIDE_METATILES) {
        chain = Pointer(gRomOffsets->areaTiles + area * 4);
    } else {
        /* The pointer lists have no length: the area's room headers, ended by 0xFFFF, say what exists. */
        uint32_t header = Pointer(gRomOffsets->areaRoomHeaders + area * 4);
        bool exists = false;
        for (unsigned room = 0; header != 0 && room < ROOMS && (Word(header) & 0xFFFF) != 0xFFFF && !exists; ++room) {
            exists = index == (what == WEB_GUIDE_ROOM_MAP ? room : Word(header + 8) & 0xFFFF);
            if (exists && what == WEB_GUIDE_ROOM_MAP) Add(out, &n, header, 0, ROOM_HEADER, false);
            header += ROOM_HEADER;
        }
        const uint32_t list = Pointer((what == WEB_GUIDE_ROOM_MAP ? gRomOffsets->areaRoomMaps : gRomOffsets->areaTileSets) +
                                      area * 4);
        if (exists && list != 0) chain = Pointer(list + index * 4);
    }
    for (unsigned i = 0; chain != 0 && i < CHAIN_MAX; ++i, chain += DEFINITION) {
        const uint32_t src = Word(chain), dest = Word(chain + 4), size = Word(chain + 8);
        const bool ok = dest == 0 ? AddPalettes(out, &n, src & 0xFFFF)
                                  : Add(out, &n, gRomOffsets->mapDataBase + (src & ~TOP_BIT), dest, size & ~TOP_BIT,
                                        (size & TOP_BIT) != 0);
        if (!ok) return 0;
        if ((src & TOP_BIT) == 0) return n;
    }
    return 0;
}

/* ---- icons ---- */

/* Port helpers over ROM data (src/common.c, src/affine.c, port_asset_stubs_3ds.c). */
extern const u8* Port_GetRawGfxSpanForVramLang(u32 group, u32 vramAddr, u32 numBytes, u32 saveLanguage);
extern u32 Port_GetKinstonePieceTiles(u32 gfxOffset, u8* out, u32 outBytes);
extern const u8* Port_GetSpriteAnimationData(u16 spriteIndex, u32 animIndex);
extern const u8* Port_GetDirectSpriteFrame(u32 spriteIndex, u32 frameIndex, u32* outMaxPieces);
extern const KinstoneWorldEvent gKinstoneWorldEvents_eu[];

enum {
    TILE = 32,
    TILES_MAX = 1024,          /* bytes: the largest of the packed ones is 0x280 */
    SHEET_TILES = 32,
    CANVAS = 48,
    ORIGIN = 24,
    FIELD_OBJ_TILES = 23,      /* and the gfx group of the tiles always loaded */
    KINSTONE_PALETTES = 204,
    OWN_PALETTES = 0x16,       /* object palettes from here on are loaded for the object alone */
};

typedef struct {
    const u8* tiles;
    uint32_t bytes;
    uint16_t px[CANVAS * CANVAS];
    u8 unpacked[TILES_MAX];
} Canvas;

static uint16_t Colour(const u8* palette, unsigned index) {
    const unsigned c = palette[index * 2] | palette[index * 2 + 1] << 8; /* BGR555 */
    return (uint16_t)((c & 0x1F) << 11 | (c & 0x3E0) << 1 | ((c >> 10) & 0x1F) << 1 | 1);
}

static void Piece(Canvas* v, int x, int y, unsigned w, unsigned h, unsigned tile, const u8* palette, bool flipX,
                  bool flipY) {
    for (unsigned py = 0; py < h; ++py) {
        for (unsigned px = 0; px < w; ++px) {
            const uint32_t at = (tile + py / 8 * (w / 8) + px / 8) * TILE + py % 8 * 4 + px % 8 / 2;
            if (at >= v->bytes) continue;
            const unsigned index = (v->tiles[at] >> (px & 1 ? 4 : 0)) & 0xF;
            const int dx = x + (int)(flipX ? w - 1 - px : px), dy = y + (int)(flipY ? h - 1 - py : py);
            if (index != 0 && dx >= 0 && dx < CANVAS && dy >= 0 && dy < CANVAS)
                v->px[dy * CANVAS + dx] = Colour(palette, index);
        }
    }
}

/* The item as it lies on the ground (ItemOnGround, object 0): LoadObjectSprite's choice of tiles and palette
 * (src/objectUtils.c), the first frame of the animation numbered like the item. */
static void DrawItem(Canvas* v, unsigned item) {
    static const u8 kW[3][4] = { { 8, 16, 32, 64 }, { 16, 32, 32, 64 }, { 8, 8, 16, 32 } };
    static const u8 kH[3][4] = { { 8, 16, 32, 64 }, { 8, 8, 16, 32 }, { 16, 32, 32, 64 } };
    const ObjectDefinition* def = &Definition(GROUND_ITEM)->data.definition[item];
    if (def->bitfield.type == 0) return;
    const u16 sprite = def->data.sprite.spriteIndex;
    const SpritePtr* ptr = Port_GetSpritePtr(sprite);
    const u8* animation = Port_GetSpriteAnimationData(sprite, item);
    if (ptr == NULL || animation == NULL) return;
    const unsigned frame = animation[0];
    const u8* pieces = sub_080AD8F0(sprite, frame);
    if (pieces == NULL || pieces[0] > 8) return;

    if (def->bitfield.gfx_type == 1) { /* only these sheets have tiles of their own */
        if (ptr->frames == NULL || ptr->ptr == NULL) return;
        v->tiles = (const u8*)ptr->ptr + ptr->frames[frame].firstTileIndex * TILE;
        v->bytes = SHEET_TILES * TILE; /* a frame may use more than its numTiles */
    } else if (def->bitfield.gfx_type == 2) {
        v->bytes = 16 * TILE;
        v->tiles = Port_GetRawGfxSpanForVramLang(FIELD_OBJ_TILES, 0x06010000u + def->bitfield.gfx * TILE, v->bytes, 1);
    } else {
        const uint32_t entry = gFixedTypeGfxData[def->bitfield.gfx];
        const uint32_t at = gRomOffsets->gfxAndPalettes + (entry & 0xFFFFFC);
        v->tiles = Has(at, TILE) ? gRomData + at : NULL;
        v->bytes = ((entry >> 24) & 0x7F) * 16 * TILE;
        uint32_t size = 0;
        if (entry & 1) {
            v->tiles = PackedBytes(at, &size) != 0 && size <= TILES_MAX ? v->unpacked : NULL;
            v->bytes = size;
            if (v->tiles) LZ77UnCompWram(gRomData + at, v->unpacked);
        } else if (!Has(at, v->bytes)) {
            v->tiles = NULL;
        }
    }
    if (v->tiles == NULL) return;

    const unsigned id = def->data.sprite.paletteIndex;
    const u8* own = NULL;
    if (id >= OWN_PALETTES) {
        const uint32_t at = gRomOffsets->gfxAndPalettes + (Word(gRomOffsets->objPalettes + (id - OWN_PALETTES) * 4) & 0xFFFFFF);
        own = Has(at, 32) ? gRomData + at : NULL;
    }
    /* From the last piece to the first: the first one is on top. */
    for (int i = pieces[0] - 1; i >= 0; --i) {
        const u8* p = pieces + 1 + i * 5;
        const unsigned shape = p[2] >> 6, size = (p[2] >> 4) & 3;
        const bool absolute = (p[2] & 1) != 0;
        u32 colours = 0;
        const u8* palette = own != NULL && !absolute
                                ? own
                                : Port_GetRawPaletteGroupBankData(
                                      FIELD_PALETTES, 16u + (((p[4] >> 4) + (absolute ? 0 : id)) & 15u), &colours);
        if (shape == 3 || palette == NULL) continue;
        Piece(v, ORIGIN + (s8)p[0], ORIGIN + (s8)p[1], kW[shape][size], kH[shape][size],
              p[3] | (p[4] & 3u) << 8, palette, (p[2] & 4) != 0, (p[2] & 8) != 0);
    }
}

/* A kinstone piece as the bag shows it (sub_080A42E0, port_second_screen_quest.c): one 32x32 object. */
static void DrawKinstone(Canvas* v, unsigned id) {
    const KinstoneWorldEvent* event = &(gRomRegion == ROM_REGION_EU ? gKinstoneWorldEvents_eu : gKinstoneWorldEvents)[id];
    u32 colours = 0;
    const u8* palette = Port_GetRawPaletteGroupBankData(KINSTONE_PALETTES, 16u + (event->objPalette & 15u), &colours);
    v->tiles = v->unpacked;
    v->bytes = Port_GetKinstonePieceTiles(event->gfxOffsetPiece, v->unpacked, sizeof(v->unpacked));
    if (palette != NULL && v->bytes != 0) Piece(v, 8, 8, 32, 32, 0, palette, false, false);
}

/* A sprite of the pause map's own sheet: Link's face (sub_080A6378: frame 0x59) and the marks (GetMapHints and
 * GetRegionMarkers, port_second_screen_worldmap.c, which also explains the tile groups). */
static void DrawMapSprite(Canvas* v, unsigned number) {
    enum { REGION_MARKS = 0x64, REGION_TILES = 95 }; /* the enlarged region's marks have tiles of their own */
    static const u8 kTileGroups[] = { REGION_TILES, 94, 129, 86, 16, 23 }, kPaletteGroups[] = { 185, 181, 12, 11 };
    u32 pieces = 0, colours = 0;
    const u8* frame = Port_GetDirectSpriteFrame(gRomRegion == ROM_REGION_EU ? 0x1FA : 0x1FB, number, &pieces);
    if (frame == NULL || pieces == 0 || frame[0] != 1 || frame[3] >> 4 != 1) return; /* one 16x16 object */
    const u8* p = frame + 1;
    const unsigned tile = p[3] | (p[4] & 3u) << 8;
    const u8* palette = NULL;
    v->bytes = 4 * TILE;
    for (unsigned i = number >= REGION_MARKS ? 0 : 1; v->tiles == NULL && i < sizeof(kTileGroups); ++i)
        v->tiles = Port_GetRawGfxSpanForVramLang(kTileGroups[i], 0x06010000u + tile * TILE, v->bytes, 1);
    for (unsigned i = 0; (palette == NULL || colours < 16) && i < sizeof(kPaletteGroups); ++i)
        palette = Port_GetRawPaletteGroupBankData(kPaletteGroups[i], 16u + (p[4] >> 4), &colours);
    if (v->tiles != NULL && palette != NULL && colours >= 16)
        Piece(v, 16, 16, 16, 16, 0, palette, (p[2] & 4) != 0, (p[2] & 8) != 0);
}

void WebGuideRom_Icon(unsigned index, uint16_t out[WEB_GUIDE_ICON_SIZE * WEB_GUIDE_ICON_SIZE]) {
    static Canvas v; /* one thread at a time: the web guide's */
    memset(&v, 0, sizeof(v));
    memset(out, 0, WEB_GUIDE_ICON_SIZE * WEB_GUIDE_ICON_SIZE * sizeof(*out));
    if (gRomData == NULL || gRomOffsets == NULL) return;
    if (index < WEB_GUIDE_KINSTONES) {
        if (index <= ITEM_SKILL_LONG_SPIN) DrawItem(&v, index);
    } else if (index == WEB_GUIDE_LINK) {
        DrawMapSprite(&v, 0x59);
    } else if (index >= WEB_GUIDE_MARKS) {
        DrawMapSprite(&v, WEB_GUIDE_MARK_FIRST + index - WEB_GUIDE_MARKS);
    } else {
        DrawKinstone(&v, WEB_GUIDE_KINSTONE_FIRST + index - WEB_GUIDE_KINSTONES);
    }
    int x0 = CANVAS, y0 = CANVAS, x1 = -1, y1 = -1;
    for (int i = 0; i < CANVAS * CANVAS; ++i) {
        if (v.px[i] == 0) continue;
        const int x = i % CANVAS, y = i / CANVAS;
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
    }
    if (x1 < 0) return;
    const int left = (x0 + x1 + 1 - WEB_GUIDE_ICON_SIZE) / 2, top = (y0 + y1 + 1 - WEB_GUIDE_ICON_SIZE) / 2;
    for (int i = 0; i < WEB_GUIDE_ICON_SIZE * WEB_GUIDE_ICON_SIZE; ++i) {
        const int x = left + i % WEB_GUIDE_ICON_SIZE, y = top + i / WEB_GUIDE_ICON_SIZE;
        if (x >= 0 && x < CANVAS && y >= 0 && y < CANVAS) out[i] = v.px[y * CANVAS + x];
    }
}

unsigned WebGuideRom_Marks(WebGuideMark out[WEB_GUIDE_MARKS_MAX]) {
    extern const Transition gUnk_08128024[]; /* where each wind crest leaves Link, src/menu/kinstoneMenu.c */
    enum { HINTS = 16, CRESTS = 8, FUSION_FIRST = 10, FUSION_LAST = 100 };
    unsigned n = 0;
    if (gRomData == NULL || gRomOffsets == NULL) return 0;
    for (unsigned i = 0; i < HINTS && gUnk_08128F58[i].frameIndex != 0; ++i) {
        const struct_gUnk_08128F58* row = &gUnk_08128F58[i];
        out[n++] = (WebGuideMark){ WEB_GUIDE_MARK_HINT, (uint8_t)i, row->unk3, row->unk4, row->unk6 };
    }
    for (unsigned i = 0; i < CRESTS; ++i) {
        const Transition* t = &gUnk_08128024[i];
        const uint32_t header = Pointer(gRomOffsets->areaRoomHeaders + t->area * 4) + t->room * ROOM_HEADER;
        out[n++] = (WebGuideMark){ WEB_GUIDE_MARK_CREST, (uint8_t)i, 0, (uint16_t)(Word(header) + t->endX),
                                   (uint16_t)((Word(header) >> 16) + t->endY) };
    }
    const KinstoneWorldEvent* events = gRomRegion == ROM_REGION_EU ? gKinstoneWorldEvents_eu : gKinstoneWorldEvents;
    for (unsigned i = FUSION_FIRST; i <= FUSION_LAST; ++i) {
        const WorldEvent* event = &GetWorldEvents()[events[i].worldEventId];
        if (event->_c == 0 && event->_e == 0) continue; /* not on the map */
        out[n++] = (WebGuideMark){ WEB_GUIDE_MARK_FUSION, (uint8_t)i, (uint8_t)(events[i].mapMarkerIcon + 100u),
                                   event->_c, event->_e };
    }
    return n;
}

const char* WebGuideRom_Region(void) {
    return gRomRegion == ROM_REGION_EU ? "eu" : "usa";
}
