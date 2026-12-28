/*
 * MACHINE.H - name the computer from its BIOS ROM.
 *
 * It only reads ROM bytes: no ports, no interrupts, nothing written. What each test rests on:
 *
 *   Tandy 1000 family  FFFF:000E = FFh and FC00:0000 = 21h (Tandy 1000 SL technical reference)
 *   Olivetti PC1       FFFF:000D = 44h and FFFF:000E = FEh (seasip.info, Prodest PC1)
 *   Amstrad            "Amstrad" in the copyright line at FC00:0003 (PC1512 technical manual, section 2)
 *   IBM                "COPR. IBM" at FE00:0008, where IBM's own ROMs keep it; many clones say
 *                      "NOT COPR. IBM", so the place matters
 *   Anything else      the model byte at FFFF:000E
 *
 * The Tandy 1000 models share one signature, so EX, HX and SX all read "Tandy 1000 family".
 * ROM(o) reads the byte at F000:o. TEST.C replaces it with made-up ROM pictures.
 */

#define NAMELEN 20                      /* longest name with its final zero */
#define DATELEN 9                       /* "MM/DD/YY" with its final zero   */

/* Does the ROM hold this upper-case text at o, in either case? */
static int romhas(unsigned o, char *text)
{
    int c;

    for (; *text; ++text, ++o) {
        c = ROM(o);
        if (c >= 'a' && c <= 'z')
            c -= 'a' - 'A';
        if (c != *text)
            return 0;
    }
    return 1;
}

/* Name the machine. The answer is always a short static string. */
static char *machine(void)
{
    unsigned o;
    int model = ROM(0xFFFEU);

    if (model == 0xFF && ROM(0xC000U) == 0x21)
        return "Tandy 1000 family";
    if (model == 0xFD)
        return "IBM PCjr";
    if (model == 0xFE && ROM(0xFFFDU) == 0x44)
        return "Olivetti PC1";
    for (o = 0xC003U; o < 0xC040U; ++o)
        if (romhas(o, "AMSTRAD"))
            return "Amstrad PC";
    if (romhas(0xE008U, "COPR. IBM"))
        return model == 0xFF ? "IBM PC" : model == 0xFE || model == 0xFB ? "IBM PC/XT" : "IBM computer";
    if (model == 0xFF)
        return "PC compatible";
    if (model == 0xFE || model == 0xFB)
        return "XT compatible";
    if (model == 0xFC)
        return "AT compatible";
    return "Not recognized";
}

/* Copy the ROM date, or return 0 when the ROM has none in the usual place. */
static int romdate(char *date)
{
    int i, c;

    for (i = 0; i < 8; ++i) {
        c = ROM(0xFFF5U + i);
        if (i == 2 || i == 5 ? c != '/' && c != '-' : c < '0' || c > '9')
            return 0;
        date[i] = (char)c;
    }
    date[8] = 0;
    return 1;
}
