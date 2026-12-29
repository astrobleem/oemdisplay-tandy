/* Checks SAVE.H: which COOKIE.SAV and COOKIE2.SAV files are accepted and which are not.
 *
 *   gcc -x c -std=c89 -Wall -Wextra -o testsave TESTSAVE.C && ./testsave     on any computer
 *   cl /AS /G0 /W3 TESTSAVE.C                                                16-bit, with Microsoft C 6
 *
 * oldWrite and oldRead repeat what the first Cookie (examples/COOKIE) does, with its
 * numbers held to 16 bits, so that a computer with wider ones gives the same answers.
 */
#include <stdio.h>
#include <string.h>
#include "SAVE.H"

static long checks, failures;

static void check(int ok, char *what, long at)
{
    checks++;
    if (!ok && ++failures <= 20)
        printf("FAIL %s at %ld\n", what, at);
}

static void oldWrite(unsigned char *b, long cookies, unsigned cps)
{
    int i;
    long v = cookies;
    unsigned short s = 0x436bu;

    b[0] = 'T'; b[1] = 'C'; b[2] = 'C'; b[3] = 1;
    for (i = 4; i < 8; i++) {
        b[i] = (unsigned char)(v & 255L);
        v >>= 8;
    }
    b[8] = (unsigned char)cps;
    b[9] = (unsigned char)(cps >> 8);
    for (i = 0; i < 10; i++)
        s = (unsigned short)((s << 1) ^ b[i] ^ (s >> 15));
    b[10] = (unsigned char)s;
    b[11] = (unsigned char)(s >> 8);
}

static int oldRead(unsigned char *b, int n)
{
    unsigned short c, s = 0x436bu;
    unsigned long v;
    int i;

    if (n != 12 || b[0] != 'T' || b[1] != 'C' || b[2] != 'C' || b[3] != 1)
        return 0;
    v = get32(b + 4);
    c = get16(b + 8);
    for (i = 0; i < 10; i++)
        s = (unsigned short)((s << 1) ^ b[i] ^ (s >> 15));
    return v <= 999999UL && c <= 999 && s == get16(b + 10);
}

static void seal(unsigned char *b, int n)
{
    put16(b + n, checksum(b, n));
}

static int same(const SAVED *a, const SAVED *b)
{
    int i;

    for (i = 0; i < NSHOP; i++)
        if (a->owned[i] != b->owned[i])
            return 0;
    return a->version == b->version && a->bank == b->bank;
}

/* A refused file must leave the game it was read into alone. */
static int refused(const unsigned char *b, int n)
{
    SAVED s, was;

    s.version = 7;
    s.bank = 12345L;
    s.owned[0] = 1; s.owned[1] = 2; s.owned[2] = 3; s.owned[3] = 4; s.owned[4] = 5;
    was = s;
    return !saveDecode(b, n, &s) && same(&s, &was);
}

static void oldSaves(void)
{
    static const long banks[] = {0L, 1L, 255L, 256L, 32767L, 32768L, 65535L, 65536L, 999998L, 999999L};
    static const unsigned long bad[] = {1000000UL, 999999999UL, 0x7FFFFFFFUL, 0x80000000UL, 0xFFFFFFFFUL};
    unsigned char b[64];
    unsigned long c;
    SAVED s;
    int i, j;

    memset(b, 0, sizeof(b));
    for (i = 0; i < 10; i++)
        for (j = 0; j <= MAXOWN; j++) {
            oldWrite(b, banks[i], (unsigned)j);
            check(saveDecode(b, OLD_LEN, &s) && s.version == 1 && s.bank == banks[i] && s.owned[0] == j &&
                  !(s.owned[1] | s.owned[2] | s.owned[3] | s.owned[4]), "first Cookie's save", (long)j);
        }
    /* every count a 16-bit number can hold: we say what the first Cookie says */
    for (c = 0; c <= 65535UL; c++) {
        oldWrite(b, 100L, (unsigned)c);
        check(saveDecode(b, OLD_LEN, &s) == oldRead(b, OLD_LEN), "v1 count", (long)c);
        check((c <= 999UL) == oldRead(b, OLD_LEN), "v1 count range", (long)c);
    }
    for (i = 0; i < 5; i++) {
        oldWrite(b, (long)bad[i], 1);
        check(refused(b, OLD_LEN) && !oldRead(b, OLD_LEN), "v1 bank", (long)i);
    }
}

static void newSaves(void)
{
    static const unsigned long banks[] = {0UL, 1UL, 32767UL, 32768UL, 65535UL, 65536UL, 999999UL, 1000000UL,
        999999999UL, 1000000000UL, 0x7FFFFFFFUL, 0x80000000UL, 0xFFFFFFFFUL};
    unsigned char b[64];
    unsigned long c;
    SAVED s, t;
    int i, k;

    memset(b, 0, sizeof(b));
    t.version = 2;
    for (i = 0; i < NSHOP; i++)
        t.owned[i] = i + 1;
    for (i = 0; i < 13; i++) {
        t.bank = (long)banks[i];
        saveEncode(&t, b);
        if (banks[i] <= (unsigned long)MAXCOOK)
            check(saveDecode(b, SAVE_LEN, &s) && same(&s, &t), "v2 bank", (long)i);
        else
            check(refused(b, SAVE_LEN), "v2 bank too big", (long)i);
        check(!oldRead(b, SAVE_LEN), "first Cookie on a v2 save", (long)i);
    }
    /* every count, in every place */
    t.bank = 5000L;
    for (k = 0; k < NSHOP; k++) {
        saveEncode(&t, b);
        for (c = 0; c <= 65535UL; c++) {
            put16(b + 8 + 2 * k, (unsigned short)c);
            seal(b, 18);
            if (c <= (unsigned long)(k == PIN ? MAXPINS : MAXOWN))
                check(saveDecode(b, SAVE_LEN, &s) && (unsigned long)s.owned[k] == c, "v2 count", (long)c);
            else
                check(refused(b, SAVE_LEN), "v2 count too big", (long)c);
        }
    }
}

/* Every other length, every single wrong bit, every other version. */
static void damaged(const unsigned char *good, int len, char *what)
{
    unsigned char b[64];
    int n, i;

    memset(b, 0, sizeof(b));
    memcpy(b, good, len);
    check(!refused(b, len), what, -1L);
    for (n = -1; n <= SAVE_READ; n++)
        if (n != len)
            check(refused(b, n), what, (long)n);
    for (i = 0; i < len * 8; i++) {
        b[i / 8] ^= (unsigned char)(1 << (i % 8));
        check(refused(b, len), what, 100L + i);
        b[i / 8] ^= (unsigned char)(1 << (i % 8));
    }
    for (i = 0; i < 256; i++) {
        b[3] = (unsigned char)i;
        seal(b, len - 2);
        if (i != (int)good[3])
            check(refused(b, len), what, 1000L + i);
    }
}

int main(void)
{
    unsigned char b[64];
    SAVED t;
    int i;

    oldSaves();
    newSaves();
    memset(b, 0, sizeof(b));
    oldWrite(b, 4321L, 12);
    damaged(b, OLD_LEN, "damaged v1");
    t.bank = 123456789L;
    for (i = 0; i < NSHOP; i++)
        t.owned[i] = 12 - i;
    saveEncode(&t, b);
    damaged(b, SAVE_LEN, "damaged v2");
    printf("%s: %ld checks, %ld failed, int is %d bytes\n", failures ? "FAIL" : "PASS", checks, failures,
           (int)sizeof(int));
    return failures != 0;
}
