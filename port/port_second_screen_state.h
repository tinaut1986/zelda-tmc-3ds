#ifndef PORT_SECOND_SCREEN_STATE_H
#define PORT_SECOND_SCREEN_STATE_H

/*
 * Thread-safe game-state snapshot for the second-screen render thread.
 *
 * Modeled on port_m4a_backend.cpp's sStateMutex pattern: the game thread
 * publishes a small copy of the fields the second screen needs once per
 * tick; the second-screen render thread only ever reads that published
 * copy, never gSave/gRoomControls/gPlayerEntity directly. Lock is held only
 * for a memcpy on both sides — never around anything that renders or
 * blocks, so the second-screen thread can never stall the game thread.
 *
 * Input flows the other way through the same file: the UI thread requests
 * an equip (tap on the item grid) via Port_SecondScreenState_RequestEquip;
 * Publish() applies it on the game thread through the engine's own
 * ForceEquipItem, so the save file is only ever touched from the thread
 * that owns it.
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Matches MAX_ROOMS (include/area.h). */
#define SECOND_SCREEN_MAX_ROOMS 64

/* MENU_SLOT_SWORD..MENU_SLOT_BOTTLE3 (include/itemMetaData.h) — the 16
 * equipable slots of the pause menu's item screen, excluding the save
 * button pseudo-slots. */
#define SECOND_SCREEN_ITEM_SLOTS 16

/* sizeof(gSave.flags) (include/save.h): every local and global flag bank. */
#define SECOND_SCREEN_SAVE_FLAG_BYTES 0x200

/* sizeof(gSave.inventory): two bits per item id. */
#define SECOND_SCREEN_INVENTORY_BYTES 34

typedef struct {
    uint16_t x, y; /* room origin within the area, pixels (RoomResInfo.map_x/y) */
    uint16_t w, h; /* room size, pixels; w==0 or h==0 -> slot unused */
} SecondScreenRoom;

/* gArea.areaMetadata bits (include/area.h AreaStateFlags) — republished
 * verbatim so the render side applies the same gating the engine does
 * (AreaIsDungeon / AreaHasKeys / AreaHasMap in src/gameUtils.c). */
#define SECOND_SCREEN_AR_IS_OVERWORLD 0x01
#define SECOND_SCREEN_AR_HAS_KEYS 0x02
#define SECOND_SCREEN_AR_IS_DUNGEON 0x04
#define SECOND_SCREEN_AR_HAS_MAP 0x08

#define SECOND_SCREEN_REGION_COUNT 17
#define SECOND_SCREEN_REGION_NAME_LEN 48

