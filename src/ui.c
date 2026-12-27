#include "ui.h"
#include "area.h"
#include "common.h"
#include "game.h"
#include "main.h"
#include "global.h"
#include "item.h"
#include "message.h"
#include "player.h"
#include "save.h"
#include "screen.h"
#include "sound.h"
#include "affine.h"
#include "vram.h"
#include "structures.h"
#include "port_rom.h"
#ifdef PC_PORT
#include "port_charge_bar.h"
#include "port_offset_remap.h"
#include "port_widescreen.h"
#endif
#ifdef TMC_3DS
#include "port_fuse_label.h"
#include "port_hud_xy.h"
#include "port_softslots.h"
#include "port_runtime_config.h"
#include "port_turbo_button.h"
#include "port_turbo_icon.h"

extern int Port_Config_GetTurboButton(void);
#endif

extern void sub_0805ECEC(u32, u32, u32, u32);
extern u32 sub_08000E44(u32);

extern const u16 gUnk_080C8F2C[];
extern u32 gUnk_085C4620[];
extern Frame* gSpriteAnimations_322[];
extern u16 gUnk_080C8F54[];
extern u32 gUnk_080C8F7C[];

typedef struct {
    u16 unk_0; // -> gOamCmd._4
    u16 unk_2; // -> gOamCmd._6
    u16 unk_4; // -> element->unk_1a
    u16 spriteIndex;
    void (*updateFunction)(UIElement*);
    u8 buttonElementId;
    u8 unk_d;
    u8 unk_e;
    u8 unk_f;
} UIElementDefinition;

extern UIElementDefinition gUIElementDefinitions[];
extern void (*const ButtonUIElement_Actions[])(UIElement*);
extern const u8 gUnk_080C9044[];
extern void (*const EzloNagUIElement_Actions[])(UIElement*);
extern u16 gUnk_080C9058[];
extern Frame gUnk_080C9094[];
extern u8 RupeeKeyDigits[];

void sub_0801C2F0(u32, u32);
void DrawHearts(void);
void DrawChargeBar(void);
void DrawRupees(void);
void DrawKeys(void);
void CreateUIElement(u32, u32);
void RenderDigits(u32, u32, u32, u32);
void sub_0801CAFC(UIElement*, u32);
void sub_0801CB20(UIElement*, UIElementDefinition*);
UIElement* FindUIElement(u32);
void sub_0801CAD0(UIElement*);
void sub_0801CAB8(UIElement*, Frame*);
void EraseChargeBar(void);

#ifdef TMC_3DS
#define HUD_XY_STEP 12        /* half the A-B distance of the game's layout */
#define HUD_XY_DIAMOND_Y 0x2a /* the middle row of the diamond (A and Y) */
/* L stands at R's height, as far left of it as R's longest label ("Abbrechen") reaches. */
#define HUD_L_LEFT_OF_R 55
/* A's column in the diamond: 9 px left of the game's, so the diamond is centred between L and R. */
#define HUD_XY_A_X (0xd0 - 9)
#endif

static s16 HudButtonTargetX(u32 type) {
    s16 x = (s16)gHUD.buttonX[type];
#ifdef PC_PORT
#if defined(MODE1_GBA_WIDTH) && (MODE1_GBA_WIDTH > 240)
    const int targetViewWidth = Port_Widescreen_HudTargetViewWidth();
    if (targetViewWidth != 240 && x >= 0 && x < 240) {
        /* Prepare experimental positions before their first published frame;
         * otherwise use the same live-width anchor as established Wide. Also while the
         * buttons are hidden: they leave by sliding up (ButtonUIElement_Action1), and
         * dropping the anchor at that moment moved them to the middle of the top edge
         * first, so they vanished from there instead of from their own corner. */
        x += targetViewWidth - 240;
    }
#endif
#endif
    return x;
}

#ifdef PC_PORT
static u8 HudButtonGeometryId(void) {
#if defined(MODE1_GBA_WIDTH) && (MODE1_GBA_WIDTH > 240)
    const u8 hidden = gHUD.hideFlags == HUD_HIDE_NONE ? 0 : 4;
    switch (Port_Widescreen_HudTargetViewWidth()) {
        case 200:
            return hidden | 1;
        case 400:
            return hidden | 2;
        case 240:
            return hidden;
        default:
            return hidden | 3;
    }
#else
    return 0;
#endif
}

static u8 sHudButtonGeometry = 0xff;

void Port_UI_PrepareGameplayGeometry(void) {
    u32 index;
    UIElement* element;
    const u8 buttonGeometry = HudButtonGeometryId();
    if (buttonGeometry == sHudButtonGeometry) {
        return;
    }
    sHudButtonGeometry = buttonGeometry;

    /* Buttons are the anchors for item sprites and action text. Move those
     * anchors first, then move their already-updated dependants without
     * invoking an update function a second time this tick. */
    for (index = 0; index < MAX_UI_ELEMENTS; index++) {
        element = &gHUD.elements[index];
        if (element->used != 0 && element->type <= UI_ELEMENT_BUTTON_R) {
            element->x = HudButtonTargetX(element->type);
        }
    }
    for (index = 0; index < MAX_UI_ELEMENTS; index++) {
        UIElement* anchor;
        element = &gHUD.elements[index];
        if (element->used == 0) {
            continue;
        }
        if (element->type == UI_ELEMENT_ITEM_A || element->type == UI_ELEMENT_ITEM_B ||
            element->type == UI_ELEMENT_TEXT_R || element->type == UI_ELEMENT_TEXT_A ||
            element->type == UI_ELEMENT_TEXT_B) {
            anchor = FindUIElement(element->buttonElementId);
            if (anchor != NULL) {
                element->x = anchor->x;
                element->y = anchor->y;
            }
        } else if (element->type == UI_ELEMENT_EZLONAGSTART ||
                   element->type == UI_ELEMENT_EZLONAGACTIVE) {
            element->y = Port_Widescreen_HudTargetViewHeight() - 0x10;
        }
    }

    /* These widgets live in BG0 rather than OAM. Their draw routines erase
     * the previous tilemap footprint before repainting at the new offset.
     * Not while a menu runs (the pause menu calls UpdateUIElements, and the
     * view drops to 240x160 there): the GBA does not draw the HUD over a
     * menu, and repainting it put the keys' icon and count over the pause
     * screen's frame. DrawUI repaints them once play is back. */
    if (gMain.substate == GAMEMAIN_SUBTASK && gUI.nextToLoad == 2) {
        return;
    }
    DrawRupees();
    DrawKeys();
}
#endif

static s32 HudBottomTilemapOffset(void) {
#ifdef PC_PORT
#if defined(MODE1_GBA_HEIGHT) && (MODE1_GBA_HEIGHT > 160)
    const int viewWidth = Port_Widescreen_HudTargetViewWidth();
    const int viewHeight = Port_Widescreen_HudTargetViewHeight();
    /* Full View 400x240 only moves the bottom HUD rows vertically; its PPU
     * right-anchor remaps columns 176..239. Interior 200x120 has no reveal
     * columns, so move the right widgets five tile columns left as well as
     * five rows up. This keeps keys/rupees inside the real logical viewport. */
    return (s32)Port3DSFullViewPolicy_HudTilemapOffset(viewWidth, viewHeight);
#endif
#endif
    return 0;
}

void UpdateUIElements(void) {
    u32 index;
    UIElement* element;
    const UIElementDefinition* definition;
#ifdef PC_PORT
    /* Geometry can become available one VBlank after room initialization.
     * Snap A/B/R before updating dependent item/text elements, so the first
     * 400x240 or 200x120 frame cannot show a 10-40 frame horizontal slide. */
    Port_UI_PrepareGameplayGeometry();
#endif
#ifdef PC_PORT
    /* The buttons first, then what follows them: a page of the pause menu creates its TEXT_A/B and ITEM_A/B in
     * lower slots than their buttons, so on its first tick they copied a button not placed yet, (0,0). The GBA
     * clips that frame off its left edge; the 400x240 pause keeps the whole group and showed the label at the
     * view's top left for a frame. */
    for (u32 pass = 0; pass < 2; pass++)
#endif
    for (index = 0; index < MAX_UI_ELEMENTS; index++) {
        element = &gHUD.elements[index];
        if (element->used != 0) {
#ifdef PC_PORT
            if (element->type > UI_ELEMENT_TEXT_B) {
                element->used = 0;
                continue;
            }
            if ((element->type <= UI_ELEMENT_BUTTON_R) != (pass == 0)) {
                continue;
            }
#endif
            definition = &gUIElementDefinitions[element->type];
            definition->updateFunction(element);
        }
    }
}

