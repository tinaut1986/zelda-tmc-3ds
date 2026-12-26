#ifndef PORT_SOFTSLOTS_H
#define PORT_SOFTSLOTS_H

/*
 * Soft item slots — extra equip buttons (X / Y / L2 / R2) for the PC port.
 *
 * The GBA only had A and B, so item dispatch in src/playerUtils.c reads
 * gSave.stats.equipped[SLOT_A/B] each frame. With a PC controller (or
 * keyboard) we want quick-access to ~four items without pause-menu juggling.
 *
 * Soft-slots never mutate the save; instead the dispatch and held-item
 * sites call Port_SoftSlots_GetEffectiveBItem() and Port_SoftSlots_IsBHeld()
 * to consult the soft-slot state. See port_softslots.c for the mechanism.
 */

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#ifdef TMC_3DS
/* After X, Y, ZL and ZR, the L layer: L held with A, B, X or Y. */
#define PORT_SOFTSLOT_COUNT 8
#define PORT_SOFTSLOT_L_A 4
#define PORT_SOFTSLOT_L_B 5
#define PORT_SOFTSLOT_L_X 6
#define PORT_SOFTSLOT_L_Y 7

/* L is held in play and at least one of its combinations has an item this save
 * owns: the four buttons fire (and the HUD shows) the L layer's items, an empty
 * one nothing. With no combination assigned L is only the game's L. */
bool Port_SoftSlots_LayerActive(void);
/* src/itemUtils.c: the player is in play (no menu, no message), so L is a layer. */
bool Port_SoftSlots_LayerAllowed(void);
/* Two more, with nothing to assign and nothing in the file: L + R runs with the Pegasus Boots and L + SELECT plays the
 * ocarina, whenever the save has them. Those two items go on no other button (Port_EquipButton). */
#define PORT_SOFTSLOT_L_R 8
#define PORT_SOFTSLOT_L_SELECT 9
/* The fixed combination an item is on, or -1. */
int Port_SoftSlots_FixedSlotOf(uint8_t itemId);
/* Every save file shares the soft slots, while A and B are each save's own: a slot whose item this save has elsewhere is
 * hidden (it reads as empty) and keeps it for the others, until something is put on the slot. */
uint8_t Port_SoftSlots_GetStored(int slot);
bool Port_SoftSlots_IsHidden(int slot);
void Port_SoftSlots_SetHidden(unsigned mask); /* bit n: slot n */
/* KEYINPUT (0 = pressed) without the R or SELECT that is firing one of them: no roll, no word from Ezlo. */
uint16_t Port_SoftSlots_MaskKeys(uint16_t keyinput);
/* The buttons that take an item: A, B, X, Y, the four with L, and ZL and ZR, which only a New 3DS has, unless OPTIONS
 * has them change the bottom screen's tab. */
#define PORT_ITEM_BUTTONS 10
#define PORT_ITEM_BUTTON_ZL 8
extern bool Platform3DS_IsNew3DS(void);
extern bool Port_Config_GetZTabs(void);
static inline int Port_ItemButtonCount(void) {
    return Platform3DS_IsNew3DS() && !Port_Config_GetZTabs() ? PORT_ITEM_BUTTONS : PORT_ITEM_BUTTON_ZL;
}
/* The soft slot of one of them: A and B (0, 1) have none (-1). */
static inline int Port_SoftSlots_OfButton(int button) {
    return button < 2 ? -1 : button < 4 ? button - 2 : button < PORT_ITEM_BUTTON_ZL ? button : button - 6;
}
#else
#define PORT_SOFTSLOT_COUNT 4
#endif

void Port_SoftSlots_Init(void);

/* Polled once per frame from Port_UpdateInput. Reads the four soft-slot
 * inputs and decides which (if any) is the current active slot. */
void Port_SoftSlots_Update(void);

/* True iff a soft-slot button is held with an item assigned. The port
 * input layer ORs B_BUTTON into KEYINPUT in this case so the engine sees
 * a regular B-press and routes it through CreateItemIfInputMatches. */
bool Port_SoftSlots_IsBHeld(void);

/* Returns the soft-slot's item if a slot is active, else `saved`. Used by
 * src/playerUtils.c at the B-dispatch site to override the effective
 * equipped[SLOT_B] without touching gSave. */
uint8_t Port_SoftSlots_GetEffectiveBItem(uint8_t saved);

uint8_t Port_SoftSlots_GetAssignment(int slot);
void    Port_SoftSlots_SetAssignment(int slot, uint8_t itemId);
const char* Port_SoftSlots_SlotName(int slot);

/* Display name for the item currently in `slot` (or "—" when unassigned).
 * Stable pointer; caller does not free. */
const char* Port_SoftSlots_GetSlotLabel(int slot);

/* Cycle the assignment in `slot` to the next/previous item the player
 * actually owns (`direction` is +1 or -1). Wraps through "unassigned"
 * (item id 0). Persists immediately. */
void Port_SoftSlots_CycleAssignment(int slot, int direction);

void Port_SoftSlots_Save(void);
void Port_SoftSlots_Load(void);

/* ------------------------------------------------------------------
 * Pause-menu integration
 *
 * The engine's Subtask_PauseMenu calls NotifyPauseActive() each frame
 * the menu is open; the port input layer decays the counter via
 * TickPause() so we know when the player closes it. IsPauseActive() is
 * used by the SDL overlay to know when to render the soft-slot info
 * panel underneath the engine's pause/start menu.
 * ------------------------------------------------------------------ */
void Port_SoftSlots_NotifyPauseActive(void);
void Port_SoftSlots_TickPause(void);
bool Port_SoftSlots_IsPauseActive(void);

/* Inline configuration overlay (opened from the start menu via the
 * bound config key). When open, all keys are routed to it first via
 * Port_SoftSlots_ConfigHandleKey — anything it consumes shouldn't reach
 * the engine. */
bool Port_SoftSlots_ConfigIsOpen(void);
void Port_SoftSlots_ConfigOpen(void);
void Port_SoftSlots_ConfigClose(void);
bool Port_SoftSlots_ConfigHandleKey(int sdlKey);

/* Render hook: called once per frame from port_ppu.cpp. Renders the
 * configuration overlay (modal) when open. No-op otherwise. */
void Port_SoftSlots_RenderOverlay(void* sdl_renderer, int winW, int winH);

/* (Earlier iterations had Port_SoftSlots_DrawInfoIntoFramebuffer and
 *  Port_SoftSlots_PushBadge here for native pause-menu visuals. They
 *  hit issues we couldn't resolve without iterative visual feedback —
 *  framebuffer bar occluded the item-name display, OAM tile injection
 *  leaked into pause-menu sprite tiles. Removed; the visible UI is the
 *  SDL config overlay reached via `\` during pause and the F8 page.) */

#ifdef __cplusplus
}
#endif

#endif
