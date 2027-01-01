#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "vc_save_image_3ds.h"

/* Import of a save from a GBA version of the game installed on the console, Nintendo's Virtual
 * Console title or an injected ROM (#66). The title's save data is only read, and decrypted by the
 * system itself: no Checkpoint or GodMode9 needed. It needs Luma3DS.
 *
 * Asked by itself once, in the file select of the first start that finds such a save (the answer is
 * kept in vc-import.txt), and again when OPTIONS -> SYSTEM -> IMPORT GBA SAVE asked for it. The
 * questions are vc_save_screen_3ds.c's. */

/* In main after Port_LoadRom (the ROM's region counts), with the working directory in our data folder. */
void VcSaveImport_Scan(void);

/* What the file select has to ask or tell; idle once answered. */
enum { VC_IMPORT_IDLE, VC_IMPORT_FOUND, VC_IMPORT_NONE, VC_IMPORT_OTHER_REGION, VC_IMPORT_UNREADABLE };
int VcSaveImport_State(void);

/* A GBA game's three files. */
typedef struct {
    bool used[VC_SAVE_SLOTS];
    uint8_t data[VC_SAVE_SLOTS][VC_SAVE_SLOT_SIZE] __attribute__((aligned(4)));
} VcSaveTitle;

int VcSaveImport_TitleCount(void);
const VcSaveTitle* VcSaveImport_Title(int index);

/* Answered: it is not asked again by itself. The titles are gone after it. */
void VcSaveImport_Finish(const char* answer);