#ifdef TMC_3DS
/* The L layer is on show (L held, port_softslots.h): A, B, X and Y wear its items. */
static bool sHudLayer;
static void DrawHudLayer(void);
#endif

void DrawUIElements(void) {
    u32 index;
    UIElement* element;
    UIElementDefinition* definition;
#ifdef TMC_3DS
    const bool layer = sHudLayer;
    if (layer) {
        DrawHudLayer(); /* first: an earlier OAM entry is on top, as the items are over their bubbles */
    }
#endif

    for (index = 0; index < MAX_UI_ELEMENTS; index++) {
        element = &gHUD.elements[index];
        if (element->used == 1 && element->unk_0_1 == 1) {
#ifdef PC_PORT
            if (element->type > UI_ELEMENT_TEXT_B) {
                continue;
            }
#endif
#ifdef TMC_3DS
            if (layer && (element->type == UI_ELEMENT_ITEM_A || element->type == UI_ELEMENT_ITEM_B)) {
                continue;
            }
#endif
            gOamCmd.x = element->x;
            gOamCmd.y = element->y;
            definition = &gUIElementDefinitions[element->type];
            gOamCmd._4 = definition->unk_0;
            gOamCmd._6 = definition->unk_2;
            gOamCmd._8 = element->unk_18 << 0xc | element->unk_1a;
            DrawDirect(definition->spriteIndex, element->frameIndex);
        }
    }
}

#ifdef TMC_3DS
/* P2.6: X and Y (the port's soft slots, port_softslots.c) beside A and B in the
 * console's diamond, drawn like the game's own: the A bubble with the letter
 * changed and the item's icon over it (port/port_hud_xy.h for their tiles). */
static u32 HudXYItem(int slot) {
    u32 itemId = Port_SoftSlots_GetAssignment(slot);
    if (itemId == 0 || GetInventoryValue(itemId) == 0) {
        return 0;
    }
    if (ItemIsBottle(itemId)) {
        itemId = gSave.stats.bottles[itemId - ITEM_BOTTLE1];
    }
    return itemId < 128 ? itemId : 0;
}

/* The item's icon with its ammo, in the tiles of icon slot `slot` (port_hud_xy.h). */
static void DrawHudXYIcon(unsigned slot, u32 itemId, s16 x, s16 y) {
    const UIElementDefinition* item = &gUIElementDefinitions[UI_ELEMENT_ITEM_A];
    if (itemId == 0 || gSpriteAnimations_322[itemId] == NULL) {
        return;
    }
    const Frame* frame = gSpriteAnimations_322[itemId];
    const SpritePtr* sprite = Port_GetSpritePtr(item->spriteIndex);
    int count = -1;
    u32 max = 1;
    switch (itemId) {
        case 7:
        case 8:
            count = gSave.stats.bombCount;
            max = gBombBagSizes[gSave.stats.bombBagType];
            break;
        case 9:
        case 10:
            count = gSave.stats.arrowCount;
            max = gQuiverSizes[gSave.stats.quiverType];
            break;
    }
    if (sprite != NULL && sprite->frames != NULL && sprite->ptr != NULL &&
        sprite->frames[frame->index].numTiles <= PORT_HUD_XY_ICON_MAX_TILES) {
        const SpriteFrame* tiles = &sprite->frames[frame->index];
        const u32 first = gOAMControls.updated;
        gOamCmd.x = x;
        gOamCmd.y = y;
        gOamCmd._4 = item->unk_0;
        gOamCmd._6 = item->unk_2;
        gOamCmd._8 = ((count >= 0 && (u32)count >= max) ? 4 : 3) << 12 | PORT_HUD_XY_ICON_TILE(slot);
        DrawDirect(item->spriteIndex, frame->index);
        Port_HudXY_AddIcon(slot, first, gOAMControls.updated, (const u8*)sprite->ptr + tiles->firstTileIndex * 0x20,
                           tiles->numTiles, count);
    }
}

static void DrawHudXYButton(unsigned slot, s16 x, s16 y) {
    const UIElementDefinition* button = &gUIElementDefinitions[UI_ELEMENT_BUTTON_A];
    const bool turbo = Port_TurboButton_OwnsSoftSlot(Port_Config_GetTurboButton(), (int)slot);
    u32 first;

    if (!turbo) {
        DrawHudXYIcon(slot, HudXYItem(sHudLayer ? PORT_SOFTSLOT_L_X + (int)slot : (int)slot), x, y);
    }
    gOamCmd.x = x;
    gOamCmd.y = y;
    first = gOAMControls.updated;
    gOamCmd._4 = button->unk_0;
    gOamCmd._6 = button->unk_2;
    gOamCmd._8 = PORT_HUD_XY_BUBBLE_TILE(slot);
    if (turbo) {
        /* The turbo's icon where an item's would be: one 16x16 object, 2 px
         * left of and 6 px above the bubble as the item icons sit, drawn
         * before it (an earlier OAM entry is on top). The bubble is drawn
         * once to learn where it lands, then again after the icon. */
        static uint8_t sTurboTiles[128];
        static bool sTurboTilesBuilt;
        if (!sTurboTilesBuilt) {
            Port_TurboIcon_Tiles(sTurboTiles);
            sTurboTilesBuilt = true;
        }
        DrawDirect(button->spriteIndex, 0);
        if (gOAMControls.updated > first && gOAMControls.updated < 0x80) {
            struct OamData icon = gOAMControls.oam[first];
            icon.x = (u16)((icon.x - 2) & 0x1FF);
            icon.y = (u8)(icon.y - 6);
            icon.tileNum = PORT_HUD_XY_ICON_TILE(slot);
            icon.paletteNum = PORT_TURBO_ICON_PALETTE;
            gOAMControls.updated = (u8)first;
            gOAMControls.oam[gOAMControls.updated++] = icon;
            Port_HudXY_AddIcon(slot, first, gOAMControls.updated, sTurboTiles, 4, -1);
            first = gOAMControls.updated;
        } else {
            gOAMControls.updated = (u8)first;
        }
    }
    DrawDirect(button->spriteIndex, 0);
    Port_HudXY_AddBubble(slot, first, gOAMControls.updated);
}

/* The L button: the game's R mirrored, with its own letter (hud_xy_3ds.c), lit and a pixel lower while held; with
 * `fuse`, what it would do, on it as R's label is on R or, if too long, to its left. (x, y) is where an R would go. */
static void DrawHudShoulder(s16 x, s16 y, bool held, bool fuse) {
    static u8 sLabel[PORT_FUSE_LABEL_W * PORT_FUSE_LABEL_H];
    static u8 sLabelWidth;
    static u8 sLabelLanguage = 0xff;
    const UIElementDefinition* button = &gUIElementDefinitions[UI_ELEMENT_BUTTON_R];
    struct OamData pieces[4];
    const u32 first = gOAMControls.updated;
    u32 count, i, end;
    s32 left = 0x7fff, top = 0xff;

    gOamCmd.x = x;
    gOamCmd.y = y;
    gOamCmd._4 = button->unk_0;
    gOamCmd._6 = button->unk_2;
    gOamCmd._8 = button->unk_4;
    DrawDirect(button->spriteIndex, UI_ELEMENT_BUTTON_R);
    count = gOAMControls.updated - first;
    gOAMControls.updated = (u8)first;
    if (count == 0 || count > ARRAY_COUNT(pieces) || first + 3 > 0x80) {
        return;
    }
    for (i = 0; i < count; i++) {
        pieces[i] = gOAMControls.oam[first + i];
        if (pieces[i].x < left) left = pieces[i].x;
        if (pieces[i].y < top) top = pieces[i].y;
    }
    struct OamData obj = pieces[0];
    obj.shape = 1;
    obj.size = 2; /* 32x16 */
    obj.matrixNum = 0;
    obj.x = (u16)left;
    obj.y = (u8)(top + (held ? 1 : 0));
    obj.tileNum = PORT_HUD_XY_SHOULDER_TILE;
    const struct OamData shoulder = obj;
    if (!fuse) {
        gOAMControls.oam[gOAMControls.updated++] = shoulder;
        Port_HudXY_AddShoulder(first, gOAMControls.updated, pieces, count, held);
        return;
    }
    /* The label first: an earlier OAM entry is on top. */
    if (sLabelLanguage != gSaveHeader->language) {
        sLabelLanguage = gSaveHeader->language;
        sLabelWidth = (u8)Port_FuseLabel_Build(RegionSaveSlotToLanguage(sLabelLanguage), sLabel);
    }
    obj.x = (u16)(Port_FuseLabel_OverButton(sLabelWidth, RegionSaveSlotToLanguage(sLabelLanguage))
                      ? left + PORT_FUSE_LABEL_OVER_X
                      : left - sLabelWidth);
    obj.y = (u8)(y - PORT_FUSE_LABEL_RISE);
    obj.tileNum = PORT_HUD_XY_LABEL_TILE;
    gOAMControls.oam[gOAMControls.updated++] = obj;
    if (sLabelWidth > 32) {
        obj.x += 32;
        obj.shape = 0;
        obj.size = 1; /* 16x16 */
        obj.tileNum += 8;
        gOAMControls.oam[gOAMControls.updated++] = obj;
    }
    end = gOAMControls.updated;
    Port_HudXY_AddLabel(first, end, sLabel);
    gOAMControls.oam[gOAMControls.updated++] = shoulder;
    Port_HudXY_AddShoulder(end, gOAMControls.updated, pieces, count, held);
}

