#pragma once

#include <stdbool.h>
#include <stdint.h>

/* The questions of the GBA save import (vc_save_import_3ds.c), asked in the game's own file select: its
 * three files are for a while those of the GBA game, and then ours to pick the slot. src/fileselect.c
 * calls in; the bottom screen shows the same list, with the buttons (bottom_compact_3ds.inc).
 * Plain C types: the game's clash with libctru's. */

enum {
    VC_SCREEN_OFF,
    VC_SCREEN_ASK,     /* there are saves: copy one? */
    VC_SCREEN_PICK,    /* the GBA game's files */
    VC_SCREEN_SLOT,    /* ours, to choose where it goes */
    VC_SCREEN_REPLACE, /* that one has a save */
    VC_SCREEN_DONE,
    VC_SCREEN_FAILED,
    VC_SCREEN_NONE,    /* asked for in OPTIONS, and there is nothing to copy */
};

typedef struct {
    uint8_t step, row;
    uint8_t title, titles; /* which GBA game's files, of how many */
    struct {
        bool used;
        uint8_t health, maxHealth; /* eighths of a heart */
        char name[13];             /* UTF-8 */
    } files[3];
    volatile uint32_t generation; /* changes with any of the above */
} VcScreenView;

const VcScreenView* VcSaveScreen_View(void);

/* The bottom screen's taps: a file's row, or a button. */
enum { VC_TAP_ROW0 = 1, VC_TAP_A = 4, VC_TAP_B };
void VcSaveScreen_Tap(int tap);

/* src/fileselect.c: on entering the screen; and each frame its files can be picked, true while the
 * import has them (the game's own handling waits). */
void VcSaveScreen_Enter(void);
bool VcSaveScreen_Run(void);

/* The ROM being played is the European one (or else the USA one). */
bool VcSaveScreen_RomIsEurope(void);
