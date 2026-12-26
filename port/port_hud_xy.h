#ifndef PORT_HUD_XY_H
#define PORT_HUD_XY_H

/* The X and Y item buttons in the top screen's HUD (PLAN P2.6, 3DS only).
 *
 * src/ui.c draws them as the game draws A and B: the A bubble (sprite 505,
 * frame 0) and the item's icon (sprite 322) through DrawDirect, so both
 * renderers, the palette fades and the Wide / Full View anchor treat them like
 * the game's own HUD. OBJ VRAM has no room for their tiles, so the OAM entries
 * point at tiles the frame does not use (PORT_HUD_XY_TILE_*) and the platform
 * writes the tiles there only while it renders the frame
 * (platform/3ds/source/hud_xy_3ds.c), putting VRAM back afterwards: the game
 * never sees them. If the frame does use those, they all move to tiles it leaves
 * free (four bottles fill them on the pause menu's item page). */

#include <stdbool.h>
#include <stdint.h>

#include "gba/types.h"

#define PORT_HUD_XY_SLOTS 2u
/* While L is held (the L layer, port_softslots.h) the icons over the game's own
 * A and B bubbles are drawn here too, as slots 2 and 3. The L button itself (the
 * game's R mirrored, with its own letter, lit while held) stands left of R; its
 * "Fuse" label (port_fuse_label.h) takes the tiles of those two icons, as the two
 * are never on show together. All of these are only taken in the frames with them. */
#define PORT_HUD_XY_ICON_SLOTS 4u
#define PORT_HUD_XY_LAYER_TILE_FIRST 0x3C8u
#define PORT_HUD_XY_LABEL_TILE 0x3C8u    /* 32x16, then 16x16 */
#define PORT_HUD_XY_SHOULDER_TILE 0x3D8u /* 32x16 */
/* "L+R" and "L+SEL" on the boots and the ocarina in the pause menu: 32x8 each, the text at the left. */
#define PORT_HUD_XY_TAG_TILE 0x3C0u
#define PORT_HUD_XY_TAGS 2u
#define PORT_HUD_XY_TAG_W(tag) ((tag) == 0 ? 13 : 21)
/* Four tiles of bubble, then up to eight of icon, per slot (X = 0, Y = 1). */
#define PORT_HUD_XY_TILE_FIRST 0x3E0u
#define PORT_HUD_XY_TILE_COUNT 24u
#define PORT_HUD_XY_BUBBLE_TILE(slot) (PORT_HUD_XY_TILE_FIRST + 4u * (slot))
#define PORT_HUD_XY_ICON_TILE(slot) \
    ((slot) < 2u ? PORT_HUD_XY_TILE_FIRST + 8u + 8u * (slot) : PORT_HUD_XY_LAYER_TILE_FIRST + 8u * ((slot) - 2u))
#define PORT_HUD_XY_ICON_MAX_TILES 8u

/* Game thread, while the frame's sprites are drawn. */
void Port_HudXY_BeginFrame(void);
/* OAM entries [first, end) of gOAMControls.oam hold `slot`'s bubble. */
void Port_HudXY_AddBubble(unsigned slot, unsigned first, unsigned end);
/* ... or its icon: `numTiles` tiles at `tiles`, and the ammo count over its
 * first two tiles when `count` >= 0 (as the HUD does for A and B). */
void Port_HudXY_AddIcon(unsigned slot, unsigned first, unsigned end, const void* tiles, unsigned numTiles,
                        int count);
/* ... or the L button, from the game's R: `pieces` are R's OAM entries (4 u16 each, `count` of them). */
void Port_HudXY_AddShoulder(unsigned first, unsigned end, const void* pieces, unsigned count, bool lit);
/* ... or its label: palette indices, PORT_FUSE_LABEL_W x PORT_FUSE_LABEL_H, kept by the caller. */
void Port_HudXY_AddLabel(unsigned first, unsigned end, const uint8_t* pixels);
/* ... or combination `tag`'s text. */
void Port_HudXY_AddTag(unsigned tag, unsigned first, unsigned end);
/* gOAMControls.oam has just been copied to OAM (UpdateDisplayControls). */
void Port_HudXY_CommitOam(void);

/* Render thread (the main thread, around the top screen's render). */
void Port_HudXY_BeginRender(void);
void Port_HudXY_EndRender(void);

#endif