/* L in play: always in Full View, as R, X and Y are; in the narrower views only while it has something to say. */
static void DrawHudShoulderGameplay(void) {
    const UIElement* r = FindUIElement(UI_ELEMENT_BUTTON_R);
    const int width = Port_Widescreen_HudTargetViewWidth();
    const bool held = Port_Config_SoftLayerHeld();
    const bool fuse = width >= 240 && !sHudLayer && Port_FuseAvailable();
    if (r != NULL && r->unk_0_1 == 1 &&
        (fuse || sHudLayer || (width == 400 && Port_Widescreen_HudTargetViewHeight() == 240))) {
        DrawHudShoulder(r->x - HUD_L_LEFT_OF_R, r->y, held, fuse);
    }
}

/* The pause menu: the fixed combination `tag` (0 L + R, 1 L + SELECT) across the foot of its item, whose icon is `icon`. */
void Port_UI_DrawComboTag(const struct OamData* icon, unsigned tag) {
    const u32 first = gOAMControls.updated;
    struct OamData obj = *icon;
    if (first + 1 > 0x80) {
        return;
    }
    obj.shape = 1;
    obj.size = 1; /* 32x8 */
    obj.matrixNum = 0;
    obj.x = (u16)((icon->x + 8 - PORT_HUD_XY_TAG_W(tag) / 2) & 0x1ff);
    obj.y = (u8)(icon->y + 11);
    obj.tileNum = PORT_HUD_XY_TAG_TILE + 4u * tag;
    obj.paletteNum = 3;
    gOAMControls.oam[gOAMControls.updated++] = obj;
    Port_HudXY_AddTag(tag, first, gOAMControls.updated);
}

/* The L layer's items on A and B, in place of the save's. */
static void DrawHudLayer(void) {
    const UIElement* a = FindUIElement(UI_ELEMENT_BUTTON_A);
    const UIElement* b = FindUIElement(UI_ELEMENT_BUTTON_B);
    if (a != NULL && a->unk_0_1 == 1) {
        DrawHudXYIcon(2, HudXYItem(PORT_SOFTSLOT_L_A), a->x, a->y);
    }
    if (b != NULL && b->unk_0_1 == 1) {
        DrawHudXYIcon(3, HudXYItem(PORT_SOFTSLOT_L_B), b->x, b->y);
    }
}

static void DrawHudXY(void) {
    /* InitUI lays out the diamond on every room load; a save state written with
     * another layout gets it here, and A/B slide into place. */
    gHUD.buttonX[0] = HUD_XY_A_X;
    gHUD.buttonY[0] = HUD_XY_DIAMOND_Y;
    gHUD.buttonX[1] = HUD_XY_A_X - HUD_XY_STEP;
    gHUD.buttonY[1] = HUD_XY_DIAMOND_Y + HUD_XY_STEP;
    const UIElement* a = FindUIElement(UI_ELEMENT_BUTTON_A);
    if (a == NULL || a->unk_0_1 != 1) {
        return;
    }
    /* They follow A: its Wide anchor, and its slide off the top for messages. */
    DrawHudXYButton(0, a->x - HUD_XY_STEP, a->y - HUD_XY_STEP);
    DrawHudXYButton(1, a->x - 2 * HUD_XY_STEP, a->y);
}

/* The pause menu's item page at 400x240 (Port_Widescreen_PauseWide): A, B, X and Y where the game's HUD has them
 * in Full View, the diamond at the view's right edge. The pause sprites move by (80, 40) into the view
 * (port_draw.c), so the buttons are placed that much short of it; their items follow A and B. */
static bool PauseHudBeside(void) {
    return Port_Widescreen_PauseWide() && FindUIElement(UI_ELEMENT_ITEM_A) != NULL;
}

void Port_UI_PausePlaceButtons(void) {
    if (!PauseHudBeside()) {
        return;
    }
    gHUD.buttonX[0] = HUD_XY_A_X + 160 - 80;
    gHUD.buttonY[0] = HUD_XY_DIAMOND_Y - 40;
    gHUD.buttonX[1] = HUD_XY_A_X - HUD_XY_STEP + 160 - 80;
    gHUD.buttonY[1] = HUD_XY_DIAMOND_Y + HUD_XY_STEP - 40;
}

/* In place of DrawUIElements on the pause menu: the elements, then X and Y beside A as in the game's diamond. With
 * TOP HUD hiding the game's HUD (HIDE, or AUTO while the bottom screen shows the buttons) the item page's buttons
 * and their items are left out as in game; the other pages' prompts stay. */
void Port_UI_PauseDrawElements(void) {
    extern bool Port_Config_GetHideTopHud(void);
    const bool beside = PauseHudBeside();
    if (beside && Port_Config_GetHideTopHud()) {
        for (u32 index = 0; index < MAX_UI_ELEMENTS; index++) {
            UIElement* element = &gHUD.elements[index];
            if (element->used != 1 || element->unk_0_1 != 1 || element->type > UI_ELEMENT_TEXT_B ||
                element->type == UI_ELEMENT_BUTTON_A || element->type == UI_ELEMENT_BUTTON_B ||
                element->type == UI_ELEMENT_ITEM_A || element->type == UI_ELEMENT_ITEM_B) {
                continue;
            }
            const UIElementDefinition* definition = &gUIElementDefinitions[element->type];
            gOamCmd.x = element->x;
            gOamCmd.y = element->y;
            gOamCmd._4 = definition->unk_0;
            gOamCmd._6 = definition->unk_2;
            gOamCmd._8 = element->unk_18 << 0xc | element->unk_1a;
            DrawDirect(definition->spriteIndex, element->frameIndex);
        }
        return;
    }
    Port_Draw_SetPauseHudBeside(beside);
    sHudLayer = beside && Port_Config_SoftLayerHeld(); /* what L with A, B, X and Y would put there */
    DrawUIElements();
    if (beside) {
        const UIElement* a = FindUIElement(UI_ELEMENT_BUTTON_A);
        if (a != NULL && a->unk_0_1 == 1) {
            DrawHudXYButton(0, a->x - HUD_XY_STEP, a->y - HUD_XY_STEP);
            DrawHudXYButton(1, a->x - 2 * HUD_XY_STEP, a->y);
            /* Where the game's HUD has it, from A's place in the diamond. */
            DrawHudShoulder(a->x + (0xd8 - HUD_XY_A_X) - HUD_L_LEFT_OF_R, a->y + (0xe - HUD_XY_DIAMOND_Y), sHudLayer, false);
        }
    }
    sHudLayer = false;
    Port_Draw_SetPauseHudBeside(0);
}
#endif

#ifdef PC_PORT
/* The gameplay-view face of DrawUIElements, suppressible by the
 * hide_top_hud runtime flag. Every renderer of the live gameplay frame
 * (game.c's ChangeRoom/Update/BarrelUpdate/ChangeArea states and
 * subtask.c's restored-gameplay fade frames) routes through here, so the
 * button/item icons vanish and reappear with the flag; the pause,
 * kinstone, figurine and file-select screens call DrawUIElements
 * directly and keep their own prompts. OAM is rebuilt every frame
 * (FlushSprites/CopyOAM), so a skipped draw leaves no stale sprites. */
void DrawUIElementsGameplay(void) {
    extern bool Port_Config_GetHideTopHud(void);
    if (!Port_Config_GetHideTopHud()) {
#ifdef TMC_3DS
        sHudLayer = Port_SoftSlots_LayerActive();
        DrawHudShoulderGameplay();
#endif
        DrawUIElements();
#ifdef TMC_3DS
        DrawHudXY();
        sHudLayer = false;
#endif
    }
}
#endif

