/*
 * COOKIE: a small cookie clicker for Windows 3.0 on a Tandy 1000 EX.
 *
 * How it stays fast: the cookie, the golden cookie, the big digits and the shop
 * pictures are prepared once in two picture sheets, and each change is one
 * BitBlt. A click moves only the lower twelve rows of the cookie and the
 * digits that changed. A one-second tick draws nothing when there is no
 * income. A shop row is redrawn only when it is bought or becomes affordable.
 * The first paint fills each area once: the window has no background brush,
 * so Windows never erases it under our pictures. The one-bit sheet is made
 * straight from the resource bits, with no copy through a memory picture.
 * The bakery rests while the window is inactive or minimized.
 *
 * Text uses only the system font. Bold is two draws one pixel apart. Every
 * text sits in a box with one blank row above and below it, so nothing clips.
 *
 * Color: 16-color screens get a navy panel; two- and four-color screens get
 * a black panel and one-bit pictures. Pictures are one-bit, so the same
 * sheet works in every mode.
 */
#define WINVER 0x0300
#include <windows.h>
#include <stdlib.h>
#include <memory.h>
#include "COOKIE.H"
#include "PICS.H"

#define MAXCOOK      999999999L
#define MAXOWN       999
#define MAXPINS      12
#define NSHOP        5
#define NGEN         4          /* shop items that make cookies per second */
#define PIN          4          /* the rolling pin is the fifth shop item */
#define COOK_H       60
#define PRESS_TOP    48         /* rows from here down change when pressed */
#define GOLD_H       24
#define DIGIT_H      14
#define ICON_W       16
#define ICON_H       14
#define ROW_BIG      28         /* 320 and 640 rows: a name line, then a price line */
#define ROW_SMALL    14         /* 160 rows: one line with blank rows above and below */
#define GOLD_LIFE    8          /* seconds a golden cookie stays on screen */
#define GOLD_FIRST   60         /* earliest next golden cookie, in play seconds */
#define GOLD_SPREAD  91         /* plus 0 to 90 more: 60 to 150 seconds */
#define FRENZY_TICKS 20
#define FRENZY_MULT  7L
#define NMILE        7
#define TIMER_ID     1
#define SAVE_LEN     20         /* version 2 record */
#define OLD_LEN      12         /* version 1 record, still readable */
#define IDM_NEW      101
#define IDM_SAVE     102
#define IDM_LOAD     103
#define IDM_EXIT     104
#define IDM_ABOUT    105

/* Text colors. Each kind sets the text and background color once. */
#define INK_PLAIN    0          /* black on white */
#define INK_PANEL    1          /* white on the dark panel, or a black price plate */
#define INK_RATE     2          /* yellow (white in black and white) on the panel */
#define INK_YPLATE   3          /* black on a yellow price plate (16 colors) */
#define INK_GRAY     4          /* gray on white, for shop rows not yet affordable */

/* Mode 0, 1 or 2 means a 160, 320 or 640 pixel screen. */
static const int digitW[3] = {6, 11, 22};
static const int commaW[3] = {3, 5, 10};
static const int cookieW[3] = {36, 72, 144};
static const int goldW[3] = {14, 28, 56};

static const char *itemName[NSHOP] = {"Helper", "Oven", "Bakery", "Factory", "Rolling pin"};
static const char *itemShort[NSHOP] = {"Helper", "Oven", "Bakery", "Factory", "Roller"};
static const long itemBase[NSHOP] = {15L, 100L, 600L, 3500L, 250L};
static const long itemRate[NGEN] = {1L, 5L, 25L, 120L};

/* Short messages: the 160 screen has room for about twenty-four letters. */
static const long mileValue[NMILE] = {
    100L, 1000L, 10000L, 100000L, 1000000L, 10000000L, 100000000L};
static const char *mileText[NMILE] = {
    "100 cookies! Nice start.",
    "1,000 cookies!",
    "10,000 cookies!",
    "100,000 cookies!",
    "1,000,000 cookies!",
    "10,000,000 cookies!",
    "100,000,000 cookies!"};

static HINSTANCE hInst;
static HWND hWnd;
static int mode, variant;
static int clientW, ready, inPaint, shownStatusW, saveDamaged;
static int textH, priceW, nameW, ownMaxW, cookieCX, lineTop;
static COLORREF panelRGB, accentRGB;
static HBRUSH brPanel;
static HBITMAP bmPics4, bmPics1;
static HDC dcPics4, dcPics1;
static HDC srcCook, srcGold, srcIcon;     /* picture sheets for this variant */
static int iconX[NSHOP], iconY[NSHOP], dotX, dotY;
static RECT rPanel, rCount, rRate, rCookie, rHint, rGold, rStatus;
static RECT rRow[NSHOP];
static char rowLabel[NSHOP][16];

static long bank, lifetime, savedLifetime, rate, price[NSHOP];
static int owned[NSHOP];
static long ticks, nextGold, shownRate;
static int rowH, paused, minimized, active, pressState, frenzy, goldUp, goldLeft;
static int nextMile, ink, afford[NSHOP], shownLen;
static char shown[16];
static char ownText[NSHOP][8], priceText[NSHOP][16];
static char status[64];
static char savepath[144];

/* ---- numbers and money -------------------------------------------------- */

static void fmtNum(long v, char *s, int commas)
{
    char b[16];
    int n = 0, i = 0, j;

    do {
        b[n++] = (char)('0' + (int)(v % 10L));
        v /= 10L;
    } while (v);
    for (j = n - 1; j >= 0; j--) {
        s[i++] = b[j];
        if (commas && j > 0 && j % 3 == 0)
            s[i++] = ',';
    }
    s[i] = 0;
}

