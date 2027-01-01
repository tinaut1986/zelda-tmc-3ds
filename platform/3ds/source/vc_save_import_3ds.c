#include "vc_save_import_3ds.h"

#include <3ds.h>

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "tmc3ds_build_config.h"
#include "vc_save_image_3ds.h"
#include "vc_save_screen_3ds.h"

/* port_runtime_config.h: its integer types clash with libctru's. */
bool Port_Config_GetVcImport(void);
void Port_Config_ToggleVcImport(void);
extern void DebugLog_Printf(const char* fmt, ...);

#define MARKER_FILE "vc-import.txt"
/* Debug builds: a save file as the console holds it, taken as one more title's (the emulator has none). */
#define TEST_FILE "debug/vc-container.bin"

enum { MAX_TITLES = 4, TITLE_HIGH = 0x00040000, LUMA_INFO = 0x10000, LUMA_MIN_MAJOR = 10 };

typedef struct {
    VcSaveTitle titles[MAX_TITLES];
    int count;
    int otherRegion; /* games whose save is for the other ROM */
    bool readable;   /* the titles' save data could be looked at */
} Found;

/* ---- Reading the titles ---- */

/* Luma3DS's svcControlService, operation 0: a handle to a service whose sessions are all taken. */
static Result __attribute__((naked)) StealSession(u32 op, Handle* out, const char* name) {
    __asm__ volatile("svc 0xB0\n\tbx lr");
}

static bool OpenPxi(Handle* pxi) {
    s64 version = 0;
    *pxi = 0;
    if (R_FAILED(svcGetSystemInfo(&version, LUMA_INFO, 0))) return false;
    if ((int)((version >> 24) & 0xFF) < LUMA_MIN_MAJOR) return false;
    return R_SUCCEEDED(StealSession(0, pxi, "PxiFS0")) && *pxi != 0;
}

/* `size` bytes at `offset` of one file of an installed title. `content` picks its program (else its
 * save data) and `path` the file in it. */
static bool ReadTitleFile(Handle pxi, u32 title, bool content, const u32 path[5], u32 offset, void* out, u32 size) {
    const u32 archivePath[4] = { title, TITLE_HIGH, MEDIATYPE_SD, content ? 0 : 1 };
    FSPXI_Archive archive;
    if (R_FAILED(FSPXI_OpenArchive(pxi, &archive, ARCHIVE_SAVEDATA_AND_CONTENT,
                                   (FS_Path){ PATH_BINARY, sizeof(archivePath), archivePath })))
        return false;
    FSPXI_File file;
    bool ok = false;
    if (R_SUCCEEDED(FSPXI_OpenFile(pxi, &file, archive, (FS_Path){ PATH_BINARY, 5 * sizeof(u32), path },
                                   FS_OPEN_READ, 0))) {
        u64 length = 0;
        u32 got = 0;
        ok = R_SUCCEEDED(FSPXI_GetFileSize(pxi, file, &length)) && length >= (u64)offset + size &&
             R_SUCCEEDED(FSPXI_ReadFile(pxi, file, &got, offset, out, size)) && got == size;
        FSPXI_CloseFile(pxi, file);
    }
    FSPXI_CloseArchive(pxi, archive);
    return ok;
}

/* The game code of a GBA title's ROM, which is its .code. */
static bool ReadGameCode(Handle pxi, u32 title, char code[4]) {
    u32 path[5] = { 0, 0, 2, 0, 0 };
    memcpy(&path[3], ".code", 5);
    return ReadTitleFile(pxi, title, true, path, 0xAC, code, 4);
}