void sub_0801C25C(void) {
    s32 index;
    u8 tmp;
    UIElement* element;

    for (index = 0; index < MAX_UI_ELEMENTS; index++) {
        element = &gHUD.elements[index];
        if (((element->used) == 1) && ((element->unk_0_1) == 1)) {
            u8 temp = element->unk_0_2;
            if (temp == 1) {
                element->unk_0_2 = 2;
                DmaCopy32(3, element->firstTile, element->unk_1a * 0x20 + 0x6010000, (element->numTiles << 3) * 4);
            }
        }
    }
    if (gHUD.unk_13 < 0) {
        tmp = gHUD.unk_13 & 0x7f;
        gHUD.unk_13 = tmp;
        sub_0801C2F0(0x11a, tmp);
    }
    if (gHUD.unk_14 < 0) {
        tmp = gHUD.unk_14 & 0x7f;
        gHUD.unk_14 = tmp;
        sub_0801C2F0(0x126, tmp);
    }
}

void sub_0801C2F0(u32 dest, u32 param_2) {
    u32 tensDigit;
#ifdef NON_MATCHING
    u32 onesDigit;
    union SplitDWord divRem;
#else
    FORCE_REGISTER(u32 onesDigit, r1);
    FORCE_REGISTER(union SplitDWord divRem, r0);
#endif

    dest = dest * 0x20 + 0x6010000;
    divRem = DivAndMod(param_2, 10);
    onesDigit = divRem.HALF_U.HI;
    tensDigit = divRem.HALF_U.LO;

    if (tensDigit >= 10)
        tensDigit = 9;

    DmaCopy32(3, gUnk_085C4620 + tensDigit * 0x8, dest, 0x8 * 4);
    DmaCopy32(3, gUnk_085C4620 + (onesDigit + 10) * 0x8, dest + 0x20, 0x8 * 4);
}

void DrawUI(void) {
#ifdef PC_PORT
    /* hide_top_hud: present the whole gameplay HUD as hidden to the four
     * BG0 draw passes below — each one then erases its own tiles through
     * the game's cutscene-hide paths (the HUD_HIDE_* branches), so no
     * stale pixels remain and un-hiding repaints via the same machinery
     * the game's EnablePauseMenu uses (RecoverUI resets the drawn flags;
     * DrawHearts repaints fully when unk_2 is 0). The override is scoped
     * to this call: gHUD.hideFlags itself is left alone because gameplay
     * logic reads it (CheckInitPauseMenu refuses to pause while it's
     * nonzero, scripts own it during cutscenes). Every DrawUI caller
     * renders the gameplay view (game.c states + subtask fade frames);
     * menu screens never call it, so their UI is untouched. */
    extern bool Port_Config_GetHideTopHud(void);
    static u8 sPrevHudHidden = 0;
    u8 savedHideFlags = gHUD.hideFlags;
    u8 hudHidden = Port_Config_GetHideTopHud() ? 1 : 0;
    if (hudHidden) {
        gHUD.hideFlags = HUD_HIDE_ALL;
    } else if (sPrevHudHidden) {
        RecoverUI(0, 0);
    }
    sPrevHudHidden = hudHidden;
#endif
    gHUD.unk_0 &= ~gHUD.hideFlags;
    DrawHearts();
    DrawChargeBar();
    DrawRupees();
    DrawKeys();
#ifdef PC_PORT
    gHUD.hideFlags = savedHideFlags;
#endif
    gHUD.unk_0 = 0;
    UpdateUIElements();
}

void InitUI(bool32 keepHealthAndRupees) {
    u32 health;
    u32 rupees;

    if (!keepHealthAndRupees) {
        health = gSave.stats.health >> 1;
        rupees = gSave.stats.rupees;
    } else {
        health = gHUD.health;
        rupees = gHUD.rupees;
    }
    MemClear(&gHUD, sizeof(HUD));
    gHUD.health = health;
    gHUD.rupees = rupees;
    gHUD.maxHealth = gSave.stats.maxHealth >> 1;
    LoadPaletteGroup(0xc);
    LoadGfxGroup(0x10);
    MemClear(&gBG0Buffer, sizeof(gBG0Buffer));
    gScreen.bg0.subTileMap = &gBG0Buffer;
    gScreen.bg0.control = 0x1f0c;
    gScreen.lcd.displayControl |= 0x100;
    gOAMControls.unk[0].unk7 = 1;
    gOAMControls.unk[0].unk6 = 1;
    gOAMControls.unk[1].unk6 = 1;
    gHUD.unk_13 = 0x7f;
    gHUD.unk_14 = 0x7f;
    gHUD.unk_8 = 0x7f;
    DrawHearts();
    DrawRupees();
    DrawChargeBar();
    DrawKeys();
    gHUD.buttonX[0] = 0xd0;
    gHUD.buttonX[1] = 0xb8;
    gHUD.buttonX[2] = 0xd8;
    gHUD.buttonY[0] = 0x1c;
    gHUD.buttonY[1] = 0x1c;
    gHUD.buttonY[2] = 0xe;
#ifdef TMC_3DS
    /* A, B, X and Y as the console's diamond (P2.6): B goes below between A
     * and Y, X above; Y and X are drawn from A (DrawHudXY). The diamond sits under
     * L, R and their labels. */
    gHUD.buttonX[0] = HUD_XY_A_X;
    gHUD.buttonY[0] = HUD_XY_DIAMOND_Y;
    gHUD.buttonX[1] = HUD_XY_A_X - HUD_XY_STEP;
    gHUD.buttonY[1] = HUD_XY_DIAMOND_Y + HUD_XY_STEP;
#endif
    // TODO why is this array cleared again? Is it filled by the function calls in the mean time?
    MemClear(gHUD.elements, sizeof(gHUD.elements));
    CreateUIElement(UI_ELEMENT_TEXT_R, 9);
    CreateUIElement(UI_ELEMENT_ITEM_A, 0);
    CreateUIElement(UI_ELEMENT_ITEM_B, 0);
    CreateUIElement(UI_ELEMENT_BUTTON_R, 0);
    CreateUIElement(UI_ELEMENT_BUTTON_B, 0);
    CreateUIElement(UI_ELEMENT_BUTTON_A, 0);
    CreateUIElement(UI_ELEMENT_EZLONAGSTART, 0);
    CreateUIElement(UI_ELEMENT_HEART, 0);
}

void RefreshUI(void) {
    gScreen.bg0.updated = 1;
}

void RecoverUI(u32 bottomPt, u32 topPt) {
    gHUD.unk_2 = 0;
    gHUD.unk_10 = 0;
    gHUD.unk_a = 0;
}

#if defined(TMC_3DS) && defined(MODE1_GBA_HEIGHT) && (MODE1_GBA_HEIGHT > 160)
/* Full View's rupees as "287/300": the wallet's size after the count. The widget moves three columns left, 21..28,
 * ending where it always did (the right eye's 3D shift cut column 29 off), and the 400 view's right band starts a
 * column earlier for it (virtuappu_mode1_ws_hud_right_native_x, 168..239). The HUD's own 8x16 digits are
 * packed at their inked width, outlines shared, and the slash is drawn in their colours; tiles 0x17a..0x17f, which
 * nothing in the game uses (message lines end at 0xe9, cutscene text is BG1). */
#define RUPEE_MAX_TILE 0x17a

/* Whether a shown BG keeps its map over those tiles: Mount Crenel's storm puts the rain's (BG1, screen base 29,
 * 0x600e800..0x600efff) right on them, and writing the max there turned its last rows into garbage. */
static bool RupeeMaxTilesTaken(void) {
    static const u8 kBlocks[4] = { 1, 2, 2, 4 };
    const u32 first = 0xc000 + RUPEE_MAX_TILE * 0x20, last = first + 6 * 0x20;
    const u16 controls[4] = { gScreen.bg0.control, gScreen.bg1.control, gScreen.bg2.control, gScreen.bg3.control };
    for (u32 bg = 0; bg < 4; bg++) {
        if ((gScreen.lcd.displayControl & (DISPCNT_BG0_ON << bg)) == 0)
            continue;
        const u32 start = ((controls[bg] >> 8) & 0x1f) * 0x800;
        const u32 end = start + kBlocks[controls[bg] >> 14] * 0x800;
        if (start < last && first < end)
            return true;
    }
    return false;
}

static bool RupeeMaxShown(void) {
    return Port_Widescreen_HudTargetViewWidth() == 400 && Port_Widescreen_HudTargetViewHeight() == 240 &&
           !RupeeMaxTilesTaken();
}

static u8 GlyphPixel(const u8* glyph, int x, int y) {
    if (x < 0 || x > 7 || y < 0 || y > 15) {
        return 0;
    }
    const u8 b = glyph[(y >> 3) * 0x20 + (y & 7) * 4 + (x >> 1)];
    return (x & 1) ? b >> 4 : b & 15;
}

