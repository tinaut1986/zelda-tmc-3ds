#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The save of a GBA title installed on the 3DS (Nintendo's Virtual Console or an injected ROM), as
 * it comes out of the title's save data: a file with two copies, top and bottom, each a 0x200-byte
 * ".SAV" header followed by the save chip's contents. The system writes them in turns; a copy never
 * written is all 0xFF (after the first save ever, the top one is). Here the chip is Minish Cap's
 * 8 KiB EEPROM, in the order the game has it in memory (emulators reverse every 8 bytes).
 * Plain C, no libctru: platform/3ds/tests/vc_save_image_3ds_test.c. */

enum {
    VC_SAVE_HEADER_SIZE = 0x200,
    VC_SAVE_EEPROM_SIZE = 0x2000,
    VC_SAVE_FILE_MIN = 2 * (VC_SAVE_HEADER_SIZE + VC_SAVE_EEPROM_SIZE), /* what has to be read of the file */
    VC_SAVE_SLOTS = 3,
    VC_SAVE_SLOT_SIZE = 0x500, /* sizeof(SaveFile) */
    VC_SAVE_NAME_SIZE = 13,    /* six Latin-1 letters in UTF-8 */
};

/* The EEPROM of the newest copy in `file`, or NULL (not such a file, or nothing saved yet). */
const uint8_t* VcSave_Newest(const uint8_t* file, size_t size);

/* The digit of the game's signature in `eeprom`: '5' USA, '3' Europe and Japan, 0 another game. */
char VcSave_SignatureDigit(const uint8_t* eeprom);

/* Copies slot 0..2's save to `out` (VC_SAVE_SLOT_SIZE bytes) from whichever of its two copies has a
 * right checksum, as the game does. False: empty, deleted or damaged. */
bool VcSave_ReadSlot(const uint8_t* eeprom, int slot, void* out);

/* What a list shows of a save file: its name, and the hearts Link has. */
void VcSave_Name(const void* saveFile, char out[VC_SAVE_NAME_SIZE]);
int VcSave_Hearts(const void* saveFile);
