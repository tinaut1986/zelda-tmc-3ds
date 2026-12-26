/**
 * @file itemUtils.c
 *
 * @brief Item Utils
 */
#include "item.h"
#include "game.h"
#include "itemMetaData.h"
#include "sound.h"
#include "save.h"
#include "object.h"
#include "asm.h"
#include "common.h"
#include "room.h"
#include "physics.h"
#include "player.h"
#include "enemy.h"
#include "message.h"
#include "main.h"
#include "ui.h"

#ifdef PC_PORT
#include "port_softslots.h"
#include "port_bomb_compat.h"
#include "port_save.h"
#include "port_roll_attack_macro.h"
#include <stdbool.h>
#endif

#ifdef TMC_3DS
#include "port_turbo_button.h"

extern int Port_Config_GetTurboButton(void);
#endif

const Wallet gWalletSizes[] = {
    { 100, 0xf060 },
    { 300, 0xf064 },
    { 500, 0xf068 },
    { 999, 0xf06c },
};
const u8 gBombBagSizes[] = {
    10,
    30,
    50,
    99,
};
const u8 gQuiverSizes[] = {
    30,
    50,
    70,
    99,
};
const u16 gUnk_080FD5A8[] = { 1, 5, 20, 50, 100, 200 };

u32 GetSaleItemConfirmMessageID(u32 item) {
    const struct_080FD964* table = gUnk_080FD964;
#ifdef MULTI_REGION
    if (REGION_IS_EU) {
        table = gUnk_080FD964_eu;
    }
#endif
    const struct_080FD964* ptr = &table[item];
    return ptr->saleItemConfirmMessageId;
}

s32 GetItemPrice(u32 item) {
    const struct_080FD964* table = gUnk_080FD964;
#ifdef MULTI_REGION
    if (REGION_IS_EU) {
        table = gUnk_080FD964_eu;
    }
#endif
    const struct_080FD964* ptr = &table[item];
    return ptr->itemPrice;
}

u32 GiveItem(u32 item, u32 param_2) {
    u32 uVar4;
    u32 result;
    u32 uVar9;
    const ItemMetaData* metaData;

    uVar4 = GetInventoryValue(item);
    metaData = &gItemMetaData[item];

    if (uVar4 == 0) {
        result = *(u16*)&metaData->textId;
    } else {
        result = *(u16*)&metaData->unk6;
    }
    if (!ItemIsBottle(item)) {
        PutItemOnSlot(item);
        if (uVar4 == 0) {
            SetInventoryValue(item, 1);
        }
    }
    switch (metaData->unk1) {
        case 0:
        default:
            break;
        case 1:
            ModHealth(metaData->unk2);
            SoundReq(SFX_HEART_GET);
            break;
        case 2:
            ModRupees((u32)gUnk_080FD5A8[metaData->unk2]);
            SoundReq(SFX_RUPEE_GET);
            break;
        case 3:
            uVar9 = 0;
            while (TRUE) {
                if (3 < uVar9) {
                    return result;
                }
                if (GetInventoryValue(ITEM_BOTTLE1 + uVar9) == 0)
                    break;
                uVar9++;
            }
            item = ITEM_BOTTLE1 + uVar9;
            if (gSave.stats.bottles[uVar9] == 0) {
                gSave.stats.bottles[uVar9] = 0x20;
            }
            SetInventoryValue(item, 1);
            PutItemOnSlot(item);
            break;
        case 4:
            uVar9 = 0;
            while (gSave.stats.bottles[uVar9] != 0x20) {
                uVar9++;
                if (3 < uVar9) {
                    return result;
                }
            }
            if (3 < uVar9) {
                break;
            }
            gSave.stats.bottles[uVar9] = (u8)item;
            SetInventoryValue(item, 1);
            SoundReq(SFX_ITEM_GET);
            break;
        case 5:
            ModDungeonKeys(1);
            SoundReq(SFX_103);
            break;
        case 6: // dungeon item (map 0x1 / compass 0x2 / big key 0x4)
            gSave.dungeonItems[gArea.dungeon_idx] |= metaData->unk2;
            break;
        case 0xd:
            AddKinstoneToBag(0x72);
            break;
        case 0x12:
            if (item == ITEM_BOOMERANG) {
                SetInventoryValue(ITEM_MAGIC_BOOMERANG, 0);
            } else {
                SetInventoryValue(ITEM_BOOMERANG, 0);
            }
        case 0x11:
            LoadItemGfx();
            break;
        case 7:
            if (item == ITEM_BOMBS) {
                SetInventoryValue(ITEM_REMOTE_BOMBS, 0);
            } else {
                SetInventoryValue(ITEM_BOMBS, 0);
            }
            ModBombs(99);
            LoadItemGfx();
            break;
        case 8:
#ifdef PC_PORT
            /* Also recover when a legacy diagnostic state bypassed file select. */
            if (uVar4 != 0 && Port_BombInventoryNeedsRepair(&gSave, !Port_Save_IsStandardProfile()) &&
                Port_Save_PreserveBeforeBombInventoryRepair() &&
                Port_RepairBombInventory(&gSave, !Port_Save_IsStandardProfile())) {
                PutItemOnSlot(ITEM_BOMBS);
            }
#endif
            if (uVar4 == 0) {
                SetInventoryValue(ITEM_BOMBS, 1);
                PutItemOnSlot(7);
            } else {
                gSave.stats.bombBagType++;
                if (3 < gSave.stats.bombBagType) {
                    gSave.stats.bombBagType = 3;
                }
            }
            ModBombs(99);
            break;
        case 9:
            ModBombs(metaData->unk2);
            SoundReq(SFX_103);
            break;
        case 0xb:
            if (GetInventoryValue(ITEM_LARGE_QUIVER) == 0) {
                SetInventoryValue(ITEM_LARGE_QUIVER, 1);
            }
            ModArrows(99);
            LoadItemGfx();
            break;
        case 0xa:
            gSave.stats.quiverType++;
            if (3 < gSave.stats.quiverType) {
                gSave.stats.quiverType = 3;
            }
            ModArrows(99);
            break;
        case 0xc:
            ModArrows(metaData->unk2);
            SoundReq(SFX_103);
            break;
        case 0x0e:
            SetInventoryValue(ITEM_SHELLS, 1);
            ModShells(param_2);
            SoundReq(SFX_103);
            break;
        case 0x0f:
            AddKinstoneToBag(param_2);
            break;
        case 0x10:
            gSave.stats.walletType++;
            if (gSave.stats.walletType < 4) {
                break;
            }
            gSave.stats.walletType = 3;
            break;
    }
    return result;
}