/* Writes the max into the three cells' six tiles; false if it does not fit in 24 pixels. */
static bool RenderRupeeMax(u32 max, bool yellow) {
    const u8* font = (const u8*)gUnk_085C4620 + (yellow ? 0x500 : 0x280);
    static u8 canvas[16][24];
    static u32 tiles[6 * 8];
    u8 slash[16][8];
    u32 counts[16] = { 0 }, edges[16] = { 0 };
    int x, y, top = 16, bottom = -1;
    /* The digits' fill and outline: the commonest colour of inner pixels, and of pixels beside a clear one. */
    for (u32 d = 0; d < 10; d++) {
        const u8* g = font + d * 0x40;
        for (y = 0; y < 16; y++) {
            for (x = 0; x < 8; x++) {
                const u8 c = GlyphPixel(g, x, y);
                if (c == 0) {
                    continue;
                }
                if (y < top) top = y;
                if (y > bottom) bottom = y;
                const bool edge = !GlyphPixel(g, x - 1, y) || !GlyphPixel(g, x + 1, y) || !GlyphPixel(g, x, y - 1) ||
                                  !GlyphPixel(g, x, y + 1);
                (edge ? edges : counts)[c]++;
            }
        }
    }
    u32 fill = 1, outline = 1;
    for (u32 c = 1; c < 16; c++) {
        if (counts[c] > counts[fill]) fill = c;
        if (edges[c] > edges[outline]) outline = c;
    }
    if (bottom - top < 4) {
        return false;
    }
    /* The slash: one pixel of fill from the digits' bottom left to their top right, outlined. */
    memset(slash, 0, sizeof(slash));
    for (y = top + 1; y < bottom; y++) {
        slash[y][1 + (bottom - 1 - y) * 3 / (bottom - top - 2 > 0 ? bottom - top - 2 : 1)] = (u8)fill;
    }
    for (y = top; y <= bottom; y++) {
        for (x = 0; x < 8; x++) {
            if (slash[y][x] == fill) continue;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    const int ny = y + dy, nx = x + dx;
                    if (ny >= 0 && ny < 16 && nx >= 0 && nx < 8 && slash[ny][nx] == fill) slash[y][x] = (u8)outline;
                }
        }
    }
    /* Packed left to right, each glyph's first inked column over the last one of the glyph before. */
    const u32 digits[3] = { max / 100 % 10, max / 10 % 10, max % 10 };
    memset(canvas, 0, sizeof(canvas));
    int cursor = 0;
    for (int i = 0; i < 4; i++) {
        const u8* g = i ? font + digits[i - 1] * 0x40 : NULL;
        int left = 8, right = -1;
        for (x = 0; x < 8; x++)
            for (y = 0; y < 16; y++)
                if (i ? GlyphPixel(g, x, y) : slash[y][x]) {
                    if (x < left) left = x;
                    if (x > right) right = x;
                }
        if (right < 0) continue;
        if (cursor > 0) cursor--; /* the shared outline column */
        if (cursor + (right - left) >= 24) return false;
        for (x = left; x <= right; x++, cursor++)
            for (y = 0; y < 16; y++) {
                const u8 c = i ? GlyphPixel(g, x, y) : slash[y][x];
                if (c != 0 && (canvas[y][cursor] == 0 || c == fill)) canvas[y][cursor] = c;
            }
    }
    /* Into 4bpp tiles in RenderDigits' order: each cell's top tile, then its bottom one. */
    u8* out = (u8*)tiles;
    memset(tiles, 0, sizeof(tiles));
    for (int cell = 0; cell < 3; cell++)
        for (int half = 0; half < 2; half++)
            for (y = 0; y < 8; y++)
                for (x = 0; x < 8; x++) {
                    const u8 c = canvas[half * 8 + y][cell * 8 + x];
                    out[(cell * 2 + half) * 0x20 + y * 4 + (x >> 1)] |= (x & 1) ? (u8)(c << 4) : c;
                }
    DmaCopy32(3, tiles, 0x600c000 + RUPEE_MAX_TILE * 0x20, sizeof(tiles));
    return true;
}
#endif

void DrawRupees(void) {
    u32 cVar1;
    u32 temp;
    u32 temp2;
    u16* row1;
    u16* row2;
    static s32 sTilemapOffset;
    s32 tilemapOffset = HudBottomTilemapOffset();
#if defined(TMC_3DS) && defined(MODE1_GBA_HEIGHT) && (MODE1_GBA_HEIGHT > 160)
    /* With the max the widget starts three columns left (RenderRupeeMax); a change of layout or wallet repaints. */
    static s32 sLayout = 0;
    const s32 layout = RupeeMaxShown() ? 4 + (gSave.stats.walletType & 3) : 0;
    if (layout != 0) {
        tilemapOffset -= 3;
    }
    if (layout != sLayout) {
        MemClear(&gBG0Buffer[0x258 + sTilemapOffset], (sLayout != 0 ? 8 : 5) * sizeof(u16));
        MemClear(&gBG0Buffer[0x278 + sTilemapOffset], (sLayout != 0 ? 8 : 5) * sizeof(u16));
        sLayout = layout;
        sTilemapOffset = tilemapOffset;
        gHUD.unk_a = 0;
        gScreen.bg0.updated = 1;
    }
#endif

    if (tilemapOffset != sTilemapOffset) {
        MemClear(&gBG0Buffer[0x258 + sTilemapOffset], 5 * sizeof(u16));
        MemClear(&gBG0Buffer[0x278 + sTilemapOffset], 5 * sizeof(u16));
#if defined(TMC_3DS) && defined(MODE1_GBA_HEIGHT) && (MODE1_GBA_HEIGHT > 160)
        if (sLayout != 0) {
            MemClear(&gBG0Buffer[0x258 + 5 + sTilemapOffset], 3 * sizeof(u16));
            MemClear(&gBG0Buffer[0x278 + 5 + sTilemapOffset], 3 * sizeof(u16));
        }
#endif
        sTilemapOffset = tilemapOffset;
        gHUD.unk_a = 0;
        gScreen.bg0.updated = 1;
    }

    if (gHUD.hideFlags & HUD_HIDE_RUPEES) {
        if (gHUD.unk_a != 0) {
            gHUD.unk_a = 0;
            row1 = &gBG0Buffer[0x258 + tilemapOffset];
            row1[0] = 0;
            row1[1] = 0;
            row1[2] = 0;
            row1[3] = 0;
            row1[4] = 0;
            row2 = &gBG0Buffer[0x278 + tilemapOffset];
            row2[0] = 0;
            row2[1] = 0;
            row2[2] = 0;
            row2[3] = 0;
            row2[4] = 0;
#if defined(TMC_3DS) && defined(MODE1_GBA_HEIGHT) && (MODE1_GBA_HEIGHT > 160)
            if (layout != 0) {
                MemClear(&row1[5], 3 * sizeof(u16));
                MemClear(&row2[5], 3 * sizeof(u16));
            }
#endif
            gScreen.bg0.updated = 1;
        }
    } else {
        if (gHUD.unk_a == 0) {
            gHUD.unk_a = 2;
            row1 = &gBG0Buffer[0x258 + tilemapOffset];
            row2 = &gBG0Buffer[0x278 + tilemapOffset];
            row1[0] = temp2 = gWalletSizes[gSave.stats.walletType].iconStartTile;
            row1[1] = temp2 + 1;
            row2[0] = temp2 + 2;
            row2[1] = temp2 + 3;
            temp2 = 0xf070;
            row1[2] = temp2;
            row2[2] = temp2 + 1;
            row1[3] = temp2 + 2;
            row2[3] = temp2 + 3;
            row1[4] = temp2 + 4;
            row2[4] = temp2 + 5;
#if defined(TMC_3DS) && defined(MODE1_GBA_HEIGHT) && (MODE1_GBA_HEIGHT > 160)
            if (layout != 0) {
                const bool fits = RenderRupeeMax(gWalletSizes[gSave.stats.walletType & 3].size, false);
                for (u32 cell = 0; cell < 3; cell++) {
                    row1[5 + cell] = fits ? (u16)(0xf000 | (RUPEE_MAX_TILE + cell * 2)) : 0;
                    row2[5 + cell] = fits ? (u16)(0xf000 | (RUPEE_MAX_TILE + cell * 2 + 1)) : 0;
                }
            }
#endif
            gScreen.bg0.updated = 1;
            cVar1 = 1;
        } else {
            cVar1 = 0;
        }

        if (gHUD.rupees != gSave.stats.rupees) {
            if (gHUD.rupees < gSave.stats.rupees) {
                gHUD.rupees++;
            } else {
                gHUD.rupees--;
            }
            cVar1 = 2;
        }
        switch (cVar1) {
            case 2:
                temp = gHUD.unk_c;
                temp &= 3;
                if ((temp) == 0) {
                    SoundReq(SFX_RUPEE_GET);
                }
            case 1:
                RenderDigits(0x70, gHUD.rupees, gWalletSizes[(u32)gSave.stats.walletType].size <= gHUD.rupees, 3);
                cVar1 = gHUD.unk_c + 1;
            default:
                gHUD.unk_c = cVar1;
                break;
        }
    }
}