/* The 160 pixel screen is too narrow for full prices, so it uses K and M. */
static void fmtShort(long v, char *s)
{
    if (v < 10000L)
        fmtNum(v, s, 0);
    else if (v < 100000L)
        wsprintf(s, "%ld.%ldK", v / 1000L, (v / 100L) % 10L);
    else if (v < 1000000L)
        wsprintf(s, "%ldK", v / 1000L);
    else if (v < 10000000L)
        wsprintf(s, "%ld.%ldM", v / 1000000L, (v / 100000L) % 10L);
    else
        wsprintf(s, "%ldM", v / 1000000L);
}

/* Prices up to 999,999 keep their commas; bigger ones switch to M so the column stays narrow. */
static void fmtPrice(long v, char *s)
{
    if (v < 1000000L)
        fmtNum(v, s, 1);
    else if (v < 10000000L)
        wsprintf(s, "%ld.%ldM", v / 1000000L, (v / 100000L) % 10L);
    else
        wsprintf(s, "%ldM", v / 1000000L);
}

/* Add to the bank and the lifetime total, never past the limit. */
static void gain(long n)
{
    if (n <= 0L)
        return;
    if (bank > MAXCOOK - n)
        bank = MAXCOOK;
    else
        bank += n;
    if (lifetime > MAXCOOK - n)
        lifetime = MAXCOOK;
    else
        lifetime += n;
}

static long clickGain(void)
{
    long v = 1L << owned[PIN];

    if (frenzy)
        v *= FRENZY_MULT;
    return v;
}

/* Prices grow from the owned counts, so saves never store them. */
static void recompute(void)
{
    int i, k;
    long p;

    rate = 0L;
    for (i = 0; i < NSHOP; i++) {
        p = itemBase[i];
        for (k = 0; k < owned[i]; k++) {
            if (i == PIN)
                p = (p > MAXCOOK / 4L) ? MAXCOOK : p * 4L;
            else
                p = p + p / 8L;
            if (p > MAXCOOK)
                p = MAXCOOK;
        }
        price[i] = p;
        if (i < NGEN)
            rate += (long)owned[i] * itemRate[i];
    }
}

static int totalOwned(void)
{
    int i, n = 0;

    for (i = 0; i < NSHOP; i++)
        n += owned[i];
    return n;
}

static void priceString(int i, char *s)
{
    if (mode == 0)
        fmtShort(price[i], s);
    else
        fmtPrice(price[i], s);
}

/* ---- drawing helpers ---------------------------------------------------- */

/* Every DC we draw on starts with the system font and transparent text. */
static void useSystemFont(HDC dc)
{
    SelectObject(dc, GetStockObject(SYSTEM_FONT));
    SetBkMode(dc, TRANSPARENT);
}

static HDC beginDraw(void)
{
    HDC dc;

    ink = -1;                   /* a fresh DC has default colors; force the first setInk */
    dc = GetDC(hWnd);
    useSystemFont(dc);
    return dc;
}

static void endDraw(HDC dc)
{
    ReleaseDC(hWnd, dc);
}

/* Set the text and background colors for one kind of drawing. */
static void setInk(HDC dc, int kind)
{
    COLORREF t = RGB(0, 0, 0), b = RGB(255, 255, 255);

    if (kind == ink)
        return;
    ink = kind;
    if (kind == INK_PANEL) {
        t = RGB(255, 255, 255);
        b = panelRGB;
    } else if (kind == INK_RATE) {
        t = accentRGB;
        b = panelRGB;
    } else if (kind == INK_YPLATE) {
        b = RGB(255, 255, 0);
    } else if (kind == INK_GRAY) {
        t = RGB(128, 128, 128);
    }
    SetTextColor(dc, t);
    SetBkColor(dc, b);
}

static int textW(HDC dc, const char *s)
{
    return LOWORD(GetTextExtent(dc, s, lstrlen(s)));
}

/* Text at x, y. An opaque rectangle clears its background first, so a changed
 * text never leaves its old letters behind. Bold is the same text drawn again
 * one pixel to the right. */
static void putText(HDC dc, int x, int y, RECT *opaque, const char *s, int bold)
{
    int n = lstrlen(s);

    ExtTextOut(dc, x, y, opaque ? ETO_OPAQUE : 0, opaque, s, n, NULL);
    if (bold)
        ExtTextOut(dc, x + 1, y, 0, NULL, s, n, NULL);
}

/* The status line is cleared only as wide as the text that was there, except
 * on the first paint, where the whole line is painted once. */
static void drawStatus(HDC dc)
{
    RECT rs = rStatus;
    int w = textW(dc, status) + 8;

    setInk(dc, INK_PLAIN);
    if (inPaint)
        w = rStatus.right - rStatus.left;
    else if (w < shownStatusW)
        w = shownStatusW;
    rs.right = rs.left + w;
    putText(dc, rs.left + 4, rs.top + 2, &rs, status, 0);
    shownStatusW = textW(dc, status) + 8;
}

static void say(HDC dc, const char *s)
{
    lstrcpy(status, s);
    if (ready && !minimized)
        drawStatus(dc);
}

static void checkMilestone(HDC dc)
{
    int hit = -1;

    while (nextMile < NMILE && bank >= mileValue[nextMile])
        hit = nextMile++;
    if (hit >= 0)
        say(dc, mileText[hit]);
}

/* ---- the big digits ------------------------------------------------------ */

/* One character of the count or an owned number: a digit, or the comma at its place. */
static void blitChar(HDC dc, int x, char ch)
{
    int dw = digitW[mode], sx, w;

    if (ch == ',') {
        sx = 10 * dw;
        w = commaW[mode];
    } else {
        sx = (ch - '0') * dw;
        w = dw;
    }
    BitBlt(dc, x, rCount.top, w, DIGIT_H, dcPics1, digitSX[mode] + sx, digitSY[mode],
           SRCCOPY);
}

