#ifndef PORT_TURBO_ICON_H
#define PORT_TURBO_ICON_H

/* The turbo button's icon: a fast-forward mark drawn like an item icon, 16x16
 * in the HUD's item palette (OBJ palette 1), so the top screen's X/Y button and
 * the bottom screen's equip cell show it where an item's icon would be. */

#include <stdint.h>

#define PORT_TURBO_ICON_PALETTE 1u

/* Palette 1 indices: '#' 15 outline, 'H' 9 yellow, 'F' 8 orange, 'S' 7 dark orange. */
static const char* const kPortTurboIcon[16] = {
    "................",
    "................",
    "##......##......",
    "#H#.....#H#.....",
    "#HH#....#HH#....",
    "#HFF#...#HFF#...",
    "#HFFF#..#HFFF#..",
    "#HFFFF#.#HFFFF#.",
    "#FFFFSS##FFFFSS#",
    "#FFFSS#.#FFFSS#.",
    "#FFSS#..#FFSS#..",
    "#FSS#...#FSS#...",
    "#SS#....#SS#....",
    "##......##......",
    "................",
    "................",
};

static inline uint8_t Port_TurboIcon_Index(char c) {
    switch (c) {
        case '#': return 15;
        case 'H': return 9;
        case 'F': return 8;
        case 'S': return 7;
        default: return 0;
    }
}

/* The icon as four 4bpp tiles, in OBJ order (top-left, top-right, bottom-left, bottom-right). */
static inline void Port_TurboIcon_Tiles(uint8_t out[128]) {
    for (int i = 0; i < 128; i++) out[i] = 0;
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const uint8_t c = Port_TurboIcon_Index(kPortTurboIcon[y][x]);
            uint8_t* b = &out[((y >> 3) * 2 + (x >> 3)) * 32 + (y & 7) * 4 + ((x & 7) >> 1)];
            *b = (x & 1) ? (uint8_t)((*b & 0x0f) | (c << 4)) : (uint8_t)((*b & 0xf0) | c);
        }
    }
}

#endif