/**
 * Draw icon with text for rupees or keys
 */
void RenderDigits(u32 iconVramIndex, u32 count, u32 isTextYellow, u32 digits) {
    int iVar2;
    int iVar3;
    u8* puVar4;
    u32 digit;
    vu32* ptr;
    vu32* ptr2;
#ifdef NON_MATCHING
    union SplitDWord divRem;
#else
    FORCE_REGISTER(union SplitDWord divRem, r0);
#endif

    puVar4 = RupeeKeyDigits;
#ifdef PC_PORT
    puVar4 = (u8*)((const u8*)gUnk_085C4620 + 0x500);
#endif
    if (isTextYellow == 0) {
        puVar4 -= 0x280;
    }
    iVar3 = (iconVramIndex & 0x3ff) * 0x20;
    iVar2 = iVar3 + 0x600c000;
    switch (digits) {
        case 3:
            divRem = DivAndMod(count, 100);
            digit = divRem.HALF_U.LO;
            count = divRem.HALF_U.HI;
            DmaCopy32(3, puVar4 + digit * 0x40, iVar2, 0x10 * 4);
            iVar2 += 0x40;
        case 2:
            divRem = DivAndMod(count, 10);
            digit = divRem.HALF_U.LO;
            count = divRem.HALF_U.HI;
            DmaCopy32(3, puVar4 + digit * 0x40, iVar2, 0x10 * 4);
            iVar2 += 0x40;
    }

    DmaCopy32(3, puVar4 + count * 0x40, iVar2, 0x10 * 4);
}

void EraseHearts(void) {
    u32* ptr;
    s32 index;

    if (gHUD.unk_2 != 0) {
        gHUD.unk_2 = 0;
        if (gHUD.maxHealth > 10 * 4) {
            index = 2;
        } else {
            index = 1;
        }
        ptr = (u32*)&gBG0Buffer[0x20];
        do {
            ptr[0] = 0;
            ptr[1] = 0;
            ptr[2] = 0;
            ptr[3] = 0;
            ptr[4] = 0;
            ptr[5] = 0;
            ptr += 0x10;
            index--;
        } while (index > 0);
        gScreen.bg0.updated = 1;
    }
}

void DrawHearts(void) {
    s32 health;
    s32 uVar1;
    s32 uVar2;
    u32 uVar6;
    s32 maxHealth;
    s32 tmp1;
    u16* ptr;

    if (gHUD.hideFlags & HUD_HIDE_HEARTS) {
        EraseChargeBar();
        EraseHearts();
        return;
    }
    maxHealth = gSave.stats.maxHealth / 2;
    if (maxHealth != gHUD.maxHealth) {
        gHUD.maxHealth = maxHealth;
        EraseChargeBar();
        EraseHearts();
    }
    if (gSave.stats.health != 1) {
        health = gSave.stats.health / 2;
    } else {
        health = 1;
    }
    if (health > maxHealth) {
        health = maxHealth;
    }
    maxHealth = 0;
    if (health != gHUD.health) {
        maxHealth = 1;
        if (health > gHUD.health) {
            maxHealth = 2;
        }
    }

    switch (maxHealth) {
        case 2:
            uVar1 = gHUD.unk_5++;
            if ((uVar1 & 1) == 0) {
                if ((uVar1 & 7) == 0) {
                    SoundReq(SFX_HEART_GET);
                }
                gHUD.health++;
            } else {
                maxHealth = 0;
            }
            break;
        case 1:
            gHUD.health--;
            // fallthough
        default:
            gHUD.unk_5 = 0;
            break;
    }
    if ((gHUD.unk_2 == 0) || (maxHealth != 0)) {
        gHUD.unk_2 = 2;
        uVar2 = gHUD.health / 4;
        if (uVar2 > 10) {
            tmp1 = 10;
            uVar6 = uVar2 - 10;
        } else {
            tmp1 = uVar2;
            uVar6 = 0;
        }

        maxHealth = gHUD.maxHealth / 4;
        uVar1 = maxHealth;
        if (maxHealth > 10) {
            maxHealth = 10;
        }

        if (uVar1 - 10 > 0) {
            ptr = &gBG0Buffer[0x40];
            *ptr = 0xf010;
            DmaSet(3, gUnk_080C8F2C + (10 - uVar6), ptr + 1, (uVar1 - 10) | 0x80000000);
        }
        ptr = &gBG0Buffer[0x20];
        *ptr = 0xf010;

        DmaSet(3, gUnk_080C8F2C + (10 - tmp1), ptr + 1, maxHealth | 0x80000000);

        if ((gHUD.health & 3) != 0) {
            if (9 < uVar2) {
                uVar2 -= 10;
                ptr += 0x20;
            }
            ptr[uVar2 + 1] = ((gHUD.health & 3) + 0x11) | 0xf000;
        }
        gScreen.bg0.updated = 1;
    }
}

void EraseChargeBar(void) {
    u32* ptr;

    if (gHUD.unk_6 != 0) {
        gHUD.unk_6 = 0;
        if (gHUD.maxHealth > 10 * 4) {
            ptr = (u32*)&gBG0Buffer[0x60];
        } else {
            ptr = (u32*)&gBG0Buffer[0x40];
        }
        ptr[0] = 0;
        ptr[1] = 0;
        ptr[2] = 0;
        ptr[3] = 0;
        ptr[4] = 0;
        ptr[5] = 0;
        gScreen.bg0.updated = 1;
    }
}

void DrawChargeBar(void) {
    bool32 tmp1;
    u16* BufferPos;
    // these names are almost certainly inaccurate
    u32 chargeTime;
    u32 chargeState;
    u32 chargeFrame;
    union SplitDWord divRem;

    tmp1 = FALSE;
    if (!(gHUD.hideFlags & HUD_HIDE_CHARGE_BAR))
        tmp1 = gPlayerState.chargeState.action != 0;
    if (!tmp1) {
        EraseChargeBar();
        return;
    }
    if (gHUD.maxHealth > 10 * 4)
        BufferPos = &gBG0Buffer[0x60];
    else
        BufferPos = &gBG0Buffer[0x40];

    chargeTime = Div(gPlayerState.chargeState.chargeTimer + 19, 20);
    if (chargeTime > 40)
        chargeTime = 40;

    if (gHUD.unk_6 == 0 || gHUD.unk_7 != chargeTime) {
        gHUD.unk_6 = 1;
        gHUD.unk_7 = chargeTime;

        divRem = DivAndMod(chargeTime, 4);
        chargeState = divRem.HALF_U.LO;
        chargeFrame = divRem.HALF_U.HI;

        BufferPos[0] = 0xf016;
        BufferPos[11] = 0xf416;
        DmaSet(3, &gUnk_080C8F54[10 - chargeState], BufferPos + 1, 0x8000000a);
        if (chargeFrame != 0)
            BufferPos[chargeState + 1] = ((chargeFrame + 0x17U) & 0x3ff) | 0xf000;
        gScreen.bg0.updated = 1;
    }

    switch (gPlayerState.chargeState.action) {
        case 4:
        case 5:
            gHUD.unk_9 += (gPlayerState.chargeState.action == 4) ? 2 : 1;
            chargeState = gHUD.unk_9 >> 4 & 3;
            break;
        default:
            chargeState = 0;
            break;
    }

    if (chargeState == gHUD.unk_8)
        return;

    gHUD.unk_8 = chargeState;

    BufferPos = (u16*)(VRAM + 0xc2c0);
#ifdef PC_PORT
    {
        /* gUnk_080C8F7C is a packed table of USA GBA addresses in the
         * generated const stub.  Reading it as host pointers is wrong on
         * 64-bit, and resolving those absolute addresses also selects USA
         * art from an EU ROM.  Start from the compiled USA blob offset and
         * use the same runtime remap table as every other compiled gfx
         * offset. */
        u32 gfxOffset = Port_RemapGfxOffset(Port_ChargeBarUsaGfxOffset(chargeState));
        uintptr_t romBase = (uintptr_t)gRomData;
        uintptr_t gfxBase = (uintptr_t)gGlobalGfxAndPalettes;
        uintptr_t romEnd = romBase + (uintptr_t)gRomSize;

        /* Validate both the blob base and the complete 0xc0-byte frame.
         * This fails closed during startup or for a truncated/wrong ROM
         * instead of feeding DMA an out-of-range host pointer. */
        if (gRomData != NULL && gGlobalGfxAndPalettes != NULL && romEnd >= romBase && gfxBase >= romBase &&
            gfxBase <= romEnd && (uintptr_t)gfxOffset <= romEnd - gfxBase &&
            PORT_CHARGE_BAR_FRAME_BYTES <= romEnd - gfxBase - (uintptr_t)gfxOffset) {
            DmaSet(3, gGlobalGfxAndPalettes + gfxOffset, BufferPos, 0x84000030);
        }
    }
#else
    DmaSet(3, gUnk_080C8F7C[chargeState], BufferPos, 0x84000030);
#endif
}

