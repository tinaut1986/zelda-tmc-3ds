#ifndef PORT_FUSE_LABEL_API_H
#define PORT_FUSE_LABEL_API_H

/*
 * The label of the L button when it would start a kinstone fusion with whom
 * Link has in front ("Fuse", "Unir", ...). The game has none: its only sign is
 * the thought bubble over that character. It is lettered here in the hand of
 * the R button's labels (sprite 322: SPEAK, OPEN...), with their outline and
 * shadow, in the colours of the buttons' palette.
 */
#include <stdbool.h>
#include <stdint.h>

enum {
    PORT_FUSE_LABEL_W = 48,
    PORT_FUSE_LABEL_H = 16,
    /* The first row with ink, and how far that is above the button's element position (as in the R labels). */
    PORT_FUSE_LABEL_RISE = 8,
    /* Indices in the HUD buttons' palette bank (greys shared by the label and button art). */
    PORT_FUSE_LABEL_SHADOW = 11,
    PORT_FUSE_LABEL_WHITE = 14,
    PORT_FUSE_LABEL_OUTLINE = 15,
};

/* Letters the label in the game's language into `out` (palette indices, 0 = clear), from its top left corner.
 * Returns its width in pixels. `publicLanguage` is include/main.h's Language; Russian ROMs are told apart by
 * port_text_i18n. */
int Port_FuseLabel_Build(int publicLanguage, uint8_t out[PORT_FUSE_LABEL_W * PORT_FUSE_LABEL_H]);

/* The top screen: R's label lies on R, from its letter to the left. L's does the same mirrored, from
 * PORT_FUSE_LABEL_OVER_X (in the button's 24 px picture) to the right, if it ends before the SPEAK that is on R at the
 * same time; a longer one goes to L's left. */
enum { PORT_FUSE_LABEL_OVER_X = 10, PORT_FUSE_LABEL_OVER_MAX = 30 };
bool Port_FuseLabel_OverButton(int width, int publicLanguage);

/* src/playerUtils.c: L would start a fusion now. Game thread. */
bool Port_FuseAvailable(void);

#endif
