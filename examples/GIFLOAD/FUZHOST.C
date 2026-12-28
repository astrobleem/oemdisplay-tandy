/* Feeds damaged GIFs to the decoder on a development computer.
 *
 *   gcc -g -fsanitize=address,undefined -o fuzz FUZHOST.C GIFCORE.C
 *   ./fuzz SAMPLE/TEST.GIF work.gif work.bmp
 *
 * 10,000 copies are cut short or get up to eight changed bytes, then go through every
 * output mode, dithered and plain. Any bad memory access stops the run.
 */
#include <stdio.h>
#include <string.h>
#include "GIFCORE.H"

static unsigned char whole[32768], copy[32768];
static unsigned state = 17;

static unsigned next(void)
{
    state = state * 1664525U + 1013904223U;
    return state >> 8;
}

int main(int argc, char **argv)
{
    static const int modes[4] = {16, 4, 5, 2};
    GIFINFO info;
    FILE *f;
    size_t n, size;
    int i, j, good = 0;

    if (argc != 4 || !(f = fopen(argv[1], "rb"))) {
        return 2;
    }
    n = fread(whole, 1, sizeof(whole), f);
    fclose(f);
    if (!n) {
        return 2;
    }
    for (i = 0; i < 10000; i++) {
        memcpy(copy, whole, n);
        size = n;
        if (i % 5 == 0) {
            size = next() % (n + 1);
        } else {
            for (j = 0; j < 1 + i % 8; j++) {
                /* Half of the changes go to the headers, where they do the most harm. */
                copy[next() % (j & 1 && n > 40 ? 40 : n)] ^= (unsigned char)next();
            }
        }
        f = fopen(argv[2], "wb");
        if (!f) {
            return 2;
        }
        fwrite(copy, 1, size, f);
        fclose(f);
        remove(argv[3]);
        gifdither(i / 4 & 1);
        gifinfo(argv[2], &info);
        good += gifconvert(argv[2], argv[3], modes[i & 3]);
    }
    printf("PASS 10000 damaged files, %d still convertible\n", good);
    return 0;
}