/* Blit only the characters that have changed. A new digit count centres the
 * whole number again, so the count area is cleared first, except on a paint,
 * where the panel is already dark. */
static void drawCount(HDC dc, int all)
{
    char s[16];
    int n, i, x, w = 0;

    fmtNum(bank, s, 1);
    n = lstrlen(s);
    for (i = 0; i < n; i++)
        w += (s[i] == ',') ? commaW[mode] : digitW[mode];
    setInk(dc, INK_PANEL);
    if (all || n != shownLen) {
        if (!inPaint)
            FillRect(dc, &rCount, brPanel);
        shownLen = n;
        all = 1;
    }
    x = cookieCX - w / 2;
    for (i = 0; i < n; i++) {
        if (all || s[i] != shown[i])
            blitChar(dc, x, s[i]);
        shown[i] = s[i];
        x += (s[i] == ',') ? commaW[mode] : digitW[mode];
    }
}

/* Owned counts on the big screens: digits drawn right to left, ending at xRight. */
static void blitOwned(HDC dc, int xRight, int top, const char *s)
{
    int dw = digitW[mode], i, n = lstrlen(s), x = xRight - n * dw;

    setInk(dc, INK_PLAIN);
    for (i = 0; i < n; i++) {
        BitBlt(dc, x, top, dw, DIGIT_H, dcPics1,
               digitSX[mode] + (s[i] - '0') * dw, digitSY[mode], SRCCOPY);
        x += dw;
    }
}

/* "N per second" under the count, centred on the cookie. */
static void drawRate(HDC dc)
{
    char s[32];

    if (rate == shownRate && !inPaint)
        return;
    shownRate = rate;
    fmtNum(rate, s, 1);
    lstrcat(s, " per second");
    setInk(dc, INK_RATE);
    putText(dc, cookieCX - textW(dc, s) / 2, rRate.top, inPaint ? NULL : &rRate, s, 0);
}

/* ---- cookie and golden cookie -------------------------------------------- */

/* The pressed picture holds only the lower rows that change, so a press is one small blit. */
static void drawPressRows(HDC dc)
{
    setInk(dc, INK_PLAIN);
    BitBlt(dc, rCookie.left, rCookie.top + PRESS_TOP, cookieW[mode],
           COOK_H - PRESS_TOP, srcCook, pressSX[variant], pressSY[variant], SRCCOPY);
}

static void drawCookie(HDC dc, int full)
{
    setInk(dc, INK_PLAIN);
    if (full) {
        BitBlt(dc, rCookie.left, rCookie.top, cookieW[mode], COOK_H, srcCook,
               cookSX[variant], cookSY[variant], SRCCOPY);
        if (pressState)
            drawPressRows(dc);
    } else if (pressState) {
        drawPressRows(dc);
    } else {
        BitBlt(dc, rCookie.left, rCookie.top + PRESS_TOP, cookieW[mode],
               COOK_H - PRESS_TOP, srcCook, cookSX[variant], cookSY[variant] + PRESS_TOP,
               SRCCOPY);
    }
}

static void drawGold(HDC dc, int show)
{
    if (show) {
        setInk(dc, INK_PLAIN);
        BitBlt(dc, rGold.left, rGold.top, goldW[mode], GOLD_H, srcGold,
               goldSX[variant], goldSY[variant], SRCCOPY);
    } else if (!inPaint) {
        FillRect(dc, &rGold, brPanel);
    }
}

static void drawHint(HDC dc)
{
    setInk(dc, INK_PANEL);
    putText(dc, cookieCX - textW(dc, "Click or Space") / 2, rHint.top, NULL,
            "Click or Space", 0);
}

static int inRect(RECT *r, int x, int y)
{
    return x >= r->left && x < r->right && y >= r->top && y < r->bottom;
}

/* The cookie is round in every mode: test against an ellipse, in whole arithmetic. */
static int inCookie(int x, int y)
{
    long rx = cookieW[mode] / 2, ry = COOK_H / 2;
    long dx = (long)x - (rCookie.left + cookieW[mode] / 2);
    long dy = (long)y - (rCookie.top + COOK_H / 2);

    return dx * dx * ry * ry + dy * dy * rx * rx <= rx * rx * ry * ry;
}

static int rowAt(int x, int y)
{
    int i;

    for (i = 0; i < NSHOP; i++)
        if (inRect(&rRow[i], x, y))
            return i;
    return -1;
}

static void checkAfford(HDC dc);

static void pressDown(int how)
{
    HDC dc;

    if (pressState || paused)
        return;
    pressState = how;
    dc = beginDraw();
    drawCookie(dc, 0);
    gain(clickGain());
    drawCount(dc, 0);
    checkAfford(dc);
    checkMilestone(dc);
    endDraw(dc);
}

static void pressUp(void)
{
    HDC dc;

    if (!pressState)
        return;
    if (pressState == 1)
        ReleaseCapture();
    pressState = 0;
    if (minimized || !ready)
        return;
    dc = beginDraw();
    drawCookie(dc, 0);
    endDraw(dc);
}

static void claimGold(void)
{
    HDC dc;
    char s[64], n[16];
    long share;

    if (!goldUp || paused)
        return;
    goldUp = 0;
    dc = beginDraw();
    drawGold(dc, 0);
    share = bank / 10L;
    if (share > 0L && (rand() & 1)) {
        gain(share);
        fmtNum(share, n, 1);
        wsprintf(s, "Golden! +%s.", (LPSTR)n);
    } else {
        frenzy = FRENZY_TICKS;
        lstrcpy(s, "Frenzy: clicks x7!");
    }
    drawCount(dc, 0);
    checkMilestone(dc);
    say(dc, s);
    endDraw(dc);
}