void DrawKeys(void) {
    u16* row1;
    u16* row2;
    u32 temp;
    static s32 sTilemapOffset;
    s32 tilemapOffset = HudBottomTilemapOffset();

    if (tilemapOffset != sTilemapOffset) {
        MemClear(&gBG0Buffer[0x219 + sTilemapOffset], 4 * sizeof(u16));
        MemClear(&gBG0Buffer[0x239 + sTilemapOffset], 4 * sizeof(u16));
        sTilemapOffset = tilemapOffset;
        gHUD.unk_10 = 0;
        gScreen.bg0.updated = 1;
    }

    if (!(((gHUD.hideFlags & HUD_HIDE_KEYS) == 0) && (AreaHasKeys()))) {
        if (gHUD.unk_10 != 0) {
            gHUD.unk_10 = 0;
            row1 = &gBG0Buffer[0x219 + tilemapOffset];
            row1[0] = 0;
            row1[1] = 0;
            row1[2] = 0;
            row1[3] = 0;
            row1[0x20] = 0;
            row1[0x21] = 0;
            row1[0x22] = 0;
            row1[0x23] = 0;
            gScreen.bg0.updated = 1;
        }
    } else {
        if (gHUD.unk_10 == 0) {
            row1 = &gBG0Buffer[0x219 + tilemapOffset];
            row2 = &gBG0Buffer[0x239 + tilemapOffset];
            temp = 0xf01c;
            row1[0] = temp;
            row1[1] = temp + 1;
            row2[0] = temp + 2;
            row2[1] = temp + 3;
            temp = 0xf076;
            row1[2] = temp;
            row2[2] = temp + 1;
            row1[3] = temp + 2;
            row2[3] = temp + 3;
            gScreen.bg0.updated = 1;
        }
        if ((gHUD.dungeonKeys != gSave.dungeonKeys[gArea.dungeon_idx]) || (gHUD.unk_10 == 0)) {
            gHUD.unk_10 = 2;
            gHUD.dungeonKeys = gSave.dungeonKeys[gArea.dungeon_idx];
            RenderDigits(0x76, gHUD.dungeonKeys, 0, 2);
        }
    }
}

void CreateUIElement(u32 type, u32 type2) {
    u32 index;
    UIElement* element;

    for (index = 0; index < MAX_UI_ELEMENTS; index++) {

        element = gHUD.elements;
        element += index;

        if (!element->used) {
            element->type = type;
            element->type2 = type2;
            element->frameIndex = 0xff;
            element->used = 1;
            element->unk_1a = gUIElementDefinitions[type].unk_4;
            // Permuter trickery. TODO find something more senseful?
            index = type;
            element->buttonElementId = gUIElementDefinitions[index].buttonElementId;
            return;
        }
    }
}

void sub_0801CAB8(UIElement* element, Frame* frame) {
    element->framePtr = frame;
    element->duration = frame->duration;
    element->spriteSettings = frame->spriteSettings.raw;
    element->frameSettings = frame->frameSettings.raw;
    sub_0801CAFC(element, frame->index);
}

void sub_0801CAD0(UIElement* element) {
    if (--element->duration == 0) {
        Frame* frame = element->framePtr;
        if ((s8)frame->frameSettings.raw < 0) {
            frame -= frame[1].index;
        }
        sub_0801CAB8(element, frame + 1);
    }
}

void sub_0801CAFC(UIElement* element, u32 frameIndex) {
    UIElementDefinition* definition = &gUIElementDefinitions[element->type];
    if (frameIndex != element->frameIndex) {
        element->frameIndex = frameIndex;
        sub_0801CB20(element, definition);
    }
}

void sub_0801CB20(UIElement* element, UIElementDefinition* definition) {
    if (definition->unk_e == 0) {
        const SpritePtr* ptr = Port_GetSpritePtr(definition->spriteIndex);
        if (ptr == NULL || ptr->frames == NULL || ptr->ptr == NULL) {
            element->unk_0_2 = 0;
            return;
        }
        SpriteFrame* frame = &ptr->frames[element->frameIndex];
        u32* firstTile = (u32*)(ptr->ptr + frame->firstTileIndex * 0x20);
        u8 numTiles = frame->numTiles;
        if (numTiles == 0) {
            element->unk_0_2 = 0;
        } else {
            if ((element->numTiles != numTiles) || (element->firstTile != firstTile)) {
                element->firstTile = firstTile;
                element->unk_0_2 = 1;
            }
        }
        element->numTiles = numTiles;
    }
}

void ButtonUIElement(UIElement* element) {
    ButtonUIElement_Actions[element->action](element);
}

void ButtonUIElement_Action0(UIElement* element) {
    element->x = HudButtonTargetX(element->type);
    element->y = gHUD.buttonY[element->type] - 0x20;
    element->action = 1;
    element->unk_0_1 = 1;
    sub_0801CAFC(element, element->type);
}

void ButtonUIElement_Action1(UIElement* element) {
    u32 MAX_MOVEMENT;
    s32 y;
    u32 y_diff;
    s32 x;
    u32 x_diff;

    MAX_MOVEMENT = (!element->type2) ? 4 : 8;

    if (element->type2 == 0 && (((gHUD.hideFlags >> element->type) & 1) || (gMessage.state & MESSAGE_ACTIVE) != 0)) {
        y = (s16)gHUD.buttonY[element->type] - 0x28;
#ifdef TMC_3DS
        /* The diamond sits lower than the game's A/B row (0x1c): hide every
         * button as far up as A/B went, or B, Y and the bottom of A stay on
         * screen through a message. X (above A) follows A off the top. */
        if (y > 0x1c - 0x28) {
            y = 0x1c - 0x28;
        }
#endif
    } else {
        y = (s16)gHUD.buttonY[element->type];
    }

    y -= (s16)element->y;
    y_diff = (y > 0) ? y : -y;

    if ((s32)MAX_MOVEMENT <= (s32)y_diff) {
        y_diff = MAX_MOVEMENT;
    }

    y_diff *= sub_08000E44(y);

    if (y_diff != 0) {
        element->y += y_diff;
    }

    x = HudButtonTargetX(element->type);
    x -= (short)element->x;
    x_diff = (x < 0) ? -x : x;

    if ((int)MAX_MOVEMENT <= (int)x_diff) {
        x_diff = MAX_MOVEMENT;
    }

    x_diff *= sub_08000E44(x);

    if (x_diff != 0) {
        element->x += x_diff;
    }
}

u32 sub_0801CC80(UIElement* element) {
    u8 type = element->type;
    u32 buttonId = (type ^ 3) != 0;
    u32 itemId = gSave.stats.equipped[buttonId];
    if (ItemIsBottle(itemId)) {
        itemId = gSave.stats.bottles[itemId - ITEM_BOTTLE1];
    }
    return itemId;
}

void ItemUIElement(UIElement* element) {
    u32 itemMaxNumber;
    u32 itemId;
    UIElement* element2;
    u32 uVar5;
    u32 playerItemCount;
    u8* psVar8;
    u32 uiElementType;

    element->unk_0_1 = 0;
    itemId = sub_0801CC80(element);
    if (itemId == 0) {
        return;
    }

    if (element->unk_8 != itemId) {
#ifdef PC_PORT
        /* itemId comes raw from gSave (equipped items / bottles); the host
         * gSpriteAnimations_322 table has 128 slots and the fetched Frame*
         * is dereferenced immediately. pauseMenu's GetSpriteAnimation322
         * already rejects >= 128; this HUD path lacked the same bound. */
        if (itemId >= 128) {
            return;
        }
#endif
        element->unk_8 = itemId;
        sub_0801CAB8(element, gSpriteAnimations_322[itemId]);
    }

    if (element->type ^ 3) {
        uiElementType = 1;
    } else {
        uiElementType = 0;
    }

    psVar8 = &gHUD.unk_13;
    if (uiElementType != 0) {
        psVar8 = &gHUD.unk_14;
    }

    switch ((s32)element->unk_8) {
        case 7:
        case 8:
            playerItemCount = gSave.stats.bombCount;
            if (*psVar8 != playerItemCount) {
                *psVar8 = playerItemCount + 0x80;
            }
            itemMaxNumber = gBombBagSizes[gSave.stats.bombBagType];
            break;
        case 9:
        case 10:
            playerItemCount = gSave.stats.arrowCount;
            if (*psVar8 != playerItemCount) {
                *psVar8 = playerItemCount + 0x80;
            }
            itemMaxNumber = gQuiverSizes[gSave.stats.quiverType];
            break;
        default:
            itemMaxNumber = 1;
            playerItemCount = 0;
            break;
    }

    uVar5 = 3;
    if (itemMaxNumber <= playerItemCount) {
        uVar5 = 4;
    }
    element->unk_18 = uVar5;
    element2 = FindUIElement(uiElementType);
    if (element2 != 0) {
        element->x = element2->x;
        element->y = element2->y;
        element->unk_0_1 = 1;
        sub_0801CAD0(element);
    }
}

