/* Host test for MACHINE.H: made-up ROM pictures, one for each rule and each near miss. */
#include <stdio.h>
#include <string.h>

static unsigned char rom[65536];
#define ROM(o) (rom[(unsigned short)(o)])
#include "MACHINE.H"
#define ABOUT_FAR
#include "RUNTIME.H"
#undef ABOUT_FAR

static int bad;

static void begin(int model)
{
    memset(rom, 0xFF, sizeof(rom));
    rom[0xFFFE] = (unsigned char)model;
}

static void put(unsigned o, char *text)
{
    memcpy(rom + o, text, strlen(text));
}

static void want(char *name, char *date)
{
    char got[DATELEN], *m = machine();
    int has = romdate(got);

    if (strcmp(m, name) || strlen(m) >= NAMELEN || has != (date != 0) || (date && strcmp(got, date))) {
        printf("FAIL wanted %s / %s, got %s / %s\n", name, date ? date : "-", m, has ? got : "-");
        bad = 1;
    }
}

static void runtimeCases(void)
{
    const char *foreign[] = { 0, "", "W16=EL", "W16=ELKSx", "XW16=ELKS",
                              "w16=elks", "PATH=C:\0W16=ELKS\0\0" };
    unsigned i;
    for (i = 0; i < sizeof(foreign)/sizeof(foreign[0]); ++i)
        if (w16Runtime(foreign[i])) {
            puts("FAIL foreign runtime marker");
            bad = 1;
        }
    if (!w16Runtime("W16=ELKS\0\0") || !w16Runtime("W16=ELKS\0OTHER=1\0\0")) {
        puts("FAIL W16 marker");
        bad = 1;
    }
}

int main(void)
{
    runtimeCases();
    begin(0xFF); rom[0xC000] = 0x21; put(0xFFF5, "05/19/86");
    want("Tandy 1000 family", "05/19/86");
    begin(0xFD); put(0xFFF5, "06/01/83");
    want("IBM PCjr", "06/01/83");
    begin(0xFD); rom[0xC000] = 0x21;            /* a PCjr is not a Tandy */
    want("IBM PCjr", 0);
    begin(0xFE); rom[0xFFFD] = 0x44;
    want("Olivetti PC1", 0);
    begin(0xFF); put(0xC003, "(C) Copyright 1986 Amstrad Consumer Electronics plc");
    want("Amstrad PC", 0);
    begin(0xFE); put(0xC003, "(C) Copyright 1987 AMSTRAD plc"); put(0xFFF5, "18/02/88");
    want("Amstrad PC", "18/02/88");
    begin(0xFF); put(0xC800, "Amstrad");         /* a passing mention elsewhere is not enough */
    want("PC compatible", 0);
    begin(0xFF); put(0xE000, "1501476 COPR. IBM 1981"); put(0xFFF5, "10/27/82");
    want("IBM PC", "10/27/82");
    begin(0xFE); put(0xE000, "1501512 COPR. IBM 1982");
    want("IBM PC/XT", 0);
    begin(0xFB); put(0xE000, "62X0851 COPR. IBM 1986");
    want("IBM PC/XT", 0);
    begin(0xFE); put(0xE000, "NOT COPR. IBM 1984");
    want("XT compatible", 0);
    begin(0xFC); put(0xFFF5, "1/2/1990");
    want("AT compatible", 0);
    begin(0x9A);
    want("Not recognized", 0);
    puts(bad ? "FAIL" : "PASS 13 ROM pictures and 9 runtime marker cases");
    return bad;
}