/* ---- shop ---------------------------------------------------------------- */

/* One shop row on a 160 screen: label, owned count and price on one line. A row is
 * erased before it is redrawn, unless the whole panel is being painted. */
static void drawRow160(HDC dc, int i)
{
    RECT r = rRow[i], rp;
    int af = afford[i], top = r.top + 1, gray = !af && variant < 2;

    if (!inPaint)
        PatBlt(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, WHITENESS);
    rp.right = r.right - 2;
    rp.left = rp.right - priceW;
    rp.top = r.top;
    rp.bottom = r.bottom;
    setInk(dc, gray ? INK_GRAY : INK_PLAIN);
    putText(dc, r.left + 2, top, NULL, rowLabel[i], 0);
    setInk(dc, INK_PLAIN);
    putText(dc, rp.left - 6 - textW(dc, ownText[i]), top, NULL, ownText[i], 0);
    setInk(dc, af ? (variant < 2 ? INK_YPLATE : INK_PANEL) : (gray ? INK_GRAY : INK_PLAIN));
    putText(dc, rp.left + 3, top, &rp, priceText[i], af);
}

/* Shop rows on a 320 or 640 screen: the hotkey and picture are static; the name and
 * the price are two boxed lines; the owned count is in large figures. */
static void drawRowStatic(HDC dc, int i)
{
    RECT r = rRow[i];
    char key[2];

    key[0] = (char)('1' + i);
    key[1] = 0;
    setInk(dc, INK_PLAIN);
    putText(dc, r.left + 2, r.top + 1, NULL, key, 0);
    BitBlt(dc, r.left + 10, r.top + (ROW_BIG - ICON_H) / 2, ICON_W, ICON_H, srcIcon,
           iconX[i], iconY[i], SRCCOPY);
    BitBlt(dc, r.left + 30, r.top + textH + 5, 8, 8, srcIcon, dotX, dotY, SRCCOPY);
}

static void drawRowBig(HDC dc, int i)
{
    RECT r = rRow[i], rn, rp, ro;
    int af = afford[i], gray = !af && variant < 2;

    rn.left = r.left + 30;
    rn.right = rn.left + nameW;
    rn.top = r.top;
    rn.bottom = r.top + textH + 2;
    setInk(dc, gray ? INK_GRAY : INK_PLAIN);
    putText(dc, rn.left + 1, rn.top + 1, inPaint ? NULL : &rn, itemName[i], af);
    rp.left = r.left + 40;
    rp.right = rp.left + priceW;
    rp.top = rn.bottom;
    rp.bottom = rp.top + textH + 2;
    setInk(dc, af ? (variant < 2 ? INK_YPLATE : INK_PANEL) : (gray ? INK_GRAY : INK_PLAIN));
    putText(dc, rp.left + 3, rp.top + 1, &rp, priceText[i], af);
    ro.right = r.right - 4;
    ro.left = ro.right - ownMaxW;
    ro.top = r.top + (ROW_BIG - DIGIT_H) / 2;
    if (!inPaint)
        PatBlt(dc, ro.left, ro.top, ro.right - ro.left, DIGIT_H, WHITENESS);
    blitOwned(dc, ro.right, ro.top, ownText[i]);
}

/* Redraw one shop row from the current counts and prices. */
static void drawRow(HDC dc, int i)
{
    fmtNum(owned[i], ownText[i], 0);
    priceString(i, priceText[i]);
    if (mode == 0)
        drawRow160(dc, i);
    else
        drawRowBig(dc, i);
}

/* Redraw only the rows whose affordability has changed. */
static void checkAfford(HDC dc)
{
    int i, a;

    for (i = 0; i < NSHOP; i++) {
        a = bank >= price[i];
        if (a != afford[i]) {
            afford[i] = a;
            drawRow(dc, i);
        }
    }
}

static void buy(int i)
{
    HDC dc;
    char s[64], n[16];

    if (i < 0 || i >= NSHOP || paused)
        return;
    dc = beginDraw();
    if (owned[i] >= (i == PIN ? MAXPINS : MAXOWN)) {
        say(dc, "Maxed out.");
    } else if (bank < price[i]) {
        fmtNum(price[i] - bank, n, 1);
        wsprintf(s, "Need %s more.", (LPSTR)n);
        say(dc, s);
    } else {
        bank -= price[i];
        owned[i]++;
        recompute();
        afford[i] = -1;         /* forces this row to be redrawn */
        checkAfford(dc);
        drawRate(dc);
        drawCount(dc, 0);
        wsprintf(s, "Bought %s (%d).", (LPSTR)itemName[i], owned[i]);
        say(dc, s);
    }
    endDraw(dc);
}

/* ---- the one-second tick ------------------------------------------------- */

static void setGoldNext(void)
{
    nextGold = ticks + GOLD_FIRST + (long)(rand() % GOLD_SPREAD);
}

static void onTick(void)
{
    HDC dc;

    if (paused)
        return;
    ticks++;
    if (!(rate > 0L || goldUp || frenzy || ticks >= nextGold))
        return;
    dc = beginDraw();
    if (frenzy && --frenzy == 0)
        say(dc, "Frenzy over.");
    if (goldUp && --goldLeft <= 0) {
        goldUp = 0;
        drawGold(dc, 0);
    }
    if (!goldUp && ticks >= nextGold) {
        goldUp = 1;
        goldLeft = GOLD_LIFE;
        drawGold(dc, 1);
        setGoldNext();
    }
    if (rate > 0L) {
        gain(rate);
        drawCount(dc, 0);
        checkAfford(dc);
        checkMilestone(dc);
    }
    endDraw(dc);
}