// TODO Adapt ItemMetaData struct
void sub_08054288(s32 param_1) {
    const ItemMetaData* ptr1 = gItemMetaData;
    u16* ptr = (u16*)&((ptr1)[param_1]);
    MessageFromTarget(ptr[3]);
}

u32 getItemMetaDataGetTextIndex(s32 itemIndex) {
    const ItemMetaData* ptr1 = gItemMetaData;
    u16* ptr = (u16*)&((ptr1)[itemIndex]);
    return ptr[2];
}

u32 IsMinishItem(u32 param_1) {
    const ItemMetaData* ptr1 = gItemMetaData;
    u8* ptr = (u8*)&((ptr1)[param_1]);
    return ptr[3] & 1;
}

void ModShells(s32 shells) {
    if (shells == 0) {
        shells = 1;
    }
    shells += gSave.stats.shells;
    if (shells < 0) {
        shells = 0;
    } else {
#ifdef PC_PORT
        /* Reborn parity: raised shells cap to 9999 when the toggle is
         * on (default), original 999 when off. Clean-room from the
         * upstream README. */
        extern bool Port_Reborn_IsEnabled(int feat);
        s32 cap = Port_Reborn_IsEnabled(0 /* REBORN_FEAT_SHELLS_9999 */) ? 9999 : 999;
#else
        const s32 cap = 999;
#endif
        if (cap < shells) {
            shells = cap;
        }
    }
    gSave.stats.shells = shells;
}

void ModBombs(s32 bombs) {
    s32 bombCount = bombs;
    s32 bagSize;
    bombCount += gSave.stats.bombCount;
    bagSize = gBombBagSizes[gSave.stats.bombBagType];
    if (bombCount < 0) {
        bombCount = 0;
    } else if (bagSize < bombCount) {
        bombCount = bagSize;
    }
    gSave.stats.bombCount = bombCount;
}

