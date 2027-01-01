#include "vc_save_screen_3ds.h"

#include <stdio.h>
#include <string.h>

#include "common.h"
#include "fileselect.h"
#include "menu.h"
#include "main.h"
#include "port_save.h"
#include "port_text_i18n.h"
#include "region.h"
#include "save.h"
#include "screen.h"
#include "sound.h"
#include "vc_save_image_3ds.h"
#include "vc_save_import_3ds.h"

_Static_assert(sizeof(SaveFile) == VC_SAVE_SLOT_SIZE, "a slot holds one SaveFile");
_Static_assert(NUM_SAVE_SLOTS == VC_SAVE_SLOTS, "the same three files");

u32 DataDoubleReadWithStatus(u32, void* data); /* src/save.c: reads without the port's migrations */
u32 WriteSaveFile(u32, SaveFile*);
void sub_0805070C(void);    /* src/fileselect.c: the files' names */
void sub_08050B3C(u16*);    /* the hearts of gSave */
void LoadOptionsFromSave(u32);
void FileSelect_ReloadSaves(void);

static VcScreenView sView;
static volatile int sTap;
static int sSource;       /* the GBA file chosen */
static u32 sRowBefore;    /* the game's own cursor */
static s8 sStatus[VC_SAVE_SLOTS];
static bool sSettle;      /* the files changed: Link's picture is made again when it has been away a frame */

bool VcSaveScreen_RomIsEurope(void) {
    return REGION_IS_EU;
}

const VcScreenView* VcSaveScreen_View(void) {
    return &sView;
}

void VcSaveScreen_Tap(int tap) {
    sTap = tap;
}

/* ---- The game's text box ---- */

enum { TEXT_ASK, TEXT_PICK, TEXT_SLOT, TEXT_REPLACE, TEXT_DONE, TEXT_FAILED, TEXT_NONE, TEXT_REGION, TEXT_LUMA };

/* Lines of 28 letters at most, in the game's font (its letters are Latin-1's). A Russian ROM's are its own: English. */
static const char* const kText[][5] = {
    [TEXT_ASK] = { "There are saves from the\nGame Boy Advance game.\nCopy one here?",
                   "Il y a des sauvegardes du\njeu Game Boy Advance.\nEn copier une ici ?",
                   "Es gibt Spielstände vom\nGame-Boy-Advance-Spiel.\nEinen hierher kopieren?",
                   "Hay partidas del juego\nde Game Boy Advance.\n¿Quieres copiar una aquí?",
                   "Ci sono salvataggi del\ngioco Game Boy Advance.\nCopiarne uno qui?" },
    [TEXT_PICK] = { "Which one shall I copy?", "Laquelle copier ?", "Welchen kopieren?", "¿Cuál quieres copiar?",
                    "Quale vuoi copiare?" },
    [TEXT_SLOT] = { "Copy it to which slot?", "Dans quel emplacement ?", "In welchen Platz kopieren?",
                    "¿En qué ranura la copio?", "In quale spazio?" },
    [TEXT_REPLACE] = { "This save will be replaced.\nA copy of yours is\nkept first.",
                       "Elle sera remplacée.\nUne copie des vôtres est\nfaite avant.",
                       "Er wird ersetzt. Vorher\nwird eine Kopie deiner\nSpielstände angelegt.",
                       "Esta partida se reemplazará.\nAntes se guarda una copia\nde las tuyas.",
                       "Questo sarà sostituito.\nPrima si fa una copia\ndei tuoi salvataggi." },
    [TEXT_DONE] = { "Save copied!", "Sauvegarde copiée !", "Spielstand kopiert!", "¡Partida copiada!",
                    "Salvataggio copiato!" },
    [TEXT_FAILED] = { "The save could not\nbe copied.", "La copie a échoué.", "Kopieren fehlgeschlagen.",
                      "No se pudo copiar\nla partida.", "Copia non riuscita." },
    [TEXT_NONE] = { "No installed GBA version\nof this game has a save.", "Aucune version GBA installée\nn'a de sauvegarde.",
                    "Keine installierte GBA-\nVersion hat Spielstände.", "Ninguna versión de GBA\ninstalada tiene partidas.",
                    "Nessuna versione GBA\ninstallata ha salvataggi." },
    [TEXT_REGION] = { "The GBA game's region is\nnot the one of your ROM.", "Le jeu GBA n'est pas de la\nrégion de votre ROM.",
                      "Das GBA-Spiel hat eine\nandere Region als dein ROM.", "El juego de GBA no es de la\nregión de tu ROM.",
                      "Il gioco GBA non è della\nregione della tua ROM." },
    [TEXT_LUMA] = { "The installed games' saves\ncould not be read.\nIt needs Luma3DS.",
                    "Impossible de lire les\nsauvegardes installées.\nLuma3DS est nécessaire.",
                    "Die Spielstände sind nicht\nlesbar. Luma3DS wird\nbenötigt.",
                    "No se pudieron leer las\npartidas instaladas.\nHace falta Luma3DS.",
                    "Impossibile leggere i\nsalvataggi installati.\nServe Luma3DS." },
};

