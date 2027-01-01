#include "vc_save_image_3ds.h"

#include <string.h>

/* src/save.c, gSaveFileEEPROMAddresses: each slot's status and data, and the same again 0x1000 on. */
enum { STATUS_AT = 0x30, STATUS_STEP = 0x10, DATA_AT = 0x80, COPY_STEP = 0x1000 };
/* SaveFile (include/save.h). */
enum { NAME_AT = 0x80, NAME_LENGTH = 6, MAX_HEALTH_AT = 0xAB, HEALTH_PER_HEART = 8 };

static uint32_t Read32(const uint8_t* p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint16_t Read16(const uint8_t* p) {
    return (uint16_t)(p[0] | p[1] << 8);
}

static bool CopyIsWritten(const uint8_t* header) {
    return memcmp(header, ".SAV", 4) == 0 && Read32(header + 0x50) == VC_SAVE_HEADER_SIZE &&
           Read32(header + 0x54) == VC_SAVE_EEPROM_SIZE;
}

const uint8_t* VcSave_Newest(const uint8_t* file, size_t size) {
    if (size < VC_SAVE_FILE_MIN) return NULL;
    const uint8_t* top = file;
    const uint8_t* bottom = file + VC_SAVE_HEADER_SIZE + VC_SAVE_EEPROM_SIZE;
    const bool topWritten = CopyIsWritten(top), bottomWritten = CopyIsWritten(bottom);
    const uint8_t* newest = NULL;
    if (topWritten && bottomWritten) {
        /* How many times each was saved; the difference, so a counter that wraps still compares. */
        newest = (int32_t)(Read32(bottom + 0x34) - Read32(top + 0x34)) > 0 ? bottom : top;
    } else if (topWritten) {
        newest = top;
    } else if (bottomWritten) {
        newest = bottom;
    }
    return newest ? newest + VC_SAVE_HEADER_SIZE : NULL;
}

char VcSave_SignatureDigit(const uint8_t* eeprom) {
    static const char kSignature[] = "AGBZELDA:THE MINISH CAP:ZELDA ";
    const size_t length = sizeof(kSignature) - 1;
    for (int copy = 0; copy < 2; ++copy) {
        const uint8_t* at = eeprom + copy * COPY_STEP;
        if (memcmp(at, kSignature, length) == 0 && (at[length] == '3' || at[length] == '5')) return (char)at[length];
    }
    return 0;
}

static uint16_t Checksum(const uint8_t* data, uint32_t size) {
    uint32_t sum = 0;
    for (; size != 0; size -= 2, data += 2) sum += Read16(data) ^ size;
    return (uint16_t)sum;
}

bool VcSave_ReadSlot(const uint8_t* eeprom, int slot, void* out) {
    if (slot < 0 || slot >= VC_SAVE_SLOTS) return false;
    for (int copy = 0; copy < 2; ++copy) {
        const uint8_t* data = eeprom + copy * COPY_STEP + DATA_AT + slot * VC_SAVE_SLOT_SIZE;
        /* The status is written again 8 bytes on when the first write fails. */
        for (int at = 0; at < 16; at += 8) {
            const uint8_t* status = eeprom + copy * COPY_STEP + STATUS_AT + slot * STATUS_STEP + at;
            if (memcmp(status + 4, "3ZCM", 4) != 0) continue;
            const uint16_t sum = (uint16_t)(Checksum(status + 4, 4) + Checksum(data, VC_SAVE_SLOT_SIZE));
            if (Read16(status) != sum || Read16(status + 2) != (uint16_t)-sum) continue;
            memcpy(out, data, VC_SAVE_SLOT_SIZE);
            return true;
        }
    }
    return false;
}

void VcSave_Name(const void* saveFile, char out[VC_SAVE_NAME_SIZE]) {
    const uint8_t* name = (const uint8_t*)saveFile + NAME_AT;
    int n = 0;
    for (int i = 0; i < NAME_LENGTH && name[i] != 0; ++i) {
        const uint8_t c = name[i];
        if (c >= 0xA1) {
            out[n++] = (char)(0xC0 | c >> 6);
            out[n++] = (char)(0x80 | (c & 0x3F));
        } else {
            out[n++] = c >= 0x20 && c < 0x7F ? (char)c : '?';
        }
    }
    out[n] = '\0';
}

int VcSave_Hearts(const void* saveFile) {
    return ((const uint8_t*)saveFile)[MAX_HEALTH_AT] / HEALTH_PER_HEART;
}