void ModArrows(s32 arrows) {
    s32 quiverSize;
    s32 arrowCount = arrows;
    arrowCount += gSave.stats.arrowCount;
    quiverSize = gQuiverSizes[gSave.stats.quiverType];
    if (arrowCount < 0) {
        arrowCount = 0;
    } else if (quiverSize < arrowCount) {
        arrowCount = quiverSize;
    }
    gSave.stats.arrowCount = arrowCount;
}

/**
 * @brief Returns the slot the item is equipped in.
 *
 * 0: A
 * 1: B
 * 2: Not equipped
 */
u32 IsItemEquipped(u32 itemId) {
    EquipSlot equipSlot;

#ifdef PC_PORT
    /* When a soft-slot (X/Y/L2/R2) is currently active and assigned this
     * item, report it as B-equipped so held-item code paths (lantern stay-
     * lit, magic boomerang return, gust-jar charge) behave normally. */
    if (Port_SoftSlots_IsBHeld() && Port_SoftSlots_GetEffectiveBItem(0xFF) == itemId) {
        return EQUIP_SLOT_B;
    }
    if (Port_RollAttackMacro_IsBHeld() && Port_RollAttackMacro_GetEffectiveBItem(0xFF) == itemId) {
        return EQUIP_SLOT_B;
    }
#endif

    if (itemId == gSave.stats.equipped[SLOT_A]) {
        equipSlot = EQUIP_SLOT_A;
    } else if (itemId == gSave.stats.equipped[SLOT_B]) {
        equipSlot = EQUIP_SLOT_B;
    } else {
        equipSlot = EQUIP_SLOT_NONE;
    }
    return equipSlot;
}

void PutItemOnSlot(u32 itemId) {
    EquipSlot equipSlot;
    u32 itemId2 = itemId;
    if (itemId2 < 0x47) {
        SetInventoryValue(0, 1);
    }
    if (itemId2 - 1 < 0x1f) {
        equipSlot = EQUIP_SLOT_NONE;
        if (gSave.stats.equipped[SLOT_A] == ITEM_NONE) {
            equipSlot = EQUIP_SLOT_A;
        } else if (gSave.stats.equipped[SLOT_B] == ITEM_NONE) {
            equipSlot = EQUIP_SLOT_B;
        }
        if (equipSlot == EQUIP_SLOT_NONE) {
            u32 temp = gItemMetaData[itemId2].menuSlot;
            if (temp == gItemMetaData[gSave.stats.equipped[SLOT_A]].menuSlot) {
                equipSlot = EQUIP_SLOT_A;
            } else {
                if (temp == gItemMetaData[gSave.stats.equipped[SLOT_B]].menuSlot) {
                    equipSlot = EQUIP_SLOT_B;
                }
            }
            if (equipSlot == EQUIP_SLOT_NONE) {
                return;
            }
        }
        ForceEquipItem(itemId2, equipSlot);
    }
}

#ifdef TMC_3DS
bool Port_SoftSlots_LayerAllowed(void) {
    return gMain.task == TASK_GAME && gMain.substate == GAMEMAIN_UPDATE && !(gMessage.state & MESSAGE_ACTIVE);
}

/* A, B, X and Y (0-3) and the same four with L held (4-7); all but A and B are the port's soft slots,
 * port_softslots.c. They follow A and B's rule: an item is on one button only, so putting it on a button moves it
 * there, the button it left taking what this one had; putting it again on its own button changes nothing (nothing is
 * unequipped that way). The same item is the same menu slot, as ForceEquipItem compares them (the lantern lit or not,
 * each bottle). A soft slot keeps the lantern unlit. */