enum { ROW_DIALOG = 6, ROW_PROMPT = 16 };

static void ShowText(int text, int screenRow) {
    static char shown[128]; /* the text engine reads it from here */
    const PortTextLanguage language = Port_Text_GetLanguage();
    const char* p = kText[text][language < 5 ? language : 0];
    size_t n = 0;
    while (*p && n + 1 < sizeof(shown)) shown[n++] = (char)Port_Text_Utf8Next(&p);
    shown[n] = '\0';

    Font font;
    sub_08050384();
    MemCopy(&gUnk_080FC844, &font, sizeof(font));
    font.dest = &gBG0Buffer[screenRow * 0x20 + 0xF];
    ShowTextBox((uintptr_t)shown, &font);
    gScreen.bg0.updated = 1;
}

/* ---- The files on show ---- */

/* The file under the cursor, as sub_08050AFC shows it, but without the port's repairs: they write to the
 * slot, and the files may not be ours. */
static void ShowFocus(void) {
    const u32 row = gFileSelectState.unk6;
    MemCopy(&gFileSelectState.saves[row], &gSave, sizeof(gSave));
    LoadOptionsFromSave(row);
    MemClear(&gBG1Buffer, sizeof(gBG1Buffer));
    if (sStatus[row] == 1) sub_08050B3C(&gBG1Buffer[0x14E]);
    gScreen.bg1.updated = 1;
    sView.row = (uint8_t)row;
    sView.generation++;
}

/* gFileSelectState's files and statuses were changed. */
static void FilesChanged(int row) {
    for (int i = 0; i < VC_SAVE_SLOTS; ++i) {
        SaveFile* save = &gFileSelectState.saves[i];
        sStatus[i] = gFileSelectState.saveStatus[i];
        sView.files[i].used = sStatus[i] == 1;
        sView.files[i].health = (uint8_t)save->stats.health;
        sView.files[i].maxHealth = (uint8_t)save->stats.maxHealth;
        VcSave_Name(save, sView.files[i].name);
        gFileSelectState.saveStatus[i] = 0;
    }
    sSettle = true;
    gFileSelectState.unk6 = (u8)row;
    sub_0805070C();
    ShowFocus();
}

static void ShowGbaFiles(int title, int row) {
    const VcSaveTitle* from = VcSaveImport_Title(title);
    for (int i = 0; i < VC_SAVE_SLOTS; ++i) {
        ResetSaveFile(i);
        if (!from->used[i]) continue;
        /* Not MemCopy: it takes an address of the 3DS's heap for one in the GBA ROM. */
        memcpy(&gFileSelectState.saves[i], from->data[i], sizeof(SaveFile));
        gFileSelectState.saveStatus[i] = 1;
    }
    sView.title = (uint8_t)title;
    FilesChanged(row);
}