typedef struct {
    uint8_t inGame; /* gMain.task == TASK_GAME; nothing else below is valid otherwise */
    uint8_t introCinema; /* Picori legend auxiliary cutscene, including its fades. */
    uint8_t hasWorldMap; /* The actual ITEM_MAP inventory entitlement. */
    uint8_t area;
    uint8_t room;
    uint8_t equippedA;
    uint8_t equippedB;
    /* Menu slot (grid index) each equipped item lives in, 0xFF if none.
     * Published alongside the raw ids because variants of one item (e.g.
     * lantern lit/unlit) share a slot but differ in id — highlighting by
     * slot matches what the real pause menu marks. */
    uint8_t equippedSlotA;
    uint8_t equippedSlotB;
    /* 3DS: the soft slots' items (port_softslots.h), and L held, which shows its layer of them. */
    uint8_t softItems[8];
    uint8_t softLayerHeld;
    /* L would start a kinstone fusion now (port_fuse_label.h). */
    uint8_t canFuse;
    uint8_t health;    /* 8 units per heart */
    uint8_t maxHealth;
    /* Sword charge state for the bottom-screen replacement HUD.  The top
     * HUD visibility bit is published too because DrawUI's runtime hide is
     * deliberately temporary and never appears in gHUD.hideFlags. */
    uint8_t topHudHidden;
    uint8_t chargeAction; /* gPlayerState.chargeState.action; 0 = inactive */
    int16_t chargeTimer;  /* native timer; 800 frames fills all 40 quarters */
    uint16_t rupees;
    int32_t playerX; /* area-space pixels */
    int32_t playerY;
    /* Where the game's own pause map puts Link (gRoomTransition.player_status.overworld_map_x/y):
     * kept by the game outside the overworld too (the last outdoor spot, or one set on entering
     * a place like the Minish village), and saved with the game. */
    int32_t overworldMapX;
    int32_t overworldMapY;
    /* The map region (gOverworldLocations windcrestId, 0..16) Link is in, from the spot above; 0xFF = none. */
    uint8_t linkRegion;
    /* The game's own name of each map region (gOverworldLocations[].textIndex, the text the pause map shows
     * under its cursor), UTF-8 in the language of the save; empty until read. Only on the 3DS. */
    char regionNames[SECOND_SCREEN_REGION_COUNT][SECOND_SCREEN_REGION_NAME_LEN];
    /* The name the game shows on entering the area ("Hyrule Town"), UTF-8 in the language of the save; empty
     * where it has none. Only on the 3DS. */
    char areaName[SECOND_SCREEN_REGION_NAME_LEN];
    /* gSave.inventory verbatim: item n's value (0 none, 1 owned, 2 used up or replaced) is bits 2*(n&3) of
     * byte n/4, as GetInventoryValue reads it. For the web guide (web_guide_3ds.c). */
    uint8_t inventory[SECOND_SCREEN_INVENTORY_BYTES];
    /* Area identity: SECOND_SCREEN_AR_* bits plus the dungeon slot the
     * engine's own key/compass logic indexes with. */
    uint8_t areaFlags;  /* gArea.areaMetadata */
    uint8_t dungeonIdx; /* gArea.dungeon_idx */
    /* Current dungeon's save state (zeroed outside key-bearing areas):
     * key count plus the raw gSave.dungeonItems byte — bit 0 map, bit 1
     * compass, bit 2 big key, exactly what HasDungeonMap/Compass/BigKey
     * (src/gameUtils.c) test. */
    uint8_t dungeonKeys;
    uint8_t dungeonItemBits;
    /* gSave.flags verbatim, everywhere (the web guide reads it outdoors too).
     * The dungeon map tests it exactly like the pause map
     * (src/common.c): a room's lit fill once its ROOM_VISIT_MARKER flag is
     * set (IsRoomVisited), a chest marker gone once the chest's local flag
     * is set (opened), the boss skull once global flag dungeonIdx + 1 is
     * (boss beaten; DrawDungeonMap). */
    uint8_t saveFlags[SECOND_SCREEN_SAVE_FLAG_BYTES];
    /* gRoomTransition.player_status in the same dungeon gate, as
     * DrawDungeonMap reads it: Link's map position (dungeon_map_x/y, whose
     * bits 11+ of y are his floor, sub_0801DB94) and the dungeon's re-entry
     * point (dungeon_area/room and dungeon_x/y), the arrow marker. */
    uint16_t dungeonMapX;
    uint16_t dungeonMapY;
    uint8_t dungeonEntryArea;
    uint8_t dungeonEntryRoom;
    uint16_t dungeonEntryX;
    uint16_t dungeonEntryY;
    /* Quest state for the status strip. */
    uint8_t elements;   /* bit n set = ITEM_EARTH_ELEMENT + n owned */
    uint8_t walletType; /* picks the HUD rupee icon tier */
    uint16_t walletMax; /* gWalletSizes[walletType].size; maxed => yellow digits */
    uint8_t bombCount;
    uint8_t bombMax;
    uint8_t arrowCount;
    uint8_t arrowMax;
    uint8_t kinstoneFused; /* gSave.kinstones.fusedCount */
    uint8_t figurineCount; /* set bits in gSave.figurines[] (owned figurines) */
    uint16_t kinstoneBag; /* pieces currently in the bag (sum of amounts[]) */
    /* QUEST STATUS screen (pause screen 2): the save values sub_080A5594
     * reads while filling its sixteen slots, published as the quantities
     * themselves. Which well each one lands in is slot-table and
     * gItemMetaData geometry the render side already has from ROM — only
     * the values have to cross the thread. */
    uint8_t heartPieces;  /* gSave.stats.heartPieces; the well shows heartPieces/4 */
    uint8_t swordSkills;  /* techniques owned, ITEM_SKILL_SPIN_ATTACK..ITEM_SKILL_PERIL_BEAM */
    uint8_t shellsOwned;  /* GetInventoryValue(ITEM_SHELLS): whether the shell well exists */
    uint8_t carlovMedal;  /* GetInventoryValue(ITEM_QST_CARLOV_MEDAL); 1 = won, and the medal
                           * takes the shell well. Published as the raw two-bit inventory
                           * value, not a flag, because sub_080A5594 tests both == 1 (place
                           * the medal) and == 0 (let the shell counter have the well), and
                           * a script can leave a quest item in the spent state 2. */
    uint8_t tingleTrophy; /* GetInventoryValue(ITEM_QST_TINGLE_TROPHY), same sense: 1 takes
                           * the kinstone bag's well, 0 leaves it to the bag */
    uint8_t kinstoneBagOwned; /* GetInventoryValue(ITEM_KINSTONE_BAG); owning the bag is what
                               * puts anything in that well, kinstoneBag only picks the tier */
    uint16_t shells;      /* gSave.stats.shells — the three digits under the shell */
    /* The carried quest items (broken sword, dog food, books, ...), in the
     * order sub_080A5594's rolling counter drops them into its three-slot
     * tray: ascending item id, the third slot holding the last one owned.
     * 0 = empty. Item ids, since the tray draws each one's own icon. */
    uint8_t questItems[3];
    uint8_t passives; /* bit n set = ITEM_GRIP_RING + n owned (ring, bracelets, flippers) */
    /* The two lists the quest tab opens from its own wells, published as the
     * save holds them so the render side can lay them out the way pause
     * screens 7 and 8 do.
     *
     * The bag is a parallel pair of arrays and NOT a fixed table: types[i] is
     * the kinstone id in bag row i and amounts[i] how many, packed from the
     * front and terminated by a zero type, which is exactly how
     * sub_080A6044 walks it. */
    uint8_t kinstoneTypes[19];
    uint8_t kinstoneAmounts[19];
    /* bit n set = the nth sword technique (ITEM_SKILL_SPIN_ATTACK + n) is
     * learned. swordSkills above is just this word's population count, but
     * the techniques list has to know WHICH eight. */
    uint8_t swordSkillBits;
    /* gSave.windcrests verbatim; bits 24..31 are the WindcrestID unlock
     * flags (include/windcrest.h) the fast-travel screen checks. */
    uint32_t windcrests;
    /* gSave.kinstones fusion-marker state, verbatim: which fusions have
     * happened and which map markers the game has retired — the world-map
     * module turns these into the enlarged region map's fusion markers
     * exactly like pause screen 6 does (@see CheckKinstoneFused /
     * CheckFusionMapMarkerDisabled). */
    uint8_t fusedKinstones[13];
    uint8_t fusionUnmarked[13];
    /* Map hints currently showing, bit n = row n of gUnk_08128F58: the very
     * word the pause map's hint pass tests, `gSave.map_hints &
     * sub_080A6F40()`. The second half is a live predicate over local flags
     * and inventory (sub_0807CB24), which only the game thread may read —
     * publishing the resolved mask is what lets the ROM-only world-map
     * module place hint markers at all. */
    uint16_t mapHints;
    /* gMain.ticks: the game's own frame count, which sub_080A6378 swaps hints and Link by (bit 5, every 32 frames). */
    uint16_t blinkTicks;
    /* Contextual R-button prompt: the sprite frame id the game's own HUD
     * would draw beside R this frame (SPEAK / READ / LIFT / ...), resolved
     * exactly like TextUIElement does — gHUD.rActionPlayerState, else the
     * area's portal mode, else gHUD.rActionInteractObject — with the
     * language offset already applied. 0 = no prompt. Published so hiding
     * the top HUD never costs the player that cue. */
    uint8_t rActionFrame;
    /* The same prompt BEFORE the language offset, i.e. the raw
     * ActionRButton value (include/player.h): R_ACTION_SPEAK, _LIFT, ...
     * 0 = none, always 0 exactly when rActionFrame is. The frame id above
     * indexes the game's own label art; this one is what a caller needs to
     * name the action itself (the compositor letters the word with the
     * message font while the art path isn't decoded). */
    uint8_t rActionId;
    /* The game's public Language enum value (LANGUAGE_EN, _FR, ...) the
     * player picked in the file-select screen, for the port's own UI text.
     * Published here so the bottom-screen thread never reads EWRAM. */
    uint8_t language;
    /* gSaveHeader->language as stored (a save slot, not the enum above):
     * the value LoadGfxGroup tests to pick language-gated gfx, which the
     * dungeon map's floor names come from. */
    uint8_t saveLanguage;
    /* Pause-menu item screen contents: menuItems[menuSlot] = item id, 0 if
     * that slot is empty. Bottles report the ITEM_BOTTLE1..4 container id;
     * bottleContents[] carries what's inside for icon display. */
    uint8_t menuItems[SECOND_SCREEN_ITEM_SLOTS];
    uint8_t bottleContents[4];
    /* Rooms of the current area, indexed by room id. */
    SecondScreenRoom rooms[SECOND_SCREEN_MAX_ROOMS];
    /* Bit n set = room n of the current area has been entered this session
     * (port-side automap tracking, zelda3-android "visited rooms" style). */
    uint64_t visitedMask;
} SecondScreenSnapshot;