void Port_EquipButton(u32 button, u32 itemId) {
    const u32 buttons = (u32)Port_ItemButtonCount();
    u32 items[PORT_ITEM_BUTTONS], before[PORT_ITEM_BUTTONS];
    bool32 moved = FALSE;
    u32 i;

    if (itemId - 1 >= 0x1f || button >= buttons || Port_SoftSlots_FixedSlotOf((u8)itemId) >= 0) {
        return; /* the boots and the ocarina are on L + R and L + SELECT only */
    }
    /* A button taken by the turbo is not an item button: nothing is assigned
     * to it (its old assignment stays, inactive, until the turbo moves off). */
    const int turboButton = Port_Config_GetTurboButton();
    if (Port_TurboButton_OwnsSoftSlot(turboButton, (int)(button & 3) - 2)) {
        return;
    }
    items[0] = gSave.stats.equipped[EQUIP_SLOT_A];
    items[1] = gSave.stats.equipped[EQUIP_SLOT_B];
    for (i = 2; i < buttons; i++) {
        items[i] = Port_SoftSlots_GetAssignment(Port_SoftSlots_OfButton((int)i));
    }
    for (i = 0; i < buttons; i++) {
        before[i] = items[i];
    }
    for (i = 0; i < buttons; i++) {
        if (i != button && items[i] != 0 && items[i] < 0x80 &&
            gItemMetaData[items[i]].menuSlot == gItemMetaData[itemId].menuSlot) {
            /* An item moved away from the turbo's button does not swap the
             * other item back into it: the slot waits empty, so nothing is
             * ever added to a button that cannot fire. */
            if (Port_TurboButton_OwnsSoftSlot(turboButton, (int)(i & 3) - 2)) {
                items[i] = 0;
            } else {
                items[i] = before[button];
            }
        }
    }
    items[button] = itemId;
    for (i = 2; i < buttons; i++) {
        if (items[i] == ITEM_LANTERN_ON) {
            items[i] = ITEM_LANTERN_OFF;
        }
    }
    gSave.stats.equipped[EQUIP_SLOT_A] = items[0];
    gSave.stats.equipped[EQUIP_SLOT_B] = items[1];
    for (i = 0; i < buttons; i++) {
        moved |= gItemMetaData[items[i] & 0x7f].menuSlot != gItemMetaData[before[i] & 0x7f].menuSlot;
    }
    for (i = 2; i < buttons; i++) {
        /* Once the player moves something, what this save hid (Port_TidyButtons) is really off its slot: it would come
         * back as a second one. */
        const int soft = Port_SoftSlots_OfButton((int)i);
        if (items[i] != before[i] || (moved && Port_SoftSlots_IsHidden(soft))) {
            Port_SoftSlots_SetAssignment(soft, (unsigned char)items[i]);
        }
    }
    gHUD.unk_13 = 0x7f;
    gHUD.unk_14 = 0x7f;
}
#endif

#ifdef TMC_3DS
/* The soft slots are kept once for every save file and A and B in each, so loading a save (or a save state) can bring
 * an item that is on a soft slot too: the slot hides it while in this save. The boots and the ocarina come off any button, as saves from
 * before L + R and L + SELECT have them there. Not during a macro: a Blade Brother equips the boots to show the dash. */
static void TidyButtons(void) {
    const u32 buttons = (u32)Port_ItemButtonCount();
    u32 items[PORT_ITEM_BUTTONS];
    u32 i, j;
    u32 hidden = buttons == PORT_ITEM_BUTTONS ? 0 : 3u << 2; /* ZL and ZR, from a file of a New 3DS */

    for (i = 0; i < buttons; i++) {
        items[i] = i < 2 ? gSave.stats.equipped[i] : Port_SoftSlots_GetStored(Port_SoftSlots_OfButton((int)i));
    }
    for (i = 0; i < buttons; i++) {
        bool32 drop = items[i] != 0 && Port_SoftSlots_FixedSlotOf((u8)items[i]) >= 0;
        for (j = 0; j < i && !drop; j++) {
            drop = i >= 2 && items[i] != 0 && items[i] < 0x80 && items[j] != 0 && items[j] < 0x80 &&
                   gItemMetaData[items[i]].menuSlot == gItemMetaData[items[j]].menuSlot;
        }
        if (!drop) {
            continue;
        }
        items[i] = 0;
        if (i < 2) {
            gSave.stats.equipped[i] = ITEM_NONE;
            gHUD.unk_13 = 0x7f;
            gHUD.unk_14 = 0x7f;
        } else {
            hidden |= 1u << Port_SoftSlots_OfButton((int)i);
        }
    }
    Port_SoftSlots_SetHidden(hidden);
}

void Port_TidyButtons(void) {
    if (Port_SoftSlots_LayerAllowed() && gPlayerState.controlMode == CONTROL_ENABLED &&
        gPlayerState.playerInput.playerMacro == NULL) {
        TidyButtons();
    }
}

/* The pause menu's own: a save state made there comes back with whatever the buttons' file has. */
void Port_TidyButtonsPaused(void) {
    TidyButtons();
}
#endif

