/* GIF to BMP core: decodes one GIF87a or GIF89a image into a bottom-up BMP.
 *
 * It reads the input once and keeps only fixed-size tables, so no whole-frame
 * buffer is needed. Each decoded row is written straight into the output file.
 * The output is created with O_EXCL and removed again on any failure.
 *
 * C89, 16-bit int safe. The dither and progress hooks are optional and off by
 * default, so the plain path writes the same bytes it always did.
 */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#ifndef _MSC_VER
#include <unistd.h>
#ifndef O_BINARY
#define O_BINARY 0
#endif
#else
#include <io.h>
#endif
#include "GIFCORE.H"

#define MAXW 320
#define MAXH 200
#define MAXFILE 262144L
#define LZWMAX 4096

static FILE *infile, *outfile;
static unsigned short prefix[LZWMAX];
static unsigned char suffix[LZWMAX], stackbuf[LZWMAX], pal[768], map[256], row[160];
static unsigned char target[48];
static unsigned char dit1[256], dit2[256], dthr[256];
static const unsigned char bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
static unsigned width, height, stride, colors, depth, palcount, x, y, pass, interlace;
static unsigned remain, nbits;
static unsigned long bits, pixels;
static long offset;
static const char *error;
static int dither;
static GIFPROGRESS progress;
static unsigned donerows, nextpct;

const char *giferror(void)
{
    return error;
}

void gifdither(int on)
{
    dither = on != 0;
}

void gifprogress(GIFPROGRESS fn)
{
    progress = fn;
}

static int fail(const char *s)
{
    error = s;
    return 0;
}

static int byte(void)
{
    return getc(infile);
}

static int getbytes(unsigned char *b, unsigned n)
{
    return fread(b, 1, n, infile) == n;
}

/* Skips a run of data sub-blocks. Returns 1 at the zero-length terminator. */
static int skipblocks(void)
{
    int n, i;

    while ((n = byte()) > 0) {
        for (i = 0; i < n; i++) {
            if (byte() < 0) {
                return 0;
            }
        }
    }
    return n == 0;
}

static int putbyte(unsigned n)
{
    return putc(n & 255, outfile) != EOF;
}

static int putword(unsigned n)
{
    return putbyte(n) && putbyte(n >> 8);
}

static int putlong(unsigned long n)
{
    return putword((unsigned)n) && putword((unsigned)(n >> 16));
}

/* Sets the target palette and the number of colors for the output mode. */
static void palette(int mode)
{
    unsigned i;
    static unsigned char ega[48] = {
        0, 0, 0, 0, 0, 128, 0, 128, 0, 0, 128, 128, 128, 0, 0, 128,
        0, 128, 128, 128, 0, 128, 128, 128, 64, 64, 64, 0, 0, 255, 0, 255,
        0, 0, 255, 255, 255, 0, 0, 255, 0, 255, 255, 255, 0, 255, 255, 255
    };
    static unsigned char cm[12] = {0, 0, 0, 0, 255, 255, 255, 0, 255, 255, 255, 255};
    static unsigned char rg[12] = {0, 0, 0, 255, 0, 0, 0, 255, 0, 255, 255, 255};

    memset(target, 0, sizeof(target));
    colors = 16;
    depth = 4;
    if (mode == 2) {
        colors = 2;
        depth = 1;
        target[3] = target[4] = target[5] = 255;
    } else if (mode == 4 || mode == 5) {
        colors = 4;
        memcpy(target, mode == 4 ? cm : rg, 12);
    } else {
        for (i = 0; i < 48; i++) {
            target[i] = ega[i];
        }
    }
}

/* Index of the target color nearest to p. Ties go to the lowest index. */
static unsigned nearest(const long *p)
{
    unsigned j, k, best = 0;
    long d, v, min = 0x7fffffffL;

    for (j = 0; j < colors; j++) {
        d = 0;
        for (k = 0; k < 3; k++) {
            v = p[k] - target[j * 3 + k];
            d += v * v;
        }
        if (d < min) {
            min = d;
            best = j;
        }
    }
    return best;
}

/* Two colors per palette entry, and how far to lean toward the second one.
 * The second color is the nearest one to the reflected point 2s - c1, so the
 * pair brackets the source color on the line between them. The threshold t is
 * the share of the second color, in sixteenths.
 */