static void AddSaves(Found* found, u32 title, const uint8_t* file, char regionLetter) {
    const uint8_t* eeprom = VcSave_Newest(file, VC_SAVE_FILE_MIN);
    const char digit = eeprom ? VcSave_SignatureDigit(eeprom) : 0;
    if (digit == 0) return;
    DebugLog_Printf("vc import: %08lX has a save, signature %c, ROM %c", title, digit, regionLetter ? regionLetter : '?');
    const bool europe = VcSaveScreen_RomIsEurope();
    /* Japan signs its saves like Europe does; only the ROM tells them apart. */
    if (digit != (europe ? '3' : '5') || (regionLetter && regionLetter != (europe ? 'P' : 'E'))) {
        ++found->otherRegion;
        return;
    }
    if (found->count == MAX_TITLES) return;
    VcSaveTitle* to = &found->titles[found->count];
    bool any = false;
    for (int slot = 0; slot < VC_SAVE_SLOTS; ++slot) any |= to->used[slot] = VcSave_ReadSlot(eeprom, slot, to->data[slot]);
    found->count += any;
}

static void FindSaves(Found* found) {
    static const u32 kSavePath[5] = { 1, 1, 3, 0, 0 };
    uint8_t* file = malloc(VC_SAVE_FILE_MIN);
    if (!file) return;
#if TMC3DS_DEBUG_TOOLS
    FILE* test = fopen(TEST_FILE, "rb");
    if (test) {
        if (fread(file, 1, VC_SAVE_FILE_MIN, test) == VC_SAVE_FILE_MIN) AddSaves(found, 0, file, 0);
        fclose(test);
        found->readable = true;
    }
#endif
    Handle pxi;
    if (OpenPxi(&pxi)) {
        if (R_SUCCEEDED(amInit())) {
            u32 count = 0, got = 0;
            u64* titles = NULL;
            if (R_SUCCEEDED(AM_GetTitleCount(MEDIATYPE_SD, &count)) && count > 0) titles = malloc(count * sizeof(u64));
            if (titles && R_SUCCEEDED(AM_GetTitleList(&got, MEDIATYPE_SD, count, titles))) found->readable = true;
            for (u32 i = 0; i < got; ++i) {
                const u32 title = (u32)titles[i];
                if ((u32)(titles[i] >> 32) != TITLE_HIGH) continue;
                if (!ReadTitleFile(pxi, title, false, kSavePath, 0, file, VC_SAVE_FILE_MIN)) continue;
                const uint8_t* eeprom = VcSave_Newest(file, VC_SAVE_FILE_MIN);
                if (!eeprom || !VcSave_SignatureDigit(eeprom)) continue;
                char code[4];
                const bool known = ReadGameCode(pxi, title, code) && memcmp(code, "BZM", 3) == 0;
                AddSaves(found, title, file, known ? code[3] : 0);
            }
            free(titles);
            amExit();
        }
        svcCloseHandle(pxi);
    }
    free(file);
}

/* ---- For the file select (vc_save_screen_3ds.c) ---- */

static Found* sFound;
static int sState = VC_IMPORT_IDLE;

int VcSaveImport_State(void) { return sState; }
int VcSaveImport_TitleCount(void) { return sFound ? sFound->count : 0; }
const VcSaveTitle* VcSaveImport_Title(int index) { return &sFound->titles[index]; }

void VcSaveImport_Finish(const char* answer) {
    FILE* file = fopen(MARKER_FILE, "wb");
    if (file) {
        fprintf(file, "%s\n", answer);
        fclose(file);
    }
    if (Port_Config_GetVcImport()) Port_Config_ToggleVcImport();
    DebugLog_Printf("vc import: %s", answer);
    sState = VC_IMPORT_IDLE;
    free(sFound);
    sFound = NULL;
}

void VcSaveImport_Scan(void) {
    struct stat info;
    const bool asked = Port_Config_GetVcImport();
    if (!asked && stat(MARKER_FILE, &info) == 0) return;

    sFound = calloc(1, sizeof(*sFound));
    if (!sFound) return;
    const u64 start = osGetTime();
    FindSaves(sFound);
    DebugLog_Printf("vc import: %d games with saves, %d of another region, readable %d, %llu ms", sFound->count,
                    sFound->otherRegion, sFound->readable, osGetTime() - start);
    if (sFound->count > 0) sState = VC_IMPORT_FOUND;
    else if (!asked) VcSaveImport_Finish("none");
    else sState = !sFound->readable ? VC_IMPORT_UNREADABLE : sFound->otherRegion ? VC_IMPORT_OTHER_REGION : VC_IMPORT_NONE;
}