void TextUIElement(UIElement* element) {
    UIElement* buttonUIElement;
    u32 frameIndex;

    if (element->type2 == 9) {
        frameIndex = gHUD.rActionPlayerState;
        if (frameIndex == R_ACTION_NONE) {
            switch (gArea.portal_mode) {
                case 2:
                    frameIndex = R_ACTION_SHRINK;
                    break;
                case 3:
                    frameIndex = R_ACTION_GROW;
                    break;
                default:
                    frameIndex = gHUD.rActionInteractObject;
                    break;
            }
        }
        gHUD.buttonText[2] = frameIndex;
    }
    frameIndex = gHUD.buttonText[element->buttonElementId];
    element->unk_0_1 = 0;
    if (frameIndex != 0) {
        frameIndex += gUnk_080C9044[gSaveHeader->language];
        sub_0801CAFC(element, frameIndex);
        buttonUIElement = FindUIElement(element->buttonElementId);
        if (buttonUIElement != NULL) {
            element->x = buttonUIElement->x;
            element->y = buttonUIElement->y;
            element->unk_0_1 = 1;
        }
    }
}

UIElement* FindUIElement(u32 type) {
    UIElement* element;
    u32 index;
    for (index = 0; index < MAX_UI_ELEMENTS; index++) {
        element = &gHUD.elements[index];
        if (element->used != 0 && type == element->type) {
            return element;
        }
    }
    return NULL;
}

void HeartUIElement(UIElement* element) {
    s32 tmp;
    u32 x;
    u16 y;
    u32 health;
    u32 frameIndex;
    element->unk_0_1 = 0;
    if (((gHUD.hideFlags & HUD_HIDE_HEARTS) == 0) && ((gMessage.state & MESSAGE_ACTIVE) == 0)) {
        health = gHUD.health;
        if (health != 0) {
            element->unk_0_1 = 1;
            // Calculate the position for this heart.
            tmp = ((health + 3) >> 2) * 8;
            x = tmp + 3;
            y = 0xc;
            if (health > 0x28) {
                y = 0x14;
                x = tmp - 0x4d;
            }
            element->x = x;
            element->y = y;
            if ((health & 3) == 0) {
                frameIndex = 4; // Full heart
            } else {
                frameIndex = health & 3; // Quarters
            }
            sub_0801CAFC(element, frameIndex + 0x71);
        }
    }
}

void EzloNagUIElement(UIElement* element) {
#ifdef PC_PORT
    if (element->action != 0) {
        element->y = Port_Widescreen_HudTargetViewHeight() - 0x10;
    }
#endif
    EzloNagUIElement_Actions[element->action](element);
}

void EzloNagUIElement_Action0(UIElement* element) {
    if (gHUD.ezloNagFuncIndex == 1) {
        gHUD.ezloNagFuncIndex = 2;
        element->x = 0x10;
#ifdef PC_PORT
        element->y = Port_Widescreen_HudTargetViewHeight() - 0x10;
#else
        element->y = 0x90;
#endif
        element->unk_6 = 0;
        element->type = UI_ELEMENT_EZLONAGSTART;
        element->action = 1;
        element->unk_0_1 = 1;
        sub_0801CAB8(element, gUnk_080C9094);
    }
}

void EzloNagUIElement_Action1(UIElement* element) {
    u32 tmp = gUnk_080C9058[element->unk_6++];
    sub_0805ECEC(0, tmp, tmp, 0);
    if (tmp == 0) {
        element->action = 2;
        element->type = UI_ELEMENT_EZLONAGACTIVE;
        gHUD.ezloNagFuncIndex = 3;
        SoundReq(SFX_EZLO_UI);
    }
}

void EzloNagUIElement_Action2(UIElement* element) {
    if (gHUD.ezloNagFuncIndex >= 5 || (gMessage.state & MESSAGE_ACTIVE)) {
        element->action = 0;
        element->unk_0_1 = 0;
        return;
    }
    sub_0801CAD0(element);
    if (element->frameSettings == 1) {
        gHUD.ezloNagFuncIndex = 4;
    }
}

#ifdef PC_PORT
/*
 * PC_PORT: UI element definitions use native function pointers,
 * initialized at runtime to avoid being clobbered by MemClear.
 */
UIElementDefinition gUIElementDefinitions[11];

void Port_InitUIElementDefinitions(void) {
    const u16 itemSpriteIndex = Port_RemapSpriteIndex(322u);
    const u16 buttonSpriteIndex = Port_RemapSpriteIndex(505u);
    /* [0] UI_ELEMENT_BUTTON_A */
    gUIElementDefinitions[0] =
        (UIElementDefinition){ 0x0000, 0x0000, 0x0100, buttonSpriteIndex, ButtonUIElement, 0, 14, 1, 0 };
    /* [1] UI_ELEMENT_BUTTON_B */
    gUIElementDefinitions[1] =
        (UIElementDefinition){ 0x0000, 0x0000, 0x0100, buttonSpriteIndex, ButtonUIElement, 1, 14, 1, 0 };
    /* [2] UI_ELEMENT_BUTTON_R */
    gUIElementDefinitions[2] =
        (UIElementDefinition){ 0x0000, 0x0000, 0x0100, buttonSpriteIndex, ButtonUIElement, 2, 14, 1, 0 };
    /* [3] UI_ELEMENT_ITEM_A */
    gUIElementDefinitions[3] = (UIElementDefinition){ 0x0000, 0x0000, 0x011A, itemSpriteIndex, ItemUIElement, 0, 8, 0, 0 };
    /* [4] UI_ELEMENT_ITEM_B */
    gUIElementDefinitions[4] = (UIElementDefinition){ 0x0000, 0x0000, 0x0126, itemSpriteIndex, ItemUIElement, 1, 8, 0, 0 };
    /* [5] UI_ELEMENT_TEXT_R */
    gUIElementDefinitions[5] = (UIElementDefinition){ 0x0000, 0x0000, 0x010E, itemSpriteIndex, TextUIElement, 2, 12, 0, 0 };
    /* [6] UI_ELEMENT_HEART */
    gUIElementDefinitions[6] = (UIElementDefinition){ 0x0000, 0x0000, 0x0122, itemSpriteIndex, HeartUIElement, 0, 4, 0, 0 };
    /* [7] UI_ELEMENT_EZLONAGSTART */
    gUIElementDefinitions[7] = (UIElementDefinition){ 0x0300, 0x0000, 0x012E, itemSpriteIndex, EzloNagUIElement, 0, 8, 0, 0 };
    /* [8] UI_ELEMENT_EZLONAGACTIVE */
    gUIElementDefinitions[8] = (UIElementDefinition){ 0x0000, 0x0000, 0x012E, itemSpriteIndex, EzloNagUIElement, 0, 8, 0, 0 };
    /* [9] UI_ELEMENT_TEXT_A */
    gUIElementDefinitions[9] = (UIElementDefinition){ 0x0000, 0x0000, 0x011A, itemSpriteIndex, TextUIElement, 0, 12, 0, 0 };
    /* [10] UI_ELEMENT_TEXT_B */
    gUIElementDefinitions[10] = (UIElementDefinition){ 0x0000, 0x0000, 0x0126, itemSpriteIndex, TextUIElement, 1, 12, 0, 0 };
}

void (*const ButtonUIElement_Actions[])(UIElement*) = {
    ButtonUIElement_Action0,
    ButtonUIElement_Action1,
};

void (*const EzloNagUIElement_Actions[])(UIElement*) = {
    EzloNagUIElement_Action0,
    EzloNagUIElement_Action1,
    EzloNagUIElement_Action2,
};
#endif
