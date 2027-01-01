/* gcc -Iplatform/3ds/source platform/3ds/tests/vc_save_image_3ds_test.c platform/3ds/source/vc_save_image_3ds.c
 * With a file as its argument it also lists the saves of a real one (never commit one). */
#include "vc_save_image_3ds.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                                       \
    do {                                                                                                       \
        if (!(condition)) {                                                                                    \
            fprintf(stderr, "vc_save_image_3ds_test: check failed at line %d: %s\n", __LINE__, #condition);    \
            return EXIT_FAILURE;                                                                               \
        }                                                                                                      \
    } while (0)

enum { COPY = VC_SAVE_HEADER_SIZE + VC_SAVE_EEPROM_SIZE };
static uint8_t sFile[VC_SAVE_FILE_MIN];

static void Put32(uint8_t* p, uint32_t v) {
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i));
}

static uint8_t* WriteCopy(int copy, uint32_t timesSaved) {
    uint8_t* header = sFile + copy * COPY;
    memset(header, 0, VC_SAVE_HEADER_SIZE);
    memcpy(header, ".SAV", 4);
    Put32(header + 0x34, timesSaved);
    Put32(header + 0x50, VC_SAVE_HEADER_SIZE);
    Put32(header + 0x54, VC_SAVE_EEPROM_SIZE);
    return header + VC_SAVE_HEADER_SIZE;
}

/* The checksum written out again, so a mistake in the module's does not hide itself. */
static void WriteSlot(uint8_t* eeprom, int copy, int slot, const char* name, int hearts) {
    uint8_t* data = eeprom + copy * 0x1000 + 0x80 + slot * 0x500;
    uint8_t* status = eeprom + copy * 0x1000 + 0x30 + slot * 0x10;
    memset(data, 0, 0x500);
    memcpy(data + 0x80, name, strlen(name));
    data[0xAB] = (uint8_t)(hearts * 8);
    memcpy(status + 4, "3ZCM", 4);
    unsigned sum = (('3' | 'Z' << 8) ^ 4) + (('C' | 'M' << 8) ^ 2);
    for (unsigned i = 0; i < 0x500; i += 2) sum += (data[i] | (unsigned)data[i + 1] << 8) ^ (0x500 - i);
    status[0] = (uint8_t)sum;
    status[1] = (uint8_t)(sum >> 8);
    status[2] = (uint8_t)(0u - sum);
    status[3] = (uint8_t)((0u - sum) >> 8);
}

static int ListRealFile(const char* path) {
    FILE* in = fopen(path, "rb");
    CHECK(in && fread(sFile, 1, sizeof(sFile), in) == sizeof(sFile));
    fclose(in);
    const uint8_t* eeprom = VcSave_Newest(sFile, sizeof(sFile));
    CHECK(eeprom);
    printf("copy %s, signature %c\n", eeprom < sFile + COPY ? "top" : "bottom", VcSave_SignatureDigit(eeprom));
    for (int slot = 0; slot < VC_SAVE_SLOTS; ++slot) {
        uint8_t save[VC_SAVE_SLOT_SIZE];
        char name[VC_SAVE_NAME_SIZE] = "-";
        const bool has = VcSave_ReadSlot(eeprom, slot, save);
        if (has) VcSave_Name(save, name);
        printf("slot %d: %s, %d hearts\n", slot + 1, name, has ? VcSave_Hearts(save) : 0);
    }
    return 0;
}

int main(int argc, char** argv) {
    static uint8_t save[VC_SAVE_SLOT_SIZE];
    char name[VC_SAVE_NAME_SIZE];

    /* Nothing saved yet, and a file cut short. */
    memset(sFile, 0xFF, sizeof(sFile));
    CHECK(VcSave_Newest(sFile, sizeof(sFile)) == NULL);

    /* The first save goes to the bottom copy, with a zero counter. */
    uint8_t* bottom = WriteCopy(1, 0);
    CHECK(VcSave_Newest(sFile, sizeof(sFile)) == bottom);
    CHECK(VcSave_Newest(sFile, sizeof(sFile) - 1) == NULL);

    /* Then in turns: the counter tells, also when it wraps. */
    uint8_t* top = WriteCopy(0, 1);
    CHECK(VcSave_Newest(sFile, sizeof(sFile)) == top);
    WriteCopy(1, 2);
    CHECK(VcSave_Newest(sFile, sizeof(sFile)) == bottom);
    WriteCopy(1, 0xFFFFFFFFu);
    WriteCopy(0, 0);
    CHECK(VcSave_Newest(sFile, sizeof(sFile)) == top);

    /* A save of another size is another game's. */
    Put32(sFile + 0x54, 0x8000);
    CHECK(VcSave_Newest(sFile, sizeof(sFile)) == bottom);
    WriteCopy(0, 0);

    /* The signature, from either copy of it. */
    memset(top, 0xFF, VC_SAVE_EEPROM_SIZE);
    CHECK(VcSave_SignatureDigit(top) == 0);
    memcpy(top + 0x1000, "AGBZELDA:THE MINISH CAP:ZELDA 5", 32);
    CHECK(VcSave_SignatureDigit(top) == '5');
    memcpy(top, "AGBZELDA:THE MINISH CAP:ZELDA 3", 32);
    CHECK(VcSave_SignatureDigit(top) == '3');
    top[0] = 'X';
    top[0x1000 + 30] = '4';
    CHECK(VcSave_SignatureDigit(top) == 0);

    /* Slots: empty, the first copy, the second when the first is damaged, both damaged. */
    CHECK(!VcSave_ReadSlot(top, 0, save));
    WriteSlot(top, 0, 1, "LINK", 3);
    CHECK(VcSave_ReadSlot(top, 1, save));
    CHECK(!VcSave_ReadSlot(top, 0, save) && !VcSave_ReadSlot(top, 2, save));
    CHECK(!VcSave_ReadSlot(top, -1, save) && !VcSave_ReadSlot(top, 3, save));
    WriteSlot(top, 1, 1, "ZELDA", 20);
    top[0x80 + 0x500 + 0x200] ^= 1;
    CHECK(VcSave_ReadSlot(top, 1, save));
    VcSave_Name(save, name);
    CHECK(strcmp(name, "ZELDA") == 0 && VcSave_Hearts(save) == 20);
    top[0x1000 + 0x80 + 0x500 + 0x4FF] ^= 0x80;
    CHECK(!VcSave_ReadSlot(top, 1, save));

    /* Names: six letters with no end, accents, and bytes that are not letters. */
    memcpy(save + 0x80, "ABCDEF", 6);
    save[0x86] = 'G';
    VcSave_Name(save, name);
    CHECK(strcmp(name, "ABCDEF") == 0);
    memcpy(save + 0x80, "\xD1\xE9\x01 Z\0", 6);
    VcSave_Name(save, name);
    CHECK(strcmp(name, "\xC3\x91\xC3\xA9? Z") == 0);
    memset(save + 0x80, 0xFF, 6);
    VcSave_Name(save, name);
    CHECK(strlen(name) == VC_SAVE_NAME_SIZE - 1);

    puts("vc_save_image_3ds_test: ok");
    return argc > 1 ? ListRealFile(argv[1]) : EXIT_SUCCESS;
}