void ForceEquipItem(u32 itemId, u32 equipSlot) {
    u32 otherItem;
    u32 otherItemSlot;
    u32 replacedItem;

#ifdef TMC_3DS
    if ((itemId - 1 < 0x1f) && (equipSlot < EQUIP_SLOT_NONE)) {
        Port_EquipButton(equipSlot, itemId);
    }
    return;
#endif
    if ((itemId - 1 < 0x1f) && (equipSlot < EQUIP_SLOT_NONE)) {
        otherItemSlot = equipSlot == EQUIP_SLOT_A;
        replacedItem = gSave.stats.equipped[equipSlot];
        otherItem = gSave.stats.equipped[otherItemSlot];
        if (gItemMetaData[otherItem].menuSlot == gItemMetaData[itemId].menuSlot) {
            otherItem = replacedItem;
        }
        gSave.stats.equipped[equipSlot] = itemId;
        gSave.stats.equipped[otherItemSlot] = otherItem;
        gHUD.unk_13 = 0x7f;
        gHUD.unk_14 = 0x7f;
    }
}

u32 SetBottleContents(u32 itemId, u32 bottleIndex) {
    if (bottleIndex > 3) {
        bottleIndex = 0;
        for (bottleIndex = 0; gSave.stats.bottles[bottleIndex] != ITEM_BOTTLE_EMPTY;) {
            if (++bottleIndex > 3) {
                return bottleIndex;
            }
        }
        if (bottleIndex > 3) {
            return bottleIndex;
        }
    }
    gSave.stats.bottles[bottleIndex] = itemId;
    return bottleIndex;
}

bool32 ItemIsSword(u32 item) {
    switch (item) {
        case ITEM_SMITH_SWORD:
        case ITEM_GREEN_SWORD:
        case ITEM_RED_SWORD:
        case ITEM_BLUE_SWORD:
        case ITEM_FOURSWORD:
            return TRUE;
        default:
            return FALSE;
    }
}

bool32 ItemIsShield(u32 id) {
    switch (id) {
        case ITEM_SHIELD:
        case ITEM_MIRROR_SHIELD:
            return TRUE;
        default:
            return FALSE;
    }
}

bool32 ItemIsBottle(u32 id) {
    switch (id) {
        case ITEM_BOTTLE1:
        case ITEM_BOTTLE2:
        case ITEM_BOTTLE3:
        case ITEM_BOTTLE4:
            return TRUE;
        default:
            return FALSE;
    }
}

u32 GetBottleContaining(u32 id) {
    if (id == gSave.stats.bottles[0]) {
        return 1;
    } else if (id == gSave.stats.bottles[1]) {
        return 2;
    } else if (id == gSave.stats.bottles[2]) {
        return 3;
    } else if (id == gSave.stats.bottles[3]) {
        return 4;
    } else {
        return 0;
    }
}

extern u8 gUnk_080FE1C6[];
void sub_08054524(void) {
    u32 bVar1;

    bVar1 = gArea.locationIndex;
    if (gArea.locationIndex == 0) {
        bVar1 = gRoomTransition.location;
    }
    if (bVar1 > 0x16) {
        bVar1 = 0;
    }

    bVar1 = gUnk_080FE1C6[bVar1];
    {
        const Droptable* tbl = gAreaDroptables;
        if (REGION_IS_EU) {
            tbl = gAreaDroptables_eu;
        }
        MemCopy(&tbl[bVar1], &gRoomVars.currentAreaDroptable, sizeof(Droptable));
    }
}

void DisableRandomDrops(void) {
    gRoomVars.randomDropsDisabled = TRUE;
}

void EnableRandomDrops(void) {
    gRoomVars.randomDropsDisabled = FALSE;
}

