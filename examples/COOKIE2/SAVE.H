/* Cookie's save files. No Windows calls, so TESTSAVE.C can check them on any computer and as
 * 16-bit code.
 *
 * Version 1, 12 bytes, written by the first Cookie:
 *   "TCC" 1, bank (4 bytes), cookies per second (2), checksum of the first 10 bytes (2)
 * Version 2, 20 bytes:
 *   "TCC" 2, bank (4), five owned counts (2 each, the last is the rolling pins), checksum of 18
 *
 * A file is good only if every byte is accounted for: the exact length, the checksum and every
 * number in its range. Numbers are compared as unsigned, before anything becomes an int: on an
 * 8088 a count of 65535 would turn into -1 and slip under any limit.
 */
#define MAXCOOK      999999999L
#define MAXOWN       999
#define MAXPINS      12
#define NSHOP        5
#define PIN          4          /* the rolling pin is the fifth shop item */
#define SAVE_LEN     20
#define OLD_LEN      12
#define OLD_MAXCOOK  999999L    /* what the first Cookie allows */
#define SAVE_READ    (SAVE_LEN + 1)     /* read one byte more: it shows that a file is too long */

typedef struct {
    int version;                /* 1 or 2 */
    long bank;
    int owned[NSHOP];
} SAVED;

static unsigned short checksum(const unsigned char *b, int n)
{
    unsigned short s = 0x436bu;
    int i;

    for (i = 0; i < n; i++)
        s = (unsigned short)((s << 1) ^ b[i] ^ (s >> 15));
    return s;
}

static void put16(unsigned char *b, unsigned short v)
{
    b[0] = (unsigned char)v;
    b[1] = (unsigned char)(v >> 8);
}

static unsigned short get16(const unsigned char *b)
{
    return (unsigned short)(b[0] | ((unsigned short)b[1] << 8));
}

static unsigned long get32(const unsigned char *b)
{
    return (unsigned long)get16(b) | ((unsigned long)get16(b + 2) << 16);
}

static void saveEncode(const SAVED *s, unsigned char *b)
{
    int i;

    b[0] = 'T';
    b[1] = 'C';
    b[2] = 'C';
    b[3] = 2;
    put16(b + 4, (unsigned short)((unsigned long)s->bank & 0xFFFFUL));
    put16(b + 6, (unsigned short)((unsigned long)s->bank >> 16));
    for (i = 0; i < NSHOP; i++)
        put16(b + 8 + 2 * i, (unsigned short)s->owned[i]);
    put16(b + 18, checksum(b, 18));
}

/* n is how many bytes were read, up to SAVE_READ. Returns 1 for a good record. s changes only
 * then. */
static int saveDecode(const unsigned char *b, int n, SAVED *s)
{
    SAVED r;
    int i;

    if (n < 4 || b[0] != 'T' || b[1] != 'C' || b[2] != 'C')
        return 0;
    r.version = b[3];
    for (i = 0; i < NSHOP; i++)
        r.owned[i] = 0;
    if (r.version == 1 && n == OLD_LEN) {
        if (checksum(b, 10) != get16(b + 10) || get32(b + 4) > (unsigned long)OLD_MAXCOOK ||
            get16(b + 8) > (unsigned short)MAXOWN)
            return 0;
        r.owned[0] = (int)get16(b + 8);         /* each old cookie per second is a helper */
    } else if (r.version == 2 && n == SAVE_LEN) {
        if (checksum(b, 18) != get16(b + 18) || get32(b + 4) > (unsigned long)MAXCOOK)
            return 0;
        for (i = 0; i < NSHOP; i++) {
            if (get16(b + 8 + 2 * i) > (unsigned short)(i == PIN ? MAXPINS : MAXOWN))
                return 0;
            r.owned[i] = (int)get16(b + 8 + 2 * i);
        }
    } else {
        return 0;
    }
    r.bank = (long)get32(b + 4);
    *s = r;
    return 1;
}