static void ditherentry(unsigned i, const long *s)
{
    long c1[3], q[3], num = 0, den = 0, dc, t;
    unsigned k, first, second;

    first = map[i];
    for (k = 0; k < 3; k++) {
        c1[k] = target[first * 3 + k];
        q[k] = 2 * s[k] - c1[k];
    }
    second = nearest(q);
    dit1[i] = (unsigned char)first;
    dit2[i] = (unsigned char)second;
    dthr[i] = 0;
    if (second == first) {
        return;
    }
    for (k = 0; k < 3; k++) {
        dc = (long)target[second * 3 + k] - c1[k];
        num += (s[k] - c1[k]) * dc;
        den += dc * dc;
    }
    t = den ? (num * 16 + den / 2) / den : 0;
    if (t < 0) {
        t = 0;
    }
    if (t > 16) {
        t = 16;
    }
    dthr[i] = (unsigned char)t;
}

static void makemap(void)
{
    unsigned i;
    long s[3];

    for (i = 0; i < palcount; i++) {
        s[0] = pal[i * 3];
        s[1] = pal[i * 3 + 1];
        s[2] = pal[i * 3 + 2];
        map[i] = (unsigned char)nearest(s);
        if (dither) {
            ditherentry(i, s);
        }
    }
}

/* Output color for source index v at the current pixel. */
static unsigned colorfor(unsigned v)
{
    if (!dither) {
        return map[v];
    }
    return dthr[v] > bayer[((y & 3) << 2) | (x & 3)] ? dit2[v] : dit1[v];
}

static int bmpheader(void)
{
    unsigned i, n;

    stride = ((width * depth + 31) / 32) * 4;
    offset = 54L + (long)colors * 4;
    if (!putword(0x4d42) || !putlong(offset + (long)stride * height) || !putlong(0) ||
        !putlong(offset) || !putlong(40) || !putlong(width) || !putlong(height) ||
        !putword(1) || !putword(depth) || !putlong(0) || !putlong((long)stride * height) ||
        !putlong(0) || !putlong(0) || !putlong(colors) || !putlong(colors)) {
        return 0;
    }
    for (i = 0; i < colors; i++) {
        if (!putbyte(target[i * 3 + 2]) || !putbyte(target[i * 3 + 1]) ||
            !putbyte(target[i * 3]) || !putbyte(0)) {
            return 0;
        }
    }
    memset(row, 0, sizeof(row));
    for (n = 0; n < height; n++) {
        if (fwrite(row, 1, stride, outfile) != stride) {
            return 0;
        }
    }
    return 1;
}

/* Calls the progress hook at 0 and then about every ten per cent of rows. */
static int report(void)
{
    unsigned long pct;

    if (!progress) {
        return 1;
    }
    pct = (unsigned long)donerows * 100UL / height;
    if (pct < nextpct) {
        return 1;
    }
    nextpct = (unsigned)(pct / 10 * 10 + 10);
    return progress((int)pct) != 0;
}

/* Adds one decoded source index to the current row, and writes the row when full. */
static int pixel(unsigned v)
{
    static const unsigned starts[4] = {0, 4, 2, 1}, steps[4] = {8, 8, 4, 2};

    if (v >= palcount) {
        return fail("Pixel outside palette");
    }
    if (pixels >= (unsigned long)width * height) {
        return fail("Too many pixels");
    }
    v = colorfor(v);
    if (depth == 1) {
        row[x >> 3] |= (unsigned char)(v << (7 - (x & 7)));
    } else {
        row[x >> 1] |= (unsigned char)(v << ((x & 1) ? 0 : 4));
    }
    x++;
    pixels++;
    if (x == width) {
        if (y >= height) {
            return fail("Invalid row");
        }
        if (fseek(outfile, offset + (long)(height - 1 - y) * stride, SEEK_SET) ||
            fwrite(row, 1, stride, outfile) != stride) {
            return fail("Cannot write BMP");
        }
        memset(row, 0, sizeof(row));
        x = 0;
        if (!interlace) {
            y++;
        } else {
            y += steps[pass];
            while (y >= height && pass < 3) {
                y = starts[++pass];
            }
        }
        donerows++;
        if (!report()) {
            return fail("Cancelled");
        }
    }
    return 1;
}

/* GIF data bytes are little-bit-endian and may cross sub-block boundaries. */
static int code(unsigned size)
{
    int b;
    unsigned v;

    while (nbits < size) {
        if (!remain) {
            b = byte();
            if (b <= 0) {
                return -1;
            }
            remain = (unsigned)b;
        }
        b = byte();
        if (b < 0) {
            return -1;
        }
        remain--;
        bits |= (unsigned long)b << nbits;
        nbits += 8;
    }
    v = (unsigned)(bits & ((1U << size) - 1));
    bits >>= size;
    nbits -= size;
    return (int)v;
}