extern void SumDropProbabilities(s16*, const s16*, const s16*, const s16*);
extern u32 SumDropProbabilities2(s16*, const s16*, const s16*, const s16*);
u32 CreateItemDrop(Entity* arg0, u32 itemId, u32 itemParameter);
u32 CreateRandomItemDrop(Entity* arg0, u32 arg1) {
    extern const u8 gUnk_080FE1B4[] /* = {
         ITEM_NONE,         ITEM_RUPEE1,  ITEM_RUPEE5, ITEM_RUPEE20,      ITEM_HEART,         ITEM_FAIRY,
         ITEM_BOMBS5,       ITEM_ARROWS5, ITEM_SHELLS, ITEM_KINSTONE_RED, ITEM_KINSTONE_BLUE, ITEM_KINSTONE_GREEN,
         ITEM_ENEMY_BEETLE, ITEM_NONE,    ITEM_NONE,   ITEM_NONE,         ITEM_NONE,          ITEM_NONE,
     }*/;

    int r0, r1, rand, summOdds, item;
    u32 r3;
    const Droptable *ptr2, *ptr3, *ptr4;
    Droptable droptable;
    r3 = arg1;
    if (gRoomVars.randomDropsDisabled != TRUE) {
        ptr2 = &gDroptableModifiers[DROPTABLE_NONE];
        ptr4 = NULL;
#if defined(PC_PORT)
        if (REGION_IS_EU) {
            if (r3 == 24) {
                ptr2 = &gObjectDroptables_eu[8];
                ptr4 = &gRoomVars.currentAreaDroptable;
                r3 = 0;
            } else if (r3 == 25) {
                r3 = 0;
            }
        } else {
            if (r3 == 24 || r3 == 25) {
                r0 = gRoomVars.needHealthDrop;
                ptr4 = &gUnk_0800191C[0];
                if (r0) {
                    ptr4++;
                }
                r3 = 0;
            }
        }
#endif
        switch (r3) {
            case 1 ... 12:
                ptr4 = &gEnemyDroptables[r3];
                break;
#ifndef PC_PORT
#ifndef EU
            case 24:
            case 25:
                r0 = gRoomVars.needHealthDrop;
                ptr4 = &gUnk_0800191C[0];
                if (r0) {
                    ptr4++;
                }
                break;
#endif
            case 16 ... 23:
                ptr2 = &gObjectDroptables[r3 - 16];
            case 15:
                ptr4 = &gRoomVars.currentAreaDroptable;
                break;
#else
            case 16 ... 23:
                ptr2 = &gObjectDroptables[r3 - 16];
                if (REGION_IS_EU) {
                    ptr2 = &gObjectDroptables_eu[r3 - 16];
                }
            case 15:
                ptr4 = &gRoomVars.currentAreaDroptable;
                break;
#endif
            case 0:
            default:
                break;
        }
        if (ptr4 != 0) {
            if ((r1 = gSave.stats.picolyteType) == 0) {
                // nop
                ptr3 = &gDroptableModifiers[DROPTABLE_NONE];
            } else {
#ifdef PC_PORT
                /* GBA reads gEnemyDroptables[picolyteType + 6 (USA/JP) / + 9 (EU)],
                 * deliberately indexing PAST the table into the six picolyte
                 * modifier rows (gUnk_0800191C[2..7]; the retail delta differs
                 * because EU inserts 3 extra rows upstream — verified against
                 * baserom/baserom_eu bytes). The PC compile inserted the
                 * *_eu twin tables into that address chain, so BOTH deltas now
                 * land in the wrong array. Index the modifier rows directly;
                 * they are identical in all regions. */
                if (r1 >= ITEM_BOTTLE_PICOLYTE_RED && r1 <= ITEM_BOTTLE_PICOLYTE_WHITE) {
                    ptr3 = &gUnk_0800191C[2 + (r1 - ITEM_BOTTLE_PICOLYTE_RED)];
                } else {
                    /* save-derived field out of range (corrupt .sav) */
                    ptr3 = &gDroptableModifiers[DROPTABLE_NONE];
                }
#else
#ifdef EU
                ptr3 = &gEnemyDroptables[r1 + 9];
#else
                ptr3 = &gEnemyDroptables[r1 + 6];
#endif
#endif
            }
            // vector addition, s0 = ptr4 + ptr2 + ptr3
            SumDropProbabilities(droptable.a, ptr4->a, ptr2->a, ptr3->a);
            if (gSave.stats.health <= 8) {
                droptable.s.hearts += 5;
            }
            if (gSave.stats.bombCount == 0) {
                droptable.s.bombs += 3;
            }
            if (gSave.stats.arrowCount == 0) {
                droptable.s.arrows += 3;
            }
            if (gSave.stats.rupees <= 10) {
                droptable.s.rupee5++;
            }
            ptr2 = &gDroptableModifiers[DROPTABLE_NONE];
            r0 = gSave.stats.hasAllFigurines;
            ptr3 = &gDroptableModifiers[DROPTABLE_NONE];
            // don't drop shells anymore
            if (r0 != 0) {
                ptr2 = &gDroptableModifiers[DROPTABLE_NO_SHELLS];
            }
            // don't drop kinstones anymore
            if (gSave.kinstones.didAllFusions != 0) {
                ptr3 = &gDroptableModifiers[DROPTABLE_NO_KINSTONES];
            }
            // vector addition, s0 = s0 + ptr2 + ptr3
            // resulting values are clamped to be >= 0
            // returns sum over s0
            summOdds = SumDropProbabilities2(droptable.a, droptable.a, ptr2->a, ptr3->a);
            rand = Random();
            item = (rand >> 0x18);
            item &= 0xF;
            rand = rand % summOdds;
            {
                u32 r3;
                for (r3 = 0, r1 = 0; r3 < 0x10; r3++, item = (item + 1) & 0xF) {
                    if ((r1 += droptable.a[item]) > rand) {
                        break;
                    }
                }
            }
            r1 = gUnk_080FE1B4[item];
            if (r1 != ITEM_NONE) {
                return CreateItemDrop(arg0, r1, 0);
            }
        }
    }
    return ITEM_NONE;
}