static void ShowOwnFiles(int row) {
    FileSelect_ReloadSaves();
    FilesChanged(row);
}

static int FirstRow(bool used) {
    for (int i = 0; i < VC_SAVE_SLOTS; ++i)
        if (sView.files[i].used == used) return i;
    return 0;
}

/* ---- Steps ---- */

static void SetStep(int step) {
    sView.step = (uint8_t)step;
    sView.generation++;
    switch (step) {
        case VC_SCREEN_ASK: ShowText(TEXT_ASK, ROW_DIALOG); break;
        case VC_SCREEN_PICK: ShowText(TEXT_PICK, ROW_PROMPT); break;
        case VC_SCREEN_SLOT: ShowText(TEXT_SLOT, ROW_PROMPT); break;
        case VC_SCREEN_REPLACE: ShowText(TEXT_REPLACE, ROW_DIALOG); break;
        case VC_SCREEN_DONE: ShowText(TEXT_DONE, ROW_DIALOG); break;
        case VC_SCREEN_FAILED: ShowText(TEXT_FAILED, ROW_DIALOG); break;
        case VC_SCREEN_NONE:
            ShowText(VcSaveImport_State() == VC_IMPORT_UNREADABLE     ? TEXT_LUMA
                     : VcSaveImport_State() == VC_IMPORT_OTHER_REGION ? TEXT_REGION
                                                                     : TEXT_NONE,
                     ROW_DIALOG);
            break;
    }
}

/* Back to the game's own file select, on `row`. */
static void Finish(const char* answer, u32 row) {
    sub_08050384();
    FileSelect_ReloadSaves();
    gFileSelectState.unk6 = (u8)row;
    sub_0805070C();
    sub_08050AFC(row);
    sSettle = false;
    sView.step = VC_SCREEN_OFF;
    sView.generation++;
    VcSaveImport_Finish(answer);
}

/* The chosen GBA file to the slot under the cursor, after a copy of the whole save file if it has any save. */
static bool Copy(void) {
    static SaveFile file, written;
    const u32 slot = gFileSelectState.unk6;
    for (int i = 0; i < VC_SAVE_SLOTS; ++i) {
        if (!sView.files[i].used) continue;
        if (!Port_Save_PreserveBeforeImport()) return false;
        break;
    }
    memcpy(&file, VcSaveImport_Title(sView.title)->data[sSource], sizeof(file));
    return WriteSaveFile(slot, &file) == 1 && DataDoubleReadWithStatus(slot, &written) == 1 &&
           memcmp(&file, &written, sizeof(file)) == 0;
}

static void CopyAndTell(void) {
    const bool ok = Copy();
    ShowOwnFiles(gFileSelectState.unk6);
    SoundReq(ok ? SFX_SECRET : SFX_MENU_ERROR);
    SetStep(ok ? VC_SCREEN_DONE : VC_SCREEN_FAILED);
}

void VcSaveScreen_Enter(void) {
    sSettle = false;
    sTap = 0;
    sView.step = VC_SCREEN_OFF;
    sView.generation++;
}

static void Start(void) {
    sRowBefore = gFileSelectState.unk6;
    sView.titles = (uint8_t)VcSaveImport_TitleCount();
    if (sView.titles == 0) {
        SetStep(VC_SCREEN_NONE);
        return;
    }
    SetStep(VC_SCREEN_ASK);
}

/* The cursor of the two lists. */
static void Move(u32 keys) {
    int row = gFileSelectState.unk6;
    if (keys == DPAD_UP && row > 0) --row;
    if (keys == DPAD_DOWN && row < VC_SAVE_SLOTS - 1) ++row;
    if (row == gFileSelectState.unk6) return;
    gFileSelectState.unk6 = (u8)row;
    ShowFocus();
    SoundReq(SFX_TEXTBOX_CHOICE);
}

