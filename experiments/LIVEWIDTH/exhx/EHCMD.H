#ifndef EH_COMMAND_H
#define EH_COMMAND_H

#include <limits.h>
#if CHAR_BIT != 8 || USHRT_MAX != 65535U
#error Expected byte and 16-bit word.
#endif

#define EH_PEN_BYTES 6U
#define EH_MODE_BYTES 32U

/* Owned value snapshot, not a descriptor for reading caller addresses.
 * Brush/clip presence are copied tags. This classifier has no Win/GDI API
 * nor any ability to construct pointers to those source records. */
typedef struct {
    unsigned short style, brush_present, clip_present;
    unsigned short pen_extent, mode_extent;
    unsigned char pen[EH_PEN_BYTES];
    unsigned char mode[EH_MODE_BYTES];
} EH_COPIED_CMD;

/* Accept the one deliberately narrow scratch role and set ink [0,15].
 * Refusal leaves a supplied output byte unchanged. */
int eh_solid_command(const EH_COPIED_CMD *, unsigned char *);
int eh_role_probe(void);
#endif