/* Pause while the window is inactive or minimized; carry on when it is back. */
static void applyPause(void)
{
    HDC dc;
    int want = !active || minimized;

    if (paused == want)
        return;
    paused = want;
    if (paused)
        pressUp();
    if (!ready || minimized)
        return;
    dc = beginDraw();
    say(dc, paused ? "Paused: click to go on." : "Back to baking.");
    endDraw(dc);
}

/* ---- saving and loading -------------------------------------------------- */

static unsigned checksum(const unsigned char *b, int n)
{
    unsigned s = 0x436bu;
    int i;

    for (i = 0; i < n; i++)
        s = (s << 1) ^ b[i] ^ (s >> 15);
    return s;
}

static void put16(unsigned char *b, unsigned v)
{
    b[0] = (unsigned char)v;
    b[1] = (unsigned char)(v >> 8);
}

static void put32(unsigned char *b, long v)
{
    int i;

    for (i = 0; i < 4; i++) {
        b[i] = (unsigned char)(v & 255L);
        v >>= 8;
    }
}

static unsigned get16(const unsigned char *b)
{
    return (unsigned)b[0] | ((unsigned)b[1] << 8);
}

static long get32(const unsigned char *b)
{
    return (long)b[0] | ((long)b[1] << 8) | ((long)b[2] << 16) | ((long)b[3] << 24);
}

/* Version 2: "TCC" 2, bank, five owned counts (the last is the rolling pins), checksum. */
static int writeSave(void)
{
    unsigned char b[SAVE_LEN];
    HFILE f;
    int i, ok;

    b[0] = 'T';
    b[1] = 'C';
    b[2] = 'C';
    b[3] = 2;
    put32(b + 4, bank);
    for (i = 0; i < NSHOP; i++)
        put16(b + 8 + 2 * i, (unsigned)owned[i]);
    put16(b + 18, checksum(b, 18));
    f = _lcreat(savepath, 0);
    if (f == HFILE_ERROR)
        return 0;
    ok = _lwrite(f, (LPSTR)b, SAVE_LEN) == SAVE_LEN;
    if (_lclose(f) != 0)
        ok = 0;
    return ok;
}

static int fileExists(void)
{
    HFILE f = _lopen(savepath, OF_READ);

    if (f == HFILE_ERROR)
        return 0;
    _lclose(f);
    return 1;
}

static void applySave(long v, int *o)
{
    int i;

    bank = v;
    for (i = 0; i < NSHOP; i++) {
        owned[i] = o[i];
        afford[i] = -1;
    }
    recompute();
    nextMile = 0;
    while (nextMile < NMILE && bank >= mileValue[nextMile])
        nextMile++;
    frenzy = 0;
    goldUp = 0;
    setGoldNext();
    shownRate = -1;
    shownLen = -1;
}

/* Returns 0 for a good load, 1 when there is no file, 2 when the file is damaged.
 * Nothing in the game changes unless the whole record checks out. */
static int readSave(void)
{
    unsigned char b[SAVE_LEN];
    HFILE f;
    int n, i, o[NSHOP];
    long v;

    f = _lopen(savepath, OF_READ);
    if (f == HFILE_ERROR)
        return 1;
    n = _lread(f, (LPSTR)b, SAVE_LEN);
    _lclose(f);
    if (n < OLD_LEN)
        return 2;
    v = get32(b + 4);
    if (n == OLD_LEN && b[0] == 'T' && b[1] == 'C' && b[2] == 'C' && b[3] == 1) {
        if (checksum(b, 10) != get16(b + 10) || v < 0L || v > MAXCOOK || get16(b + 8) > MAXOWN)
            return 2;
        for (i = 0; i < NSHOP; i++)
            o[i] = 0;
        o[0] = (int)get16(b + 8);       /* old cps become that many helpers */
    } else if (n == SAVE_LEN && b[0] == 'T' && b[1] == 'C' && b[2] == 'C' && b[3] == 2) {
        if (checksum(b, 18) != get16(b + 18) || v < 0L || v > MAXCOOK)
            return 2;
        for (i = 0; i < NSHOP; i++) {
            o[i] = (int)get16(b + 8 + 2 * i);
            if (o[i] > (i == PIN ? MAXPINS : MAXOWN))
                return 2;
        }
    } else {
        return 2;
    }
    applySave(v, o);
    return 0;
}

static void loadIni(void)
{
    char buf[16];
    long v = 0L;
    int i;

    GetPrivateProfileString("Cookie", "Lifetime", "0", buf, sizeof(buf), "COOKIE.INI");
    for (i = 0; buf[i] >= '0' && buf[i] <= '9' && v <= MAXCOOK / 10L; i++)
        v = v * 10L + (buf[i] - '0');
    lifetime = savedLifetime = v;
}

/* Written only when the lifetime total has changed. */
static void saveIni(void)
{
    char buf[16];

    if (lifetime == savedLifetime)
        return;
    fmtNum(lifetime, buf, 0);
    if (WritePrivateProfileString("Cookie", "Lifetime", buf, "COOKIE.INI"))
        savedLifetime = lifetime;
}

static void saveGame(void)
{
    HDC dc = beginDraw();

    if (writeSave()) {
        saveDamaged = 0;
        saveIni();
        say(dc, "Saved to COOKIE.SAV.");
    } else {
        say(dc, "Save failed. Try again.");
    }
    endDraw(dc);
}

static void loadGame(void)
{
    HDC dc;
    int r = readSave();

    if (r == 0) {
        lstrcpy(status, "Game loaded.");
        InvalidateRect(hWnd, NULL, FALSE);
        return;
    }
    dc = beginDraw();
    say(dc, r == 1 ? "No saved game yet." : "COOKIE.SAV is damaged.");
    endDraw(dc);
}