bool VcSaveScreen_Run(void) {
    if (sView.step == VC_SCREEN_OFF) {
        if (VcSaveImport_State() == VC_IMPORT_IDLE) return false;
        Start();
        return true;
    }
    if (sSettle) {
        sSettle = false;
        for (int i = 0; i < VC_SAVE_SLOTS; ++i) gFileSelectState.saveStatus[i] = sStatus[i];
        return true;
    }

    const int tap = sTap;
    sTap = 0;
    if (gFileSelectState.isTransitioning) return true;
    u32 keys = gInput.newKeys;
    const bool list = sView.step == VC_SCREEN_PICK || sView.step == VC_SCREEN_SLOT;
    if (tap == VC_TAP_A) keys = A_BUTTON;
    else if (tap == VC_TAP_B) keys = B_BUTTON;
    else if (tap >= VC_TAP_ROW0 && tap < VC_TAP_ROW0 + VC_SAVE_SLOTS && list) {
        if (gFileSelectState.unk6 == tap - VC_TAP_ROW0) keys = A_BUTTON;
        else {
            gFileSelectState.unk6 = (u8)(tap - VC_TAP_ROW0);
            ShowFocus();
            SoundReq(SFX_TEXTBOX_CHOICE);
            return true;
        }
    }
    const bool yes = (keys & (A_BUTTON | START_BUTTON)) != 0, no = !yes && (keys & B_BUTTON) != 0;
    if (no) SoundReq(SFX_MENU_CANCEL);

    switch (sView.step) {
        case VC_SCREEN_ASK:
            if (yes) {
                SoundReq(SFX_TEXTBOX_SELECT);
                ShowGbaFiles(0, 0);
                gFileSelectState.unk6 = (u8)FirstRow(true);
                ShowFocus();
                SetStep(VC_SCREEN_PICK);
            } else if (no) {
                Finish("skipped", sRowBefore);
            }
            break;
        case VC_SCREEN_PICK:
            if (yes && sView.files[gFileSelectState.unk6].used) {
                SoundReq(SFX_TEXTBOX_SELECT);
                sSource = gFileSelectState.unk6;
                ShowOwnFiles(0);
                gFileSelectState.unk6 = (u8)FirstRow(false);
                ShowFocus();
                SetStep(VC_SCREEN_SLOT);
            } else if (yes) {
                SoundReq(SFX_MENU_ERROR);
            } else if (no) {
                Finish("skipped", sRowBefore);
            } else if (sView.titles > 1 && (keys == DPAD_LEFT || keys == DPAD_RIGHT)) {
                ShowGbaFiles((sView.title + (keys == DPAD_LEFT ? sView.titles - 1 : 1)) % sView.titles, 0);
                gFileSelectState.unk6 = (u8)FirstRow(true);
                ShowFocus();
                SoundReq(SFX_TEXTBOX_CHOICE);
            } else {
                Move(keys);
            }
            break;
        case VC_SCREEN_SLOT:
            if (yes && sView.files[gFileSelectState.unk6].used) {
                SoundReq(SFX_TEXTBOX_SELECT);
                SetStep(VC_SCREEN_REPLACE);
            } else if (yes) {
                CopyAndTell();
            } else if (no) {
                ShowGbaFiles(sView.title, sSource);
                SetStep(VC_SCREEN_PICK);
            } else {
                Move(keys);
            }
            break;
        case VC_SCREEN_REPLACE:
            if (yes) CopyAndTell();
            else if (no) SetStep(VC_SCREEN_SLOT);
            break;
        case VC_SCREEN_DONE:
            if (yes || no) Finish("copied", gFileSelectState.unk6);
            break;
        case VC_SCREEN_FAILED:
            if (yes || no) Finish("failed", sRowBefore);
            break;
        case VC_SCREEN_NONE:
            if (yes || no) Finish("none", sRowBefore);
            break;
    }
    return true;
}