extern u8 gUnk_080FE1DD[3][0x40];
u32 CreateItemDrop(Entity* arg0, u32 itemId, u32 itemParameter) {
    u32 adjustedParam = itemParameter;
    Entity* itemEntity;

    switch (itemId) {
        case ITEM_ENEMY_BEETLE:
            if (!GetInventoryValue(ITEM_SMITH_SWORD)) {
                return ITEM_NONE;
            }
            break;
        case ITEM_BOMBS5:
            if (!GetInventoryValue(ITEM_BOMBBAG)) {
                return ITEM_NONE;
            }
            break;
        case ITEM_ARROWS5:
            if (!GetInventoryValue(ITEM_BOW)) {
                return ITEM_NONE;
            }
            break;
        case ITEM_SHELLS: {
            if (!GetInventoryValue(ITEM_EARTH_ELEMENT)) {
                return ITEM_NONE;
            }
            if (itemParameter == 0) {
                adjustedParam = 1;
            }
            break;
        }
        case ITEM_KINSTONE:
        case ITEM_KINSTONE_RED ... ITEM_KINSTONE_GREEN: {
            u32 rand;

            if (GetInventoryValue(ITEM_KINSTONE_BAG) == 0) {
                return ITEM_NONE;
            }
            if (3 < gRoomVars.numKinstoneDropsPrevFrame) {
                return ITEM_NONE;
            }

            if (itemId != ITEM_KINSTONE) {
                adjustedParam = itemId - ITEM_KINSTONE_RED;
                rand = (Random() & 0x3f);
                adjustedParam = gUnk_080FE1DD[adjustedParam][rand];
                if (adjustedParam == 0) {
                    itemId = ITEM_NONE;
                } else {
                    itemId = ITEM_KINSTONE;
                }
            }
            break;
        }
    }
    if (itemId != ITEM_NONE) {
        if (itemId != ITEM_ENEMY_BEETLE) {
            itemEntity = CreateObject(GROUND_ITEM, itemId, adjustedParam);
            if (itemEntity != NULL) {
                if (arg0 == &gPlayerEntity.base) {
                    itemEntity->timer = 1;
                } else {
                    itemEntity->timer = 0;
                }
                if (arg0->kind == OBJECT) {
                    if (arg0->id == 99) {
                        arg0->child = itemEntity;
                    } else if (arg0->id == 0x1e) {
                        itemEntity->direction = arg0->animationState << 3 | 0x80;
                        itemEntity->speed = 0xc0;
                        itemEntity->zVelocity = Q_16_16(1.5);
                    }
                }
                CopyPosition(arg0, itemEntity);
            }
        } else {
            itemEntity = CreateEnemy(BEETLE, 0);
            if (itemEntity != NULL) {
                itemEntity->x.HALF.HI = arg0->x.HALF.HI;
                itemEntity->y.HALF.HI = arg0->y.HALF.HI;
                itemEntity->collisionLayer = arg0->collisionLayer;
                UpdateSpriteForCollisionLayer(itemEntity);
            }
        }
    }
    return itemId;
}