/* Native DrawChargeBar rounds each 20 timer ticks up to one of 40 quarter
 * segments.  Keep that exact calculation beside the snapshot contract so
 * renderers and focused tests cannot drift from gameplay. */
static inline uint8_t Port_SecondScreenChargeVisible(const SecondScreenSnapshot* snapshot) {
    return snapshot != NULL && snapshot->topHudHidden != 0 && snapshot->chargeAction != 0;
}

static inline uint8_t Port_SecondScreenChargeSteps(const SecondScreenSnapshot* snapshot) {
    uint32_t steps;

    if (!Port_SecondScreenChargeVisible(snapshot) || snapshot->chargeTimer <= 0) {
        return 0;
    }
    steps = ((uint32_t)snapshot->chargeTimer + 19u) / 20u;
    return (uint8_t)(steps > 40u ? 40u : steps);
}

/* Match ItemUIElement's native HUD rule: only the two bomb variants and
 * the two bow variants carry an ammo counter.  Returning -1 distinguishes
 * an item with no counter from a real zero-ammo value, so the bottom HUD
 * still shows "00" when an equipped weapon is empty. */
static inline int16_t Port_SecondScreenItemAmmo(const SecondScreenSnapshot* snapshot, uint8_t itemId) {
    if (snapshot == NULL) {
        return -1;
    }
    if (itemId == 0x07 || itemId == 0x08) {
        return snapshot->bombCount;
    }
    if (itemId == 0x09 || itemId == 0x0A) {
        return snapshot->arrowCount;
    }
    return -1;
}

