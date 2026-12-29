/* GIF to BMP core. See README.MD.
 *
 * gifconvert() and giferror() are the original interface and behave exactly as
 * before for existing callers. The three extras default to off: dithering is
 * off, no progress callback is set, and gifinfo() only reads headers.
 */
typedef int (*GIFPROGRESS)(int percent);

typedef struct {
    unsigned width, height, colors;   /* colors in the image's active palette */
    int interlaced;
    const char *reason;               /* NULL when the header allows conversion */
} GIFINFO;

int gifconvert(const char *input, const char *output, int mode);
const char *giferror(void);

/* Ordered 4x4 dithering toward the target palette. Off by default. */
void gifdither(int on);

/* Called about every ten per cent of rows, and once at 0. Return 0 to cancel;
 * the partial output is then removed and giferror() reports "Cancelled".
 * Pass NULL to stop calling it. */
void gifprogress(GIFPROGRESS fn);

/* Reads only the signature, screen size, extensions and first image header.
 * Returns 0 if the file cannot be read at all. */
int gifinfo(const char *input, GIFINFO *info);
