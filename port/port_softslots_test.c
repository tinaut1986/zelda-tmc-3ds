/* The L layer of the soft slots on the 3DS (port_softslots.c): what A, B, X and
 * Y fire with and without L, and which layer a button keeps while it is held.
 * Built with TMC_3DS. */
#include "port_softslots.h"
#include "port_runtime_config.h"

#include <stdio.h>
#include <string.h>

enum { A = 1, B = 2, X = 4, Y = 8, L = 16, R = 32, SELECT = 64 };
enum { SWORD = 1, BOMBS = 7, BOW = 9, SHIELD = 13, BOOTS = 21, OCARINA = 23, NOT_OWNED = 20 };

static int sKeys, sFailures;
static bool sAllowed = true, sNoBoots;

const struct {
    unsigned char menuSlot;
    unsigned char rest[7];
} gItemMetaData[1];

unsigned int GetInventoryValue(unsigned int item) {
    return item != NOT_OWNED && !(sNoBoots && item == BOOTS);
}
bool Port_SoftSlots_LayerAllowed(void) {
    return sAllowed;
}
bool Port_Config_SoftLayerHeld(void) {
    return (sKeys & L) != 0;
}
bool Port_Config_SoftSlotPressed(int slot) {
    static const int kKeys[10] = { X, Y, 0, 0, A, B, X, Y, R, SELECT };
    return (sKeys & kKeys[slot]) != 0;
}