/* Called once per game tick from the main loop (src/main.c). Builds a fresh
 * snapshot from gRoomControls/gPlayerEntity/gSave/gArea, applies any
 * pending equip request, and swaps the snapshot in under a short-held
 * lock. No-op off Android (there is no second-screen thread to publish
 * to). */
void Port_SecondScreenState_Publish(void);

/* Called from the second-screen render thread. Copies the most recently
 * published snapshot into `out`. Safe to call even before the first
 * Publish() — returns a zeroed snapshot in that case. */
void Port_SecondScreenState_Read(SecondScreenSnapshot* out);

/* The game's own names of the items (text category TEXT_ITEMS, one per item id) in the language of the save,
 * UTF-8. The game thread reads one a tick after a start or a change of language: false until all are there.
 * Any thread. Only on the 3DS. */
#define SECOND_SCREEN_ITEM_NAMES 118
#define SECOND_SCREEN_ITEM_NAME_LEN 64
int Port_SecondScreenState_ItemName(uint32_t item, char out[SECOND_SCREEN_ITEM_NAME_LEN]);

/* The same for the names the game shows on entering a place, by gAreaMetadata's location (0 has none). */
#define SECOND_SCREEN_PLACE_NAMES 31
int Port_SecondScreenState_PlaceName(uint32_t location, char out[SECOND_SCREEN_ITEM_NAME_LEN]);

/* Called from the UI/JNI thread when the player taps an item on the second
 * screen. slot: 0 = A button, 1 = B button. Applied (and validated against
 * the inventory) on the game thread during the next Publish(); redundant
 * or invalid requests are dropped there. */
void Port_SecondScreenState_RequestEquip(uint8_t itemId, uint8_t slot);

/* The map's blink: the hints while bit 5 of the game's frame count is set, Link while it is clear (sub_080A6378). */
static inline int SecondScreen_HintsPhase(const SecondScreenSnapshot* snap) {
    return (snap->blinkTicks & 0x20u) != 0;
}

#ifdef __cplusplus
}
#endif

#endif /* PORT_SECOND_SCREEN_STATE_H */
