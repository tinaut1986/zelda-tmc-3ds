/* The L button's "Fuse" label: see port_fuse_label.h. */
#include "port_fuse_label.h"

#include <string.h>

#include "port_text_i18n.h"

enum { LETTER_ROWS = 9, WORD_JP = PORT_TEXT_COUNT, WORD_COUNT };

/* Joining the pieces, as each version's dialogue says it where that is short enough to stand beside its longest R label
 * in the bottom screen's 72 px ("Vereinen", "Assembler", "Fusione" are not); in PortTextLanguage's order, then Japanese. The letters are those of
 * the game's R labels, their shades from white down: W D C b A (8 px capitals, 5 px small letters). */
static const char* const kWords[WORD_COUNT][LETTER_ROWS] = {
    /* EN: Fuse */
    { "....................",
      "WWWWW...............",
      "W...................",
      "W.....W..W.bWWD.bWWb",
      "WWWWC.W..W.W....W..W",
      "W.....W.AW.bWWb.WWWW",
      "W.....W.DW....W.W...",
      "W.....DW.W.DWWb.bWWD",
      "...................." },
    /* FR: Unir */
    { "W...W............",
      "W...W......W.....",
      "W...W............",
      "W...W.W.WD.W.WbWW",
      "W...W.WW.W.W.WW..",
      "W...W.WA.W.W.W...",
      "WC.CW.W..W.W.W...",
      "CWWWC.W..W.W.W...",
      "................." },
    /* DE: Fusion */
    { "...........................",
      "WWWWW...........W..........",
      "W..........................",
      "W.....W..W.bWWD.W.AWWA.W.WD",
      "WWWWC.W..W.W....W.WA.W.WW.W",
      "W.....W.AW.bWWb.W.W..W.WA.W",
      "W.....W.DW....W.W.WA.W.W..W",
      "W.....DW.W.DWWb.W.AWWA.W..W",
      "..........................." },
    /* ES: Unir */
    { "W...W............",
      "W...W......W.....",
      "W...W............",
      "W...W.W.WD.W.WbWW",
      "W...W.WW.W.W.WW..",
      "W...W.WA.W.W.W...",
      "WC.CW.W..W.W.W...",
      "CWWWC.W..W.W.W...",
      "................." },
    /* IT: Unire */
    { "W...W.................",
      "W...W......W..........",
      "W...W.................",
      "W...W.W.WD.W.WbWW.bWWb",
      "W...W.WW.W.W.WW...W..W",
      "W...W.WA.W.W.W....WWWW",
      "WC.CW.W..W.W.W....W...",
      "CWWWC.W..W.W.W....bWWD",
      "......................" },
    /* RU: Слить */
    { ".WWW....................",
      "WC.bW...................",
      "DC......................",
      "W......WWW.W..W.WWW.W...",
      "W......W.W.W..W..W..W...",
      "W......W.W.W.AW..W..WWWb",
      "CW..W.AW.W.WA.W..W..W..W",
      ".CWWC.W..W.W..W..W..WWWb",
      "........................" },
    /* JP: あわせる */
    { "..W......W...........W...DWWWD.",
      "DWWWWW..WWbWWb...W...W......W..",
      "..W......WWA.AW.WWWWWWW....W...",
      ".AWWWb...WA...W..W...W...CWWWb.",
      "CWW.WAW.AW....W..W.WWC..WWA.AWD",
      "W.W.W.W.WW....W..W.......CWC.AW",
      "WbWW..W..W...AW..WA.....AW.WbCW",
      ".WC.WWb..W.WWWb...WWWW...DWWWD.",
      "..............................." },
};

static bool IsLetter(char c) {
    return c != '.' && c != '\0';
}

static uint8_t Shade(char c) {
    switch (c) {
        case 'D':
            return PORT_FUSE_LABEL_WHITE - 1;
        case 'C':
            return PORT_FUSE_LABEL_WHITE - 2;
        case 'b':
            return PORT_FUSE_LABEL_SHADOW;
        case 'A':
            return PORT_FUSE_LABEL_SHADOW - 1;
        default:
            return PORT_FUSE_LABEL_WHITE;
    }
}

int Port_FuseLabel_Build(int publicLanguage, uint8_t out[PORT_FUSE_LABEL_W * PORT_FUSE_LABEL_H]) {
    const int word = publicLanguage == 0 /* LANGUAGE_JP */ ? WORD_JP : (int)Port_Text_GetLanguage();
    const char* const* rows = kWords[word];
    const int w = (int)strlen(rows[0]);
    /* 1 = letter or outline, a pixel of margin round it all */
    bool solid[LETTER_ROWS + 3][PORT_FUSE_LABEL_W] = { { false } };
#define LETTER(x, y) ((x) >= 0 && (x) < w && (y) >= 0 && (y) < LETTER_ROWS && IsLetter(rows[y][x]))
    memset(out, 0, PORT_FUSE_LABEL_W * PORT_FUSE_LABEL_H);
    for (int y = 0; y < LETTER_ROWS + 2; y++) {
        for (int x = 0; x < w + 2; x++) {
            const int lx = x - 1, ly = y - 1;
            uint8_t* p = &out[y * PORT_FUSE_LABEL_W + x];
            if (LETTER(lx, ly)) *p = Shade(rows[ly][lx]);
            else if (LETTER(lx - 1, ly) || LETTER(lx + 1, ly) || LETTER(lx, ly - 1) || LETTER(lx, ly + 1))
                *p = PORT_FUSE_LABEL_OUTLINE;
            solid[y][x] = *p != 0;
        }
    }
#undef LETTER
    /* The shadow, a pixel down and right of both. */
    for (int y = 1; y < LETTER_ROWS + 3; y++)
        for (int x = 1; x < w + 3; x++)
            if (!solid[y][x] && solid[y - 1][x - 1]) out[y * PORT_FUSE_LABEL_W + x] = PORT_FUSE_LABEL_SHADOW;
    return w + 3;
}

bool Port_FuseLabel_OverButton(int width, int publicLanguage) {
    return width <= PORT_FUSE_LABEL_OVER_MAX && publicLanguage != 0 && !Port_Text_IsRussianRom();
}