#define CHECK(c)                                          \
    do {                                                  \
        if (!(c)) {                                       \
            printf("line %d: %s\n", __LINE__, #c);        \
            sFailures++;                                  \
        }                                                 \
    } while (0)

/* The item fired through B with these keys down; 0xFF: none. */
static int Fires(int keys) {
    sKeys = keys;
    Port_SoftSlots_Update();
    return Port_SoftSlots_IsBHeld() ? Port_SoftSlots_GetEffectiveBItem(0xFF) : 0xFF;
}

int main(void) {
    remove("tmc.softslots");
    Port_SoftSlots_Init();
    Port_SoftSlots_SetAssignment(0, BOW);
    Port_SoftSlots_SetAssignment(1, SHIELD);

    /* Nothing on L, or nothing this save owns: L still is a layer, an empty one. */
    CHECK(Fires(X) == BOW && Fires(0) == 0xFF);
    CHECK(Fires(L) == 0xFF && Port_SoftSlots_LayerActive());
    CHECK(Fires(L | X) == 0xFF && Fires(0) == 0xFF && !Port_SoftSlots_LayerActive());
    Port_SoftSlots_SetAssignment(PORT_SOFTSLOT_L_A, NOT_OWNED);
    CHECK(Fires(L) == 0xFF && Port_SoftSlots_LayerActive() && Fires(L | A) == 0xFF && Fires(0) == 0xFF);

    Port_SoftSlots_SetAssignment(PORT_SOFTSLOT_L_A, BOOTS);
    Port_SoftSlots_SetAssignment(PORT_SOFTSLOT_L_X, OCARINA);
    CHECK(Fires(0) == 0xFF && Fires(A) == 0xFF && Fires(B) == 0xFF); /* the save's own */
    CHECK(Fires(0) == 0xFF && Fires(L) == 0xFF && Port_SoftSlots_LayerActive());
    CHECK(Fires(L | A) == BOOTS && Fires(L) == 0xFF);
    CHECK(Fires(L | X) == OCARINA && Fires(L) == 0xFF);
    CHECK(Fires(L | Y) == 0xFF && Fires(L) == 0xFF); /* empty: not Y's shield */

    /* An item in use goes on when L comes or goes. */
    CHECK(Fires(L | A) == BOOTS && Fires(A) == BOOTS && Fires(0) == 0xFF && Fires(A) == 0xFF && Fires(0) == 0xFF);
    CHECK(Fires(X) == BOW && Fires(L | X) == BOW && Fires(L) == 0xFF && Fires(L | X) == OCARINA && Fires(0) == 0xFF);

    /* Not in play (a message, a menu). */
    sAllowed = false;
    CHECK(Fires(L | A) == 0xFF && !Port_SoftSlots_LayerActive() && Fires(0) == 0xFF);
    sAllowed = true;

    /* L + R and L + SELECT: the boots and the ocarina, the game not seeing R or SELECT meanwhile. */
    CHECK(Fires(R) == 0xFF && Port_SoftSlots_MaskKeys(0) == 0 && Fires(0) == 0xFF);
    CHECK(Fires(L) == 0xFF && Fires(L | R) == BOOTS && Port_SoftSlots_MaskKeys(0) == 0x100);
    CHECK(Fires(R) == BOOTS && Fires(0) == 0xFF && Port_SoftSlots_MaskKeys(0) == 0);
    CHECK(Fires(L | SELECT) == OCARINA && Port_SoftSlots_MaskKeys(0) == 4 && Fires(0) == 0xFF);
    CHECK(Fires(R) == 0xFF && Fires(L | R) == BOOTS && Fires(0) == 0xFF); /* together, R read first */
    for (int i = 0; i < 20; i++) CHECK(Fires(R) == 0xFF);
    CHECK(Fires(L | R) == 0xFF && Fires(L | R) == 0xFF && Port_SoftSlots_MaskKeys(0) == 0 && Fires(0) == 0xFF);
    sNoBoots = true;
    CHECK(Fires(L | R) == 0xFF && Port_SoftSlots_MaskKeys(0) == 0 && Fires(0) == 0xFF);
    sNoBoots = false;
    sAllowed = false;
    CHECK(Fires(L | R) == 0xFF && Fires(L | SELECT) == 0xFF && Fires(0) == 0xFF);
    sAllowed = true;
    CHECK(Port_SoftSlots_FixedSlotOf(BOOTS) == PORT_SOFTSLOT_L_R && Port_SoftSlots_FixedSlotOf(SWORD) < 0);
    CHECK(Port_SoftSlots_FixedSlotOf(OCARINA) == PORT_SOFTSLOT_L_SELECT && Port_SoftSlots_FixedSlotOf(0) < 0);

    /* Hidden in this save: empty, kept in the file, and back in use once something is put there. */
    Port_SoftSlots_SetHidden(1u << 0 | 1u << PORT_SOFTSLOT_L_A | 1u << PORT_SOFTSLOT_L_X);
    CHECK(Fires(X) == 0xFF && Fires(0) == 0xFF && Fires(L) == 0xFF && Port_SoftSlots_LayerActive());
    CHECK(Port_SoftSlots_GetAssignment(0) == 0 && Port_SoftSlots_GetStored(0) == BOW);
    Port_SoftSlots_SetAssignment(0, BOW);
    CHECK(!Port_SoftSlots_IsHidden(0) && Fires(X) == BOW && Fires(0) == 0xFF);
    Port_SoftSlots_SetHidden(0);

    /* The file: all eight slots, and the four of a file from before the layer. */
    Port_SoftSlots_Load();
    CHECK(Port_SoftSlots_GetAssignment(0) == BOW && Port_SoftSlots_GetAssignment(PORT_SOFTSLOT_L_X) == OCARINA);
    FILE* f = fopen("tmc.softslots", "wb");
    if (f) {
        fwrite("TMCSS1\x07\x0d\0\0", 1, 10, f);
        fclose(f);
    }
    Port_SoftSlots_Load();
    CHECK(Port_SoftSlots_GetAssignment(0) == BOMBS && Port_SoftSlots_GetAssignment(1) == SHIELD);
    CHECK(Port_SoftSlots_GetAssignment(PORT_SOFTSLOT_L_A) == 0);
    remove("tmc.softslots");

    if (sFailures == 0) printf("port_softslots_test: ok\n");
    return sFailures != 0;
}