static int decode(void)
{
    int c, min = byte(), firstcode, have = 0;
    unsigned clear, end, next, size, old = 0, first = 0, cur, n, i;

    if (min < 2 || min > 8) {
        return fail("Invalid LZW minimum");
    }
    clear = 1U << min;
    end = clear + 1;
    next = end + 1;
    size = min + 1;
    remain = nbits = 0;
    bits = 0;
    pixels = 0;
    x = y = pass = 0;
    firstcode = code(size);
    if (firstcode != (int)clear) {
        return fail("Missing initial clear");
    }
    if (!report()) {
        return fail("Cancelled");
    }
    for (;;) {
        c = code(size);
        if (c < 0) {
            return fail("Truncated LZW stream");
        }
        if (c == (int)clear) {
            next = end + 1;
            size = min + 1;
            have = 0;
            continue;
        }
        if (c == (int)end) {
            break;
        }
        if (!have) {
            if ((unsigned)c >= clear) {
                return fail("Invalid first LZW code");
            }
            first = old = (unsigned)c;
            if (!pixel(first)) {
                return 0;
            }
            have = 1;
            continue;
        }
        cur = (unsigned)c;
        n = 0;
        if (cur == next) {
            stackbuf[n++] = (unsigned char)first;
            cur = old;
        } else if (cur > next) {
            return fail("Invalid LZW code");
        }
        while (cur >= clear) {
            if (cur >= next || cur <= end || n >= 4095) {
                return fail("Invalid LZW chain");
            }
            stackbuf[n++] = suffix[cur];
            cur = prefix[cur];
        }
        first = cur;
        stackbuf[n++] = (unsigned char)first;
        for (i = n; i; i--) {
            if (!pixel(stackbuf[i - 1])) {
                return 0;
            }
        }
        if (next < LZWMAX) {
            prefix[next] = (unsigned short)old;
            suffix[next] = (unsigned char)first;
            next++;
            if (next == (1U << size) && size < 12) {
                size++;
            }
        }
        old = (unsigned)c;
    }
    if (pixels != (unsigned long)width * height) {
        return fail("Wrong pixel count");
    }
    /* The end code may leave padding bits, but no extra image-data bytes. */
    while (remain) {
        if (byte() < 0) {
            return fail("Truncated data block");
        }
        remain--;
    }
    if (byte() != 0) {
        return fail("Data after LZW end");
    }
    return 1;
}

/* Walks the GIF grammar. With headersonly set it stops after the first image
 * descriptor and its palette, which is enough for gifinfo(). Otherwise it
 * decodes the image and checks the trailer.
 */
static int parse(int headersonly)
{
    unsigned char h[6], d[7], id[9], gce[4];
    int tag, label, seen = 0, gct = 0;
    unsigned flags;

    if (!getbytes(h, 6) || (memcmp(h, "GIF87a", 6) && memcmp(h, "GIF89a", 6))) {
        return fail("Not GIF87a/GIF89a");
    }
    if (!getbytes(d, 7)) {
        return fail("Truncated screen");
    }
    width = d[0] + ((unsigned)d[1] << 8);
    height = d[2] + ((unsigned)d[3] << 8);
    if (!width || width > MAXW || !height || height > MAXH) {
        return fail("Limit is 320 by 200");
    }
    if (d[4] & 128) {
        palcount = 2U << (d[4] & 7);
        if (!getbytes(pal, palcount * 3)) {
            return fail("Truncated palette");
        }
        gct = 1;
    }
    while ((tag = byte()) != 0x3b) {
        if (tag < 0) {
            return fail("Missing GIF trailer");
        }
        if (tag == 0x21) {
            label = byte();
            if (label == 0xf9) {
                if (seen) {
                    return fail("Control after image");
                }
                if (byte() != 4 || !getbytes(gce, 4) || byte() != 0) {
                    return fail("Invalid control block");
                }
                if (gce[0] & 1) {
                    return fail("Transparency unsupported");
                }
                if ((gce[0] & 0xe2) || ((gce[0] >> 2) & 7) > 3) {
                    return fail("Unsupported control flags");
                }
            } else if (label == 0xfe) {
                if (!skipblocks()) {
                    return fail("Truncated comment");
                }
            } else {
                return fail("Application/text extensions unsupported");
            }
        } else if (tag == 0x2c) {
            if (seen) {
                return fail("Multiple images unsupported");
            }
            seen = 1;
            if (!getbytes(id, 9)) {
                return fail("Truncated image descriptor");
            }
            if (id[0] || id[1] || id[2] || id[3] ||
                id[4] + ((unsigned)id[5] << 8) != width ||
                id[6] + ((unsigned)id[7] << 8) != height) {
                return fail("Subrect images unsupported");
            }
            flags = id[8];
            if (flags & 0x18) {
                return fail("Reserved image flags");
            }
            interlace = flags & 64;
            if (flags & 128) {
                palcount = 2U << (flags & 7);
                if (!getbytes(pal, palcount * 3)) {
                    return fail("Truncated local palette");
                }
            } else if (!gct) {
                return fail("Missing palette");
            }
            if (headersonly) {
                return 1;
            }
            makemap();
            if (!bmpheader()) {
                return fail("Cannot write BMP");
            }
            if (!decode()) {
                return 0;
            }
        } else {
            return fail("Unknown GIF block");
        }
    }
    if (!seen) {
        return fail("No image");
    }
    if (byte() != EOF) {
        return fail("Trailing data");
    }
    return 1;
}