static void newGame(void)
{
    int i;

    bank = 0L;
    for (i = 0; i < NSHOP; i++) {
        owned[i] = 0;
        afford[i] = -1;
    }
    recompute();
    nextMile = 0;
    frenzy = 0;
    goldUp = 0;
    setGoldNext();
    saveIni();
    lstrcpy(status, "New game. Bake away!");
    InvalidateRect(hWnd, NULL, FALSE);
}

static void askNew(void)
{
    if ((bank > 0L || totalOwned() > 0) &&
        MessageBox(hWnd, "Start a new game? Your cookies and shop will be lost.",
                   "New game", MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;
    newGame();
}

/* Save quietly when a good save file exists; ask before replacing a damaged one;
 * otherwise ask once. */
static int canQuit(void)
{
    int r;

    if (fileExists() && saveDamaged) {
        if (MessageBox(hWnd, "COOKIE.SAV is damaged. Replace it with this game?",
                       "Cookie", MB_YESNO | MB_ICONQUESTION) == IDYES)
            writeSave();
    } else if (fileExists()) {
        if (!writeSave() && MessageBox(hWnd,
                "Could not update COOKIE.SAV. Quit without saving?", "Cookie",
                MB_YESNO | MB_ICONQUESTION) != IDYES)
            return 0;
    } else {
        r = MessageBox(hWnd, "Save your cookies before you quit?", "Cookie",
                       MB_YESNOCANCEL | MB_ICONQUESTION);
        if (r == IDCANCEL)
            return 0;
        if (r == IDYES && !writeSave() && MessageBox(hWnd,
                "Save failed. Quit without saving?", "Cookie",
                MB_YESNO | MB_ICONQUESTION) != IDYES)
            return 0;
    }
    saveIni();
    return 1;
}

/* A second start loads COOKIE.SAV by itself. A damaged file is left alone and the
 * game starts from nothing. */
static void autoLoad(void)
{
    int r;

    if (!fileExists())
        return;
    r = readSave();
    if (r == 0) {
        lstrcpy(status, "Saved game loaded.");
    } else if (r == 2) {
        saveDamaged = 1;
        lstrcpy(status, "COOKIE.SAV is damaged.");
    }
}

/* ---- sprites, text metrics and layout ------------------------------------ */

/* The one-bit sheet is copied straight from the resource into a monochrome bitmap.
 * A resource DIB stores rows bottom up and padded to four bytes; a monochrome
 * bitmap wants rows top down and padded to two bytes. Its palette is black, then
 * white, so a set bit is white: the same as a 1 in a monochrome bitmap. */
static HBITMAP loadMonoSheet(void)
{
    HRSRC res;
    HGLOBAL mem, buf;
    unsigned char FAR *src;
    unsigned char FAR *dst;
    int y, sRow, dRow, hdr;
    HBITMAP bm = NULL;

    res = FindResource(hInst, MAKEINTRESOURCE(BM_PICS1), RT_BITMAP);
    if (!res)
        return NULL;
    mem = LoadResource(hInst, res);
    if (!mem)
        return NULL;
    src = (unsigned char FAR *)LockResource(mem);
    if (src) {
        hdr = (int)src[0] | ((int)src[1] << 8);     /* biSize, 40 */
        sRow = ((PICS1_W + 31) / 32) * 4;
        dRow = ((PICS1_W + 15) / 16) * 2;
        src += hdr + 8;                              /* skip the two palette entries */
        buf = GlobalAlloc(GMEM_MOVEABLE, (DWORD)dRow * PICS1_H);
        if (buf) {
            dst = (unsigned char FAR *)GlobalLock(buf);
            if (dst) {
                for (y = 0; y < PICS1_H; y++)
                    _fmemcpy(dst + (long)y * dRow, src + (long)(PICS1_H - 1 - y) * sRow, dRow);
                bm = CreateBitmap(PICS1_W, PICS1_H, 1, 1, dst);
                GlobalUnlock(buf);
            }
            GlobalFree(buf);
        }
    }
    UnlockResource(mem);
    FreeResource(mem);
    return bm;
}

static int setupSprites(void)
{
    HDC screen;
    int sw = GetSystemMetrics(SM_CXSCREEN), colors, i;

    mode = sw <= 200 ? 0 : sw <= 480 ? 1 : 2;
    screen = GetDC(hWnd);
    colors = GetDeviceCaps(screen, NUMCOLORS);
    variant = mode == 0 ? 0 : mode == 2 ? 3 : colors <= 4 ? 2 : 1;
    panelRGB = variant < 2 ? RGB(0, 0, 128) : RGB(0, 0, 0);
    accentRGB = variant < 2 ? RGB(255, 255, 0) : RGB(255, 255, 255);
    dcPics4 = dcPics1 = NULL;
    bmPics4 = bmPics1 = NULL;
    bmPics4 = LoadBitmap(hInst, MAKEINTRESOURCE(BM_PICS4));
    bmPics1 = loadMonoSheet();
    dcPics4 = CreateCompatibleDC(screen);
    dcPics1 = CreateCompatibleDC(screen);
    ReleaseDC(hWnd, screen);
    if (!bmPics4 || !bmPics1 || !dcPics4 || !dcPics1)
        return 0;
    SelectObject(dcPics4, bmPics4);
    SelectObject(dcPics1, bmPics1);
    srcCook = variant < 2 ? dcPics4 : dcPics1;
    srcGold = srcCook;
    srcIcon = srcCook;
    for (i = 0; i < NSHOP; i++) {
        iconX[i] = variant < 2 ? iconCX[i] : iconMX[i];
        iconY[i] = variant < 2 ? iconCY[i] : iconMY[i];
    }
    dotX = variant < 2 ? DOT_CX : DOT_MX;
    dotY = variant < 2 ? DOT_CY : DOT_MY;
    brPanel = CreateSolidBrush(panelRGB);
    return brPanel != NULL;
}

static void freeSprites(void)
{
    if (dcPics4)
        DeleteDC(dcPics4);
    if (dcPics1)
        DeleteDC(dcPics1);
    if (bmPics4)
        DeleteObject(bmPics4);
    if (bmPics1)
        DeleteObject(bmPics1);
    if (brPanel)
        DeleteObject(brPanel);
    dcPics4 = dcPics1 = NULL;
    bmPics4 = bmPics1 = NULL;
    brPanel = NULL;
    srcCook = srcGold = srcIcon = NULL;
}

/* Text sizes come from the system font. Bold text is one pixel wider. */
static void measure(HDC dc)
{
    TEXTMETRIC tm;
    int i, w;

    useSystemFont(dc);
    GetTextMetrics(dc, &tm);
    textH = tm.tmHeight;
    priceW = mode == 0 ? textW(dc, "999.9M") : textW(dc, "999,999");
    priceW += 7;
    nameW = 0;
    for (i = 0; i < NSHOP; i++) {
        w = textW(dc, itemName[i]) + 2;
        if (w > nameW)
            nameW = w;
    }
    ownMaxW = mode == 0 ? textW(dc, "999") : 3 * digitW[mode];
    for (i = 0; i < NSHOP; i++)
        wsprintf(rowLabel[i], "%d %s", i + 1, (LPSTR)(mode == 0 ? itemShort[i] : itemName[i]));
}

static void setRect(RECT *r, int x, int y, int w, int h)
{
    r->left = x;
    r->top = y;
    r->right = x + w;
    r->bottom = y + h;
}

/* Put everything in place for a client area of cx by cy. A 320 or 640 screen has a
 * dark left panel (count, rate, big cookie, golden spot) and the shop at right.
 * A 160 screen has the dark panel across the top and the shop below it. */
static void layout(int cx, int cy)
{
    int m = mode, fw = 9 * digitW[m] + 2 * commaW[m], cw = cookieW[m], gw = goldW[m];
    int i, x0, x1, top, leftW;

    clientW = cx;
    /* The 160 screen is the tightest: its status line is one row shorter. */
    lineTop = cy - textH - (m == 0 ? 4 : 7);
    setRect(&rStatus, 0, lineTop + 1, cx, cy - lineTop - 1);
    if (m == 0) {
        cookieCX = cx / 2;
        setRect(&rCount, cookieCX - fw / 2, 2, fw, DIGIT_H);
        setRect(&rRate, 0, rCount.bottom + 1, cx, textH);
        setRect(&rCookie, cookieCX - cw / 2, rRate.bottom + 1, cw, COOK_H);
        setRect(&rGold, rCookie.right + 2, rCookie.top + 6, gw, GOLD_H);
        setRect(&rPanel, 0, 0, cx, rCookie.bottom + 2);
        setRect(&rHint, 0, 0, 0, 0);
        x0 = 2;
        x1 = cx - 2;
        top = rPanel.bottom + 1;
        rowH = ROW_SMALL;
    } else {
        leftW = m == 1 ? 136 : 272;
        cookieCX = m == 1 ? 58 : 128;
        setRect(&rCount, cookieCX - fw / 2, 8, fw, DIGIT_H);
        setRect(&rRate, 0, rCount.bottom + 4, leftW, textH);
        setRect(&rCookie, cookieCX - cw / 2, 46, cw, COOK_H);
        setRect(&rGold, rCookie.right + 4, rCookie.top + 8, gw, GOLD_H);
        setRect(&rHint, 0, rCookie.bottom + 6, leftW, textH);
        setRect(&rPanel, 0, 0, leftW, lineTop);
        x0 = leftW + 8;
        x1 = cx - 6;
        top = 6;
        rowH = ROW_BIG;
    }
    for (i = 0; i < NSHOP; i++)
        setRect(&rRow[i], x0, top + i * rowH, x1 - x0, rowH);
}

/* ---- painting ------------------------------------------------------------ */

/* Each area is painted once: the panel, the white shop side, then the things on them. */
static void paintAll(HDC dc)
{
    int i;

    ink = -1;
    inPaint = 1;
    shownLen = -1;
    shownRate = -1;
    FillRect(dc, &rPanel, brPanel);
    if (mode == 0)
        PatBlt(dc, 0, rPanel.bottom, clientW, lineTop - rPanel.bottom, WHITENESS);
    else
        PatBlt(dc, rPanel.right, 0, clientW - rPanel.right, lineTop, WHITENESS);
    drawCookie(dc, 1);
    drawCount(dc, 1);
    drawRate(dc);
    if (mode != 0)
        drawHint(dc);
    for (i = 0; i < NSHOP; i++) {
        afford[i] = bank >= price[i];
        if (mode != 0)
            drawRowStatic(dc, i);
        drawRow(dc, i);
    }
    drawGold(dc, goldUp);
    setInk(dc, INK_PLAIN);
    PatBlt(dc, 0, lineTop, clientW, 1, BLACKNESS);
    drawStatus(dc);
    inPaint = 0;
}

/* ---- keys, mouse and the window ------------------------------------------ */

static void onKey(WPARAM wp, LPARAM lp)
{
    if (wp == VK_SPACE) {
        if (!(lp & 0x40000000L))        /* ignore auto-repeat while held */
            pressDown(2);
    } else if (wp >= '1' && wp <= '5') {
        buy((int)(wp - '1'));
    } else if (wp == 'G' || wp == 'g') {
        claimGold();
    } else if (wp == VK_ESCAPE) {
        PostMessage(hWnd, WM_CLOSE, 0, 0L);
    }
}

static void showAbout(void)
{
    char num[16], text[120];

    fmtNum(lifetime, num, 1);
    wsprintf(text, "Cookie 1.0\n\nA small cookie clicker.\n\n"
             "Space or click: bake\n1-5: buy from the shop\nG: golden cookie\n"
             "Esc: quit\n\nLifetime cookies: %s", (LPSTR)num);
    MessageBox(hWnd, text, "About Cookie", MB_OK | MB_ICONINFORMATION);
}

static void onCommand(WPARAM wp)
{
    switch (wp) {
    case IDM_NEW:
        askNew();
        break;
    case IDM_SAVE:
        saveGame();
        break;
    case IDM_LOAD:
        loadGame();
        break;
    case IDM_EXIT:
        PostMessage(hWnd, WM_CLOSE, 0, 0L);
        break;
    case IDM_ABOUT:
        showAbout();
        break;
    }
}

LONG FAR PASCAL WndProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    HDC dc;
    PAINTSTRUCT ps;
    int x, y;

    switch (m) {
    case WM_CREATE:
        hWnd = w;
        if (!setupSprites()) {
            freeSprites();
            MessageBox(w, "Not enough memory for the pictures. Close some programs "
                       "and start Cookie again.", "Cookie", MB_OK | MB_ICONEXCLAMATION);
            return -1L;
        }
        dc = beginDraw();
        measure(dc);
        endDraw(dc);
        loadIni();
        active = 1;
        lstrcpy(status, "Click the cookie!");
        srand((unsigned)GetTickCount());
        recompute();
        setGoldNext();
        autoLoad();
        if (!SetTimer(w, TIMER_ID, 1000, NULL))
            lstrcpy(status, "No timer: no income.");
        return 0L;
    case WM_ERASEBKGND:
        return 1L;
    case WM_SIZE:
        minimized = (wp == SIZEICONIC);
        if (!minimized && LOWORD(lp) > 0 && HIWORD(lp) > 0) {
            layout((int)LOWORD(lp), (int)HIWORD(lp));
            ready = 1;
            InvalidateRect(w, NULL, FALSE);
        }
        applyPause();
        return 0L;
    case WM_ACTIVATE:
        active = LOWORD(wp) != WA_INACTIVE;
        applyPause();
        return 0L;
    case WM_PAINT:
        dc = BeginPaint(w, &ps);
        useSystemFont(dc);
        paintAll(dc);
        EndPaint(w, &ps);
        return 0L;
    case WM_LBUTTONDOWN:
        x = (int)LOWORD(lp);
        y = (int)HIWORD(lp);
        if (inCookie(x, y)) {
            pressDown(1);
            if (pressState == 1)            /* not while Space is held */
                SetCapture(w);
        } else if (goldUp && inRect(&rGold, x, y)) {
            claimGold();
        } else {
            buy(rowAt(x, y));
        }
        return 0L;
    case WM_LBUTTONUP:
        if (pressState == 1)
            pressUp();
        return 0L;
    case WM_KEYDOWN:
        onKey(wp, lp);
        return 0L;
    case WM_KEYUP:
        if (wp == VK_SPACE && pressState == 2)
            pressUp();
        return 0L;
    case WM_TIMER:
        if (wp == TIMER_ID)
            onTick();
        return 0L;
    case WM_COMMAND:
        onCommand(wp);
        return 0L;
    case WM_CLOSE:
        if (canQuit())
            DestroyWindow(w);
        return 0L;
    case WM_DESTROY:
        KillTimer(w, TIMER_ID);
        freeSprites();
        PostQuitMessage(0);
        return 0L;
    }
    return DefWindowProc(w, m, wp, lp);
}

int PASCAL WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{
    WNDCLASS wc;
    HWND w;
    MSG msg;
    HMENU menu, game, help;
    int i, n;

    hInst = inst;
    GetModuleFileName(inst, savepath, sizeof(savepath));
    n = lstrlen(savepath);
    for (i = n - 1; i >= 0 && savepath[i] != '\\' && savepath[i] != ':'; i--)
        ;
    savepath[i + 1] = 0;
    lstrcat(savepath, "COOKIE.SAV");
    if (!prev) {
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = WndProc;
        wc.cbClsExtra = 0;
        wc.cbWndExtra = 0;
        wc.hInstance = inst;
        wc.hIcon = LoadIcon(inst, "COOKIE");
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;          /* we paint every pixel ourselves */
        wc.lpszMenuName = NULL;
        wc.lpszClassName = "CookieBench";
        if (!RegisterClass(&wc))
            return 1;
    }
    menu = CreateMenu();
    game = CreatePopupMenu();
    help = CreatePopupMenu();
    AppendMenu(game, MF_STRING, IDM_NEW, "&New");
    AppendMenu(game, MF_STRING, IDM_SAVE, "&Save");
    AppendMenu(game, MF_STRING, IDM_LOAD, "&Load");
    AppendMenu(game, MF_SEPARATOR, 0, NULL);
    AppendMenu(game, MF_STRING, IDM_EXIT, "E&xit");
    AppendMenu(help, MF_STRING, IDM_ABOUT, "&About");
    AppendMenu(menu, MF_POPUP, (UINT)game, "&Game");
    AppendMenu(menu, MF_POPUP, (UINT)help, "&Help");
    /* Created at the screen size and shown maximized by the one ShowWindow: the
     * window is laid out and painted once, at its final size. */
    w = CreateWindow("CookieBench", "Cookie", WS_OVERLAPPEDWINDOW, 0, 0,
                     GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
                     NULL, menu, inst, NULL);
    if (!w)
        return 2;
    ShowWindow(w, SW_SHOWMAXIMIZED);
    UpdateWindow(w);
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return msg.wParam;
}
