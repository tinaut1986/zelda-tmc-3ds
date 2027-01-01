#include "port_text_i18n.h"

#include <stdio.h>
#include <string.h>

#define CHECK(x)                                                              \
    do {                                                                      \
        if (!(x)) {                                                           \
            fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x);                   \
            return 1;                                                         \
        }                                                                     \
    } while (0)

int main(void) {
    /* Public Language enum: JP=0 EN=1 FR=2 DE=3 ES=4 IT=5. */
    Port_Text_SetLanguage(0);
    CHECK(Port_Text_GetLanguage() == PORT_TEXT_EN);
    Port_Text_SetLanguage(1);
    CHECK(Port_Text_GetLanguage() == PORT_TEXT_EN);
    Port_Text_SetLanguage(2);
    CHECK(Port_Text_GetLanguage() == PORT_TEXT_FR);
    Port_Text_SetLanguage(3);
    CHECK(Port_Text_GetLanguage() == PORT_TEXT_DE);
    Port_Text_SetLanguage(4);
    CHECK(Port_Text_GetLanguage() == PORT_TEXT_ES);
    Port_Text_SetLanguage(5);
    CHECK(Port_Text_GetLanguage() == PORT_TEXT_IT);
    Port_Text_SetLanguage(6);
    CHECK(Port_Text_GetLanguage() == PORT_TEXT_EN);
    Port_Text_SetLanguage(-1);
    CHECK(Port_Text_GetLanguage() == PORT_TEXT_EN);

    /* A Russian ROM turns English, and only English, into Russian. */
    Port_Text_SetRussianRom(1);
    Port_Text_SetLanguage(1);
    CHECK(Port_Text_GetLanguage() == PORT_TEXT_RU);
    Port_Text_SetLanguage(2);
    CHECK(Port_Text_GetLanguage() == PORT_TEXT_FR);
    Port_Text_SetRussianRom(0);
    {
        const char* ru = "\xD0\x90\xD1\x8F\xD0\x81\xD1\x91"; /* A, ya, YO, yo */
        CHECK(Port_Text_Utf8Next(&ru) == 0x80);
        CHECK(Port_Text_Utf8Next(&ru) == 0x9F);
        CHECK(Port_Text_Utf8Next(&ru) == 0xA0);
        CHECK(Port_Text_Utf8Next(&ru) == 0xA0);
    }

    /* English and unknown strings come back untouched (same pointer). */
    const char* unknown = "NOT IN THE TABLE";
    Port_Text_SetLanguage(4);
    CHECK(Port_Text_Tr(unknown) == unknown);
    Port_Text_SetLanguage(1);
    CHECK(strcmp(Port_Text_Tr("BACK"), "BACK") == 0);
    Port_Text_SetLanguage(4);
    CHECK(strcmp(Port_Text_Tr("BACK"), "ATR\xC3\x81S") == 0);
    CHECK(strcmp(Port_Text_TrFor(PORT_TEXT_DE, "BACK"), "ZUR\xC3\x9C" "CK") == 0);
    CHECK(Port_Text_TrFor(PORT_TEXT_FR, NULL) == NULL);

    /* Table shape: no empty cell, no duplicate English key, and a
     * translation is never wildly longer than its English (chips and
     * buttons are sized to the English word). */
    int n = Port_Text_EntryCount();
    CHECK(n > 100);
    for (int i = 0; i < n; i++) {
        const char* en = Port_Text_EntryAt(i, PORT_TEXT_EN);
        CHECK(en != NULL && en[0] != '\0');
        for (int j = i + 1; j < n; j++) {
            if (strcmp(en, Port_Text_EntryAt(j, PORT_TEXT_EN)) == 0) {
                fprintf(stderr, "duplicate key: %s\n", en);
                return 1;
            }
        }
        for (int lang = PORT_TEXT_FR; lang < PORT_TEXT_COUNT; lang++) {
            const char* t = Port_Text_EntryAt(i, (PortTextLanguage)lang);
            if (t == NULL || t[0] == '\0') {
                fprintf(stderr, "empty cell: %s [%d]\n", en, lang);
                return 1;
            }
        }
    }

    /* Quarter-width cells of the compact OPTIONS page hold 12 characters of
     * the 5x7 font (6 px each in ~76 px); a longer word would run into the
     * next cell. Footer-only hints ("CLOSE WITH X OR A TAP OUTSIDE") are not cells. */
    static const char* const kCellWords[] = {
        "VIEW", "STYLE", "FRAMES", "TOP HUD", "TURBO", "VOLUME", "AUTOSAVE", "HOLD TEXT", "MAP FOLLOW",
        "CREST PINS", "FLOOR BACK", "COLOURS", "THEME", "SHOW FPS", "SHOW", "HIDE", "ON", "OFF", "RESTART",
        "ORIGINAL", "STABLE", "SLATE", "PARCHMENT", "NIGHT GOLD", "FOREST", "PATTERN", "NONE", "BACK",
        "PREV", "NEXT", "SAVE OVER", "DELETE", "LOAD", "SURE?", "AUTO", "BILINEAR", "PIXEL P.", "GBA GRID",
        "INTERFACE", "NEIGHBOURS", "DEPTH", "LAYERS", "TURBO MODE", "HOLD", "TOGGLE", "ITEMS", "TABS",
        "MODE", "BRIGHTNESS", "CONTRAST", "SATURATION",
        "GAMMA", "GBA", "CUSTOM", "VIVID", "SHADOWS", "MIDTONES",
    };
    for (size_t i = 0; i < sizeof(kCellWords) / sizeof(kCellWords[0]); i++) {
        for (int lang = PORT_TEXT_FR; lang < PORT_TEXT_COUNT; lang++) {
            const char* t = Port_Text_TrFor((PortTextLanguage)lang, kCellWords[i]);
            int n = 0;
            for (const char* p = t; *p; n++) {
                (void)Port_Text_Utf8Next(&p);
            }
            if (n > 12) {
                fprintf(stderr, "too wide for a cell (%d): %s -> %s\n", n, kCellWords[i], t);
                return 1;
            }
        }
    }

    /* The double-width cells (GAME's TURBO BUTTON spans two columns) hold
     * twice the room; they still must not run into the next cell. */
    static const char* const kWideCellWords[] = { "TURBO BUTTON", "IMPORT GBA SAVE", "AT THE NEXT START" };
    for (size_t i = 0; i < sizeof(kWideCellWords) / sizeof(kWideCellWords[0]); i++) {
        for (int lang = PORT_TEXT_FR; lang < PORT_TEXT_COUNT; lang++) {
            const char* t = Port_Text_TrFor((PortTextLanguage)lang, kWideCellWords[i]);
            int n = 0;
            for (const char* p = t; *p; n++) {
                (void)Port_Text_Utf8Next(&p);
            }
            if (n > 24) {
                fprintf(stderr, "too wide for a wide cell (%d): %s -> %s\n", n, kWideCellWords[i], t);
                return 1;
            }
        }
    }

    /* UTF-8 -> game charcode (Latin-1 for the accented range). */
    const char* p = "a\xC3\xA9\xC3\x91\xE2\x99\xAA!";
    CHECK(Port_Text_Utf8Next(&p) == 'a');
    CHECK(Port_Text_Utf8Next(&p) == 0xE9);
    CHECK(Port_Text_Utf8Next(&p) == 0xD1);
    CHECK(Port_Text_Utf8Next(&p) == '?'); /* U+266A is outside Latin-1 */
    CHECK(Port_Text_Utf8Next(&p) == '!');
    CHECK(*p == '\0');
    CHECK(Port_Text_Utf8Next(&p) == 0 && *p == '\0'); /* never past the NUL */

    CHECK(Port_Text_BaseLetter(0xE9) == 'e');
    CHECK(Port_Text_BaseLetter(0xC9) == 'E');
    CHECK(Port_Text_BaseLetter(0xD1) == 'N');
    CHECK(Port_Text_BaseLetter(0xDC) == 'U');
    CHECK(Port_Text_BaseLetter(0xA1) == 0);
    CHECK(Port_Text_BaseLetter(0xDF) == 0);
    CHECK(Port_Text_BaseLetter('A') == 0);

    puts("text_i18n_test OK");
    return 0;
}