int gifconvert(const char *input, const char *output, int mode)
{
    long size;
    int ok, fd;

    error = "OK";
    infile = outfile = NULL;
    if (mode != 2 && mode != 4 && mode != 5 && mode != 16) {
        return fail("Invalid output mode");
    }
    /* Refuse any existing destination, including the input itself. */
    infile = fopen(input, "rb");
    if (!infile) {
        return fail("Cannot open GIF");
    }
    if (fseek(infile, 0, SEEK_END) || (size = ftell(infile)) < 0 || size > MAXFILE ||
        fseek(infile, 0, SEEK_SET)) {
        fclose(infile);
        return fail("Input exceeds 256 KB");
    }
    fd = open(output, O_WRONLY | O_CREAT | O_EXCL | O_BINARY, S_IREAD | S_IWRITE);
    if (fd < 0) {
        fclose(infile);
        return fail("Output exists or cannot create");
    }
    outfile = fdopen(fd, "wb");
    if (!outfile) {
        close(fd);
        remove(output);
        fclose(infile);
        return fail("Cannot open BMP stream");
    }
    palette(mode);
    donerows = 0;
    nextpct = 0;
    ok = parse(0);
    if (ferror(infile)) {
        ok = fail("Cannot read GIF");
    }
    fclose(infile);
    if (fclose(outfile)) {
        ok = fail("Cannot close BMP");
    }
    if (!ok && remove(output)) {
        fail("Failed; cannot remove output");
    }
    return ok;
}

int gifinfo(const char *input, GIFINFO *info)
{
    long size;
    int ok;

    error = "OK";
    width = height = palcount = 0;
    interlace = 0;
    info->width = info->height = info->colors = 0;
    info->interlaced = 0;
    info->reason = NULL;
    infile = fopen(input, "rb");
    if (!infile) {
        info->reason = "Cannot open GIF";
        return 0;
    }
    size = 0;
    if (fseek(infile, 0, SEEK_END) || (size = ftell(infile)) < 0 || fseek(infile, 0, SEEK_SET)) {
        size = 0;
    }
    ok = parse(1);
    if (ferror(infile)) {
        ok = fail("Cannot read GIF");
    }
    fclose(infile);
    infile = NULL;
    info->width = width;
    info->height = height;
    info->colors = palcount;
    info->interlaced = interlace ? 1 : 0;
    if (!ok) {
        info->reason = error;
    } else if (size > MAXFILE) {
        info->reason = "Input exceeds 256 KB";
    }
    return 1;
}

#ifdef HOSTCLI
#include <stdlib.h>

/* Host test switch: report progress, then ask for cancellation at once. */
static int cancelnow(int percent)
{
    (void)percent;
    return 0;
}

/* Host driver for the tests. Usage:
 *   gifconvert input.gif output.bmp mode [d|x]  d = dither, x = cancel at 0 per cent
 *   gifconvert -i input.gif                     print: width height colors interlaced reason
 */
int main(int argc, char **argv)
{
    GIFINFO info;

    if (argc == 3 && strcmp(argv[1], "-i") == 0) {
        if (!gifinfo(argv[2], &info)) {
            printf("0 0 0 0 unreadable\n");
            return 1;
        }
        printf("%u %u %u %d %s\n", info.width, info.height, info.colors, info.interlaced,
               info.reason ? info.reason : "OK");
        return 0;
    }
    if (argc != 4 && argc != 5) {
        fprintf(stderr, "gifconvert input.gif output.bmp mode[2,4,5,16] [d|x]\n");
        return 2;
    }
    if (argc == 5 && argv[4][0] == 'd') {
        gifdither(1);
    }
    if (argc == 5 && argv[4][0] == 'x') {
        gifprogress(cancelnow);
    }
    if (!gifconvert(argv[1], argv[2], atoi(argv[3]))) {
        fprintf(stderr, "%s\n", giferror());
        return 1;
    }
    return 0;
}
#endif
