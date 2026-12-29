/*
 * About This XT: a Windows 3.0 window with four pages (System, Display, Memory and
 * Speed) that says what machine, screen and memory this copy of Windows runs on.
 *
 * It reports only what Windows says (GetVersion, GetWinFlags, GetDeviceCaps,
 * GetFreeSpace, GetNumTasks, GetTickCount, and the display driver line of
 * SYSTEM.INI) plus BIOS ROM bytes in genuine Windows real mode. The W16
 * DOS environment marker identifies ELKS; skip ROM/CPU probes there.
 *
 * Staying fast: there are no child windows. A page change invalidates the two
 * tabs and the page area, and the page area is filled once. Text is drawn opaque
 * in a fixed box, so changing text needs no separate erase. Pictures load only
 * while their page is open. Timers run only while their page is on screen and the
 * window is active.
 */
#define WINVER 0x0300
#include <windows.h>

#define NPAGES       4
#define NTESTS       4
#define BODY_Y       17         /* black line under the tabs; the active tab opens it */
#define TAB_TOP      4          /* top of an inactive tab; the active tab is 2 px taller */
#define CT           23         /* first content row, in design units */
#define BASEW        220        /* client width of a 320-wide screen */
#define BASEH        140        /* client height of a 200-line screen */
#define ROWH         12         /* one text row */
#define PICH         52         /* height of the portrait in every mode */
#define PORTW        56         /* portrait width in 320 mode; 640 doubles it */
#define PORTW_N      28         /* portrait width in 160 mode */
#define RINGH        20         /* height of the round test */
#define RINGW        24         /* round test width in 320 mode */
#define RINGW_N      12         /* round test width in 160 mode */
#define BOXH         44         /* height of the speed work box */
#define SWH          14         /* height of a color swatch */
#define SWH_N        20         /* height of a color swatch in 160 mode */
#define SWGAP        2          /* space between swatches */
#define TIMER_MEM    1
#define TIMER_RUN    2
#define MEM_MS       2000
#define RUN_MS       50         /* gap between speed tests, so messages get through */
#define TEST_MS      1000UL     /* each speed test runs about one second */
#define BIG_H        -18        /* height of the large memory number */
#define MAXBUF       48
#define KEY_NONE     -1
#define ALIGN_LEFT   0
#define ALIGN_RIGHT  1
#define ALIGN_CENTER 2

enum { P_SYS, P_DISP, P_MEM, P_SPEED };

static char *tabname[NPAGES] = { "System", "Display", "Memory", "Speed" };
static char *tabshort[NPAGES] = { "Sys", "Disp", "Mem", "Speed" };
static char *tabshown[NPAGES];
static int tabkey[NPAGES] = { 0, 0, 0, 1 };     /* S, D, M and the p in Speed */
static int tabwlong[NPAGES], tabwshort[NPAGES];
static char *testname[NTESTS] = { "Text", "Fill", "Copy", "Scroll" };
static COLORREF vga[16] = {
    RGB(0, 0, 0), RGB(0, 0, 128), RGB(0, 128, 0), RGB(0, 128, 128),
    RGB(128, 0, 0), RGB(128, 0, 128), RGB(128, 128, 0), RGB(192, 192, 192),
    RGB(128, 128, 128), RGB(0, 0, 255), RGB(0, 255, 0), RGB(0, 255, 255),
    RGB(255, 0, 0), RGB(255, 0, 255), RGB(255, 255, 0), RGB(255, 255, 255)
};
#define C_BLACK RGB(0, 0, 0)
#define C_WHITE RGB(255, 255, 255)

/* The accent and the light gray are the nearest colors this driver has. */
static COLORREF accent = RGB(0, 0, 128);
static COLORREF grayc = RGB(192, 192, 192);

static HINSTANCE inst;
static HWND wnd;
static int page = P_SYS;
static int active = 1, iconic = 0;
static int gated = 0;                   /* 1 while WM_PAINT draws: skip what is not in the update */

/* Layout in device pixels. Positions for 320 and 640 modes are set in layout(). */
static int cw, ch;                      /* client size */
static int xs = 1, narrow = 0;          /* xs is 2 in 640 modes; narrow is the 160 mode */
static int cX, cR;                      /* content left and right edges */
static int portX, txtX, valX;           /* portrait, heading and table value columns */
static int numR, rowsW;                 /* speed: right edge of the numbers, width of the rows */
static int boxX, boxT, boxW;            /* speed work box */
static int legW;                        /* width of a legend swatch */
static int swW, swH, swG, ringW;        /* color swatch size and gap; round and sharp test width */
static int pw, rw;                      /* portrait and ring width on screen; their source widths */
static int picX, picW, ringX;           /* source columns of each picture in PORTS and RINGS */
static int pad;                         /* space either side of a tab label */
static int tabx[NPAGES], tabw[NPAGES];
static RECT tabr[NPAGES];
static RECT contentR, runr, refr;
static int refW;
static int tmH, tmAsc;                  /* system font height and ascent */

static HBRUSH brWhite, brBlack, brGray, brNavy, brLines, brHoriz;
static HBRUSH swb[16];
static HFONT fBig;
static HDC mem;
static HBITMAP bmPort, bmRing;
static COLORREF swatch[16];
static int nsw;
static int hres, vres, ncol, aspx, aspy;

/* Facts from Windows. */
static DWORD version, flags, freeb, largest;
static int ntasks;
static int haveLargest = 0;
static int lastKB = -1;
static char drvBuf[64];
static int underW16;
typedef int (FAR PASCAL *TEXTEXTRAPROC)(HDC, int);
typedef BOOL (FAR PASCAL *SCROLLDCPROC)(HDC, int, int,
                                      const RECT FAR *, const RECT FAR *, HRGN, RECT FAR *);
static TEXTEXTRAPROC textExtra;
static SCROLLDCPROC scrollCopy;
#define ABOUT_FAR FAR
#include "RUNTIME.H"
#undef ABOUT_FAR

/* Machine names come from BIOS ROM bytes (MACHINE.H). romseg is set once, and
   only in real mode, where F000h is the ROM segment. */
static WORD romseg;
#define ROM(o) (*((BYTE FAR *)MAKELONG((o), romseg)))
#include "MACHINE.H"
static char *machineName = "Not read";
static char dateBuf[DATELEN];
static int haveDate = 0;
static unsigned necOut;

/* Speed: this run, the run before it, and the last stored run for this mode. */
static long speedNow[NTESTS], speedPrev[NTESTS], speedStored[NTESTS];
static int running = 0, runIdx = 0;
static char statusTxt[32] = "Ready";

/* ---- small string helpers ---- */

static char *putnum(char *s, long v)
{
    char b[12];
    int n = 0;
    unsigned long u = v < 0 ? 0UL : (unsigned long)v;

    do {
        b[n++] = (char)('0' + (int)(u % 10UL));
        u /= 10UL;
    } while (u);
    while (n)
        *s++ = b[--n];
    *s = 0;
    return s;
}

/* The same number with a comma every three digits, as in 65,420. */
static char *putgroup(char *s, long v)
{
    char b[12];
    int n = 0, i;
    unsigned long u = v < 0 ? 0UL : (unsigned long)v;

    do {
        b[n++] = (char)('0' + (int)(u % 10UL));
        u /= 10UL;
    } while (u);
    for (i = n - 1; i >= 0; i--) {
        *s++ = b[i];
        if (i > 0 && i % 3 == 0)
            *s++ = ',';
    }
    *s = 0;
    return s;
}

static char *addstr(char *p, char *s)
{
    while (*s)
        *p++ = *s++;
    *p = 0;
    return p;
}

static int textw(HDC dc, char *s)
{
    return (int)LOWORD(GetTextExtent(dc, s, lstrlen(s)));
}

/* Split s over two lines when it is wider than width. The break is the space nearest the
   middle whose two halves both fit; if no space works, the first line takes what fits.
   Returns 1 or 2. */
static int wrap2(HDC dc, char *s, int width, char *l1, char *l2)
{
    int n = lstrlen(s), k, i, best = -1, bestd = 0, d;

    lstrcpy(l1, s);
    l2[0] = 0;
    if (textw(dc, s) <= width)
        return 1;
    for (k = 1; k < n; k++) {
        if (s[k] != ' ')
            continue;
        for (i = 0; i < k; i++)
            l1[i] = s[i];
        l1[k] = 0;
        if (textw(dc, l1) > width)
            break;
        if (textw(dc, s + k + 1) > width)
            continue;
        d = 2 * k > n ? 2 * k - n : n - 2 * k;
        if (best < 0 || d < bestd) {
            best = k;
            bestd = d;
        }
    }
    if (best >= 0) {
        for (i = 0; i < best; i++)
            l1[i] = s[i];
        l1[best] = 0;
        lstrcpy(l2, s + best + 1);
        return 2;
    }
    for (k = n - 1; k > 1; k--) {
        for (i = 0; i < k; i++)
            l1[i] = s[i];
        l1[k] = 0;
        if (textw(dc, l1) <= width)
            break;
    }
    lstrcpy(l2, s + k);
    return 2;
}

/* ---- drawing helpers ---- */

static void initdc(HDC dc)
{
    SelectObject(dc, GetStockObject(SYSTEM_FONT));
    SetTextColor(dc, C_BLACK);
    SetBkColor(dc, C_WHITE);
    SetBkMode(dc, OPAQUE);
}

/* Design rows are spread over the extra height of a 160-mode screen. */
static int Y(int v)
{
    return narrow ? v * ch / BASEH : v;
}

static void fillr(HDC dc, int l, int t, int r, int b, HBRUSH br)
{
    RECT rc;

    rc.left = l;
    rc.top = t;
    rc.right = r;
    rc.bottom = b;
    if (!gated || RectVisible(dc, &rc))
        FillRect(dc, &rc, br);
}

/* White that the page fill has already put down during a paint: skipped then, so a
   paint costs only what it changes. Outside a paint it is a plain fill. */
static void clearr(HDC dc, int l, int t, int r, int b)
{
    if (!gated)
        fillr(dc, l, t, r, b, brWhite);
}

/* A one-pixel black edge around [l, r) x [t, b): four thin fills, not one big one. */
static void edge(HDC dc, int l, int t, int r, int b)
{
    fillr(dc, l, t, r, t + 1, brBlack);
    fillr(dc, l, b - 1, r, b, brBlack);
    fillr(dc, l, t + 1, l + 1, b - 1, brBlack);
    fillr(dc, r - 1, t + 1, r, b - 1, brBlack);
}

/* A one-pixel line under letter k of s, where s is drawn at (x, t). */
static void underline(HDC dc, int x, int t, char *s, int k)
{
    char pre[MAXBUF], one[2];
    int i, x0;

    for (i = 0; i < k; i++)
        pre[i] = s[i];
    pre[k] = 0;
    one[0] = s[k];
    one[1] = 0;
    x0 = x + (k ? textw(dc, pre) : 0);
    fillr(dc, x0, t + tmAsc + 2, x0 + textw(dc, one) - 1, t + tmAsc + 3, brBlack);
}

static int alignx(HDC dc, int l, int r, char *s, int align)
{
    int tw = textw(dc, s);

    if (align == ALIGN_RIGHT)
        return r - tw;
    if (align == ALIGN_CENTER)
        return (l + r - tw) / 2;
    return l;
}

/* Opaque text in the fixed box [l, r) x [t, t + ROWH). Changing text needs no erase. */
static void put(HDC dc, int l, int t, int r, COLORREF col, char *s, int align, int ukey)
{
    RECT rc;
    int x;

    rc.left = l;
    rc.top = t;
    rc.right = r;
    rc.bottom = t + ROWH;
    if (gated && !RectVisible(dc, &rc))
        return;
    x = alignx(dc, l, r, s, align);
    SetTextColor(dc, col);
    if (gated) {
        SetBkMode(dc, TRANSPARENT);
        TextOut(dc, x, t, s, lstrlen(s));
        SetBkMode(dc, OPAQUE);
    } else {
        ExtTextOut(dc, x, t, ETO_OPAQUE, &rc, s, lstrlen(s), NULL);
    }
    SetTextColor(dc, C_BLACK);
    if (ukey != KEY_NONE)
        underline(dc, x, t, s, ukey);
}

/* A heading is the system font drawn twice, one pixel apart, in the accent color.
   It wraps to a second line if it is too wide. Returns the number of lines. */
static int heading(HDC dc, int l, int t, int r, char *s, int align)
{
    char l1[MAXBUF], l2[MAXBUF], *ln;
    int lines, i, x;

    if (textExtra)
        textExtra(dc, 1);
    lines = wrap2(dc, s, r - l, l1, l2);
    for (i = 0; i < lines; i++) {
        ln = i ? l2 : l1;
        put(dc, l, t + i * ROWH, r, accent, ln, align, KEY_NONE);
        x = alignx(dc, l, r, ln, align);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, accent);
        TextOut(dc, x + 1, t + i * ROWH, ln, lstrlen(ln));
        SetTextColor(dc, C_BLACK);
        SetBkMode(dc, OPAQUE);
    }
    if (textExtra)
        textExtra(dc, 0);
    return lines;
}

/* A flat button: a black edge, a white face and the label with its key underlined. */
static void button(HDC dc, RECT *r, char *label, int ukey)
{
    int tw = textw(dc, label), x, t;

    edge(dc, r->left, r->top, r->right, r->bottom);
    clearr(dc, r->left + 1, r->top + 1, r->right - 1, r->bottom - 1);
    x = r->left + (r->right - r->left - tw) / 2;
    t = r->top + (r->bottom - r->top - tmH) / 2;
    SetBkMode(dc, TRANSPARENT);
    TextOut(dc, x, t, label, lstrlen(label));
    SetBkMode(dc, OPAQUE);
    if (ukey != KEY_NONE)
        underline(dc, x, t, label, ukey);
}

static void swatchBox(HDC dc, int x, int y, int w, int h, HBRUSH br)
{
    fillr(dc, x, y, x + w, y + h, brBlack);
    fillr(dc, x + 1, y + 1, x + w - 1, y + h - 1, br);
}

/* Blit columns sx..sx+srcw of a picture, stretched to dstw columns; only when it is in the update. */
static void blit(HDC dc, HBITMAP bm, int sx, int x, int y, int srcw, int h, int dstw)
{
    RECT rc;
    HBITMAP old;

    if (!bm)
        return;
    rc.left = x;
    rc.top = y;
    rc.right = x + dstw;
    rc.bottom = y + h;
    if (gated && !RectVisible(dc, &rc))
        return;
    old = SelectObject(mem, bm);
    StretchBlt(dc, x, y, dstw, h, mem, sx, 0, srcw, h, SRCCOPY);
    SelectObject(mem, old);
}

/* Load the pictures only while the page that shows them is open. */
static void ensureArt(void)
{
    if (page == P_SYS) {
        if (!bmPort)
            bmPort = LoadBitmap(inst, "PORTS");
    } else if (bmPort) {
        DeleteObject(bmPort);
        bmPort = NULL;
    }
    if (page == P_DISP || page == P_SPEED) {
        if (!bmRing)
            bmRing = LoadBitmap(inst, "RINGS");
    } else if (bmRing) {
        DeleteObject(bmRing);
        bmRing = NULL;
    }
}

/* ---- window chrome: tabs, body line and frame ---- */

static void drawtab(HDC dc, int i)
{
    int act = i == page;
    int top = act ? TAB_TOP - 2 : TAB_TOP;
    int x0 = tabx[i], x1 = tabx[i] + tabw[i] - 1;
    int t = top + (BODY_Y - top - tmH) / 2 + 1;
    int tx = x0 + 1 + pad;

    if (gated && !RectVisible(dc, &tabr[i]))
        return;
    /* Background above the tab and at its cut corners, then the face: white for the
       active tab, light gray for the others. The active face covers the body line,
       so the page and the tab are one piece. */
    fillr(dc, x0, 0, x1 + 1, top + 1, brWhite);
    fillr(dc, x0 + 1, top + 1, x1, act ? BODY_Y + 1 : BODY_Y, act ? brWhite : brGray);
    if (act)
        fillr(dc, x0 + 1, top, x1, top + 2, brNavy);      /* two-pixel accent line */
    else
        fillr(dc, x0 + 1, top, x1, top + 1, brBlack);     /* top edge, corners cut */
    fillr(dc, x0, top + 1, x0 + 1, BODY_Y + 1, brBlack);  /* left edge down to the line */
    fillr(dc, x1, top + 1, x1 + 1, BODY_Y + 1, brBlack);  /* right edge */
    SetBkMode(dc, TRANSPARENT);
    TextOut(dc, tx, t, tabshown[i], lstrlen(tabshown[i]));
    SetBkMode(dc, OPAQUE);
    underline(dc, tx, t, tabshown[i], tabkey[i]);
}

static void chrome(HDC dc)
{
    int i, right = tabx[NPAGES - 1] + tabw[NPAGES - 1];

    fillr(dc, 0, BODY_Y, cw, BODY_Y + 1, brBlack);
    fillr(dc, 0, BODY_Y + 1, 1, ch, brBlack);
    fillr(dc, cw - 1, BODY_Y + 1, cw, ch, brBlack);
    fillr(dc, 0, ch - 1, cw, ch, brBlack);
    fillr(dc, 0, 0, tabx[0], BODY_Y, brWhite);
    fillr(dc, right, 0, cw, BODY_Y, brWhite);
    for (i = 0; i < NPAGES; i++)
        drawtab(dc, i);
}

static void pagefill(HDC dc)
{
    fillr(dc, contentR.left, contentR.top, contentR.right, contentR.bottom, brWhite);
}

/* ---- pages ---- */

/* AAD with base 10h: an Intel chip gives AL=11h, an NEC V20/V30 ignores the
   operand and gives AL=0Bh. Harmless: it only changes AX. */
static void necTest(void)
{
    _asm {
        mov ax, 0101h
        _emit 0D5h
        _emit 010h
        mov necOut, ax
    }
}

static char *cpuName(void)
{
    if (underW16)
        return "CPU not reported";
    if (flags & WF_CPU086) {
        necTest();
        return (necOut & 0xFF) == 0x0B ? "NEC V20 processor" : "8088/8086 processor";
    }
    if (flags & WF_CPU186) {
        necTest();
        return (necOut & 0xFF) == 0x0B ? "NEC V30 processor" : "80186/80188 processor";
    }
    if (flags & WF_CPU286)
        return "80286 processor";
    if (flags & WF_CPU386)
        return "80386 processor";
    if (flags & WF_CPU486)
        return "80486 processor";
    return "Processor not reported";
}

/* A line that wraps to a second row when it is too wide. Returns the rows used. */
static int para(HDC dc, int l, int t, int r, char *s, int align)
{
    char l1[sizeof(drvBuf)], l2[sizeof(drvBuf)];    /* s may be a driver's long name */
    int lines = wrap2(dc, s, r - l, l1, l2);

    put(dc, l, t, r, C_BLACK, l1, align, KEY_NONE);
    if (lines == 2)
        put(dc, l, t + ROWH, r, C_BLACK, l2, align, KEY_NONE);
    return lines;
}

static void tablerow(HDC dc, int y, char *label, char *value)
{
    int vx;

    if (narrow) {
        vx = cR - textw(dc, value) - 2;
        put(dc, cX, y, vx, C_BLACK, label, ALIGN_LEFT, KEY_NONE);
        put(dc, vx, y, cR, C_BLACK, value, ALIGN_RIGHT, KEY_NONE);
    } else {
        put(dc, cX, y, valX - 4, C_BLACK, label, ALIGN_LEFT, KEY_NONE);
        put(dc, valX, y, cR, C_BLACK, value, ALIGN_LEFT, KEY_NONE);
    }
}

static void drawsys(HDC dc)
{
    char b[MAXBUF], *p;
    int minor = HIBYTE(LOWORD(version));
    int y, lines, rows, ty, col0, align;

    /* Portrait at the left of the name in 320 and 640 modes; centered above it in 160 mode. */
    if (narrow) {
        blit(dc, bmPort, picX, (cw - pw) / 2, CT, picW, PICH, pw);
        y = CT + PICH + 4;
        lines = heading(dc, cX, y, cR, machineName, ALIGN_CENTER);
        y += lines * ROWH + 2;
        col0 = cX;
        align = ALIGN_CENTER;
    } else {
        blit(dc, bmPort, picX, portX, Y(CT), picW, PICH, pw);
        lines = heading(dc, txtX, Y(CT), cR, machineName, ALIGN_LEFT);
        y = Y(CT) + lines * ROWH + 2;
        col0 = txtX;
        align = ALIGN_LEFT;
    }
    y += ROWH * para(dc, col0, y, cR, cpuName(), align);
    p = addstr(b, "Windows ");
    p = putnum(p, LOBYTE(LOWORD(version)));
    p = addstr(p, ".");
    if (minor < 10)
        p = addstr(p, "0");
    p = putnum(p, minor);
    if (underW16)
        addstr(p, " API");
    put(dc, col0, y, cR, C_BLACK, b, align, KEY_NONE);
    y += ROWH;
    if (underW16)
        lstrcpy(b, "Compatibility mode");
    else if (flags & WF_ENHANCED)
        lstrcpy(b, "386 enhanced");
    else if (flags & WF_PMODE)
        lstrcpy(b, "Standard mode");
    else
        lstrcpy(b, "Real mode");
    put(dc, col0, y, cR, C_BLACK, b, align, KEY_NONE);

    /* The table sits at the foot of the page; a thin rule sets it off. */
    rows = haveDate ? 3 : 2;
    ty = ch - 6 - ROWH * rows;
    fillr(dc, cX, ty - 6, cR, ty - 5, brBlack);
    if (haveDate) {
        tablerow(dc, ty, "BIOS date", dateBuf);
        ty += ROWH;
    }
    tablerow(dc, ty, "Coprocessor", underW16 ? "Not reported" :
             (flags & WF_80x87) ? "Present" : "None");
    ty += ROWH;
    putnum(b, ntasks);
    tablerow(dc, ty, "Programs open", b);
}

/* Draw one pixel-thick test pair: vertical lines on the left half, horizontal on the right. */
static void drawsharp(HDC dc, int x, int y, int w, int h)
{
    int lw = (w - 3) / 2, rwid = w - 3 - lw;

    edge(dc, x, y, x + w, y + h);
    clearr(dc, x + 1, y + 1, x + w - 1, y + h - 1);
    SelectObject(dc, brLines);
    PatBlt(dc, x + 1, y + 1, lw, h - 2, PATCOPY);
    SelectObject(dc, brHoriz);
    PatBlt(dc, x + 2 + lw, y + 1, rwid, h - 2, PATCOPY);
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
}

/* True when t occurs inside s; written out so that near pointers do not clash with the library's. */
static int contains(char *s, char *t)
{
    int i, j, n = lstrlen(t);

    for (i = 0; s[i]; i++) {
        for (j = 0; j < n && s[i + j] == t[j]; j++)
            ;
        if (j == n)
            return 1;
    }
    return 0;
}

static void drawdisp(HDC dc)
{
    char b[MAXBUF], *p, sz[32];
    int i, x, y, ys, ye, yt, sx;

    /* Driver name, then resolution, colors and pixel shape. Each line may wrap. */
    y = Y(CT);
    y += ROWH * para(dc, cX, y, cR, drvBuf, ALIGN_LEFT);
    p = putnum(sz, hres);
    p = addstr(p, "x");
    putnum(p, vres);
    if (!contains(drvBuf, sz)) {
        p = putnum(b, hres);
        p = addstr(p, " x ");
        p = putnum(p, vres);
        p = addstr(p, ", ");
        if (ncol < 0) {
            addstr(p, "many colors");
        } else {
            p = putnum(p, ncol);
            addstr(p, " colors");
        }
        y += ROWH * para(dc, cX, y, cR, b, ALIGN_LEFT);
    }
    if (underW16)
        lstrcpy(b, "Pixel shape not reported");
    else if (aspy > aspx)
        lstrcpy(b, "Pixels are taller than wide");
    else if (aspx > aspy)
        lstrcpy(b, "Pixels are wider than tall");
    else
        lstrcpy(b, "Pixels are square");
    y += ROWH * para(dc, cX, y, cR, b, ALIGN_LEFT);

    /* Color swatches: 16 colors in two rows of eight, otherwise one row of the
       distinct colors the driver offers. */
    ys = y + 6;
    for (i = 0; i < nsw; i++) {
        x = cX + (i % 8) * (swW + swG);
        swatchBox(dc, x, ys + (i / 8) * (swH + swG), swW, swH, swb[i]);
    }
    ye = ys + (nsw > 8 ? 2 * swH + swG : swH);

    /* Round: a ring with a cross-hair. Sharp: one-pixel lines. Each has a label beside it. */
    yt = ye + (narrow ? 14 : 10);
    blit(dc, bmRing, ringX, cX, yt, rw, RINGH, ringW);
    put(dc, cX + ringW + 6, yt + 4, cR, C_BLACK, "Round", ALIGN_LEFT, KEY_NONE);
    sx = cX + (cR - cX) / 2;
    drawsharp(dc, sx, yt, ringW, RINGH);
    put(dc, sx + ringW + 6, yt + 4, cR, C_BLACK, "Sharp", ALIGN_LEFT, KEY_NONE);
}

/* Bar tick k is at k * 128 KB of the 640 KB scale. */
static int tickx(int k)
{
    return cX + 1 + (int)((long)(cR - cX - 2) * (k * 128L) / 640L);
}

/* The big free number and its bar. */
static int bigW = 0;                    /* width of the last big number drawn */

static void drawmemvalue(HDC dc)
{
    char b[MAXBUF], *p;
    RECT rc;
    HFONT old;
    int y = Y(CT + 12), bt = Y(CT + 42), k, fillw, inner = cR - cX - 2, nw, wide;

    p = putnum(b, lastKB);
    addstr(p, " KB");
    old = SelectObject(dc, fBig);
    nw = textw(dc, b);
    wide = nw > bigW ? nw : bigW;
    if (gated) {
        SetBkMode(dc, TRANSPARENT);
        TextOut(dc, cX, y, b, lstrlen(b));
        SetBkMode(dc, OPAQUE);
    } else {
        rc.left = cX;
        rc.top = y;
        rc.right = cX + wide + 4;
        rc.bottom = y + 22;
        ExtTextOut(dc, cX, y, ETO_OPAQUE, &rc, b, lstrlen(b), NULL);
    }
    bigW = nw;
    SelectObject(dc, old);
    fillw = (int)((long)lastKB * inner / 640L);
    if (fillw < 0)
        fillw = 0;
    if (fillw > inner)
        fillw = inner;
    edge(dc, cX, bt, cR, bt + 8);
    clearr(dc, cX + 1, bt + 1, cR - 1, bt + 7);
    fillr(dc, cX + 1, bt + 1, cX + 1 + fillw, bt + 7, brNavy);
    for (k = 1; k <= 4; k++)
        fillr(dc, tickx(k), bt - 5, tickx(k) + 1, bt - 1, brBlack);
}

static void drawmem(HDC dc)
{
    char b[MAXBUF], *p;
    int bt = Y(CT + 42);

    put(dc, cX, Y(CT), cR, accent, underW16 ? "Free conventional memory" : "Free memory", ALIGN_LEFT, KEY_NONE);
    drawmemvalue(dc);
    put(dc, cX, bt + 10, cX + 40, C_BLACK, "0", ALIGN_LEFT, KEY_NONE);
    put(dc, cR - 60, bt + 10, cR, C_BLACK, "640 KB", ALIGN_RIGHT, KEY_NONE);
    put(dc, cX, Y(CT + 68), cR, C_BLACK, underW16 ? "Largest Win16 block" : "Largest free block", ALIGN_LEFT, KEY_NONE);
    if (haveLargest) {
        p = putgroup(b, (long)(largest / 1024UL));
        addstr(p, " KB");
    } else {
        lstrcpy(b, "press Refresh");
    }
    put(dc, cX, Y(CT + 80), cR, C_BLACK, b, ALIGN_LEFT, KEY_NONE);
    button(dc, &refr, "Refresh", 0);
}

static long rate(DWORD ms, long n)
{
    if (ms < 1)
        ms = 1;
    return n * 1000L / (long)ms;
}

/* A missing optional ScrollDC is never counted as a drawing benchmark. */
static int speedTests(void)
{
    return scrollCopy ? NTESTS : NTESTS - 1;
}

static char *speedIni(void)
{
    return underW16 ? "W16ABOUT.INI" : "TABOUT.INI";
}

static void drawspeedrow(HDC dc, int i)
{
    int y = Y(CT + 34 + 19 * i);
    long nw = speedNow[i], pv = speedPrev[i];
    long mx = nw > pv ? nw : pv;
    int w = numR - cX;
    char b[24];

    putgroup(b, nw);
    put(dc, cX, y, numR - 44, C_BLACK, testname[i], ALIGN_LEFT, KEY_NONE);
    put(dc, numR - 44, y, numR, C_BLACK, i >= speedTests() ? "N/A" : nw ? b : "--", ALIGN_RIGHT, KEY_NONE);
    /* This run is the accent bar (4 px); the run before it is black (2 px) below. */
    clearr(dc, cX, y + 14, numR, y + 20);
    if (mx > 0) {
        if (nw > 0)
            fillr(dc, cX, y + 14, cX + (int)(nw * w / mx), y + 18, brNavy);
        if (pv > 0)
            fillr(dc, cX, y + 18, cX + (int)(pv * w / mx), y + 20, brBlack);
    }
}

static void drawlegend(HDC dc)
{
    int x = narrow ? numR + 4 : boxX;
    int y1 = Y(CT + 80), y2 = y1 + ROWH;

    fillr(dc, x, y1 + 2, x + legW, y1 + 6, brNavy);
    put(dc, x + legW + 3, y1, cR, C_BLACK, "now", ALIGN_LEFT, KEY_NONE);
    fillr(dc, x, y2 + 5, x + legW, y2 + 7, brBlack);
    put(dc, x + legW + 3, y2, cR, C_BLACK, "before", ALIGN_LEFT, KEY_NONE);
}

static void drawbox(HDC dc)
{
    edge(dc, boxX, boxT, cR, boxT + BOXH);
    clearr(dc, boxX + 1, boxT + 1, cR - 1, boxT + BOXH - 1);
}

static void drawrun(HDC dc)
{
    button(dc, &runr, running ? "Stop" : "Run", running ? 3 : 0);
}

static void drawspeed(HDC dc)
{
    int i;

    put(dc, cX, Y(CT), cR, C_BLACK, statusTxt, ALIGN_LEFT, KEY_NONE);
    put(dc, numR - 70, Y(CT + 24), numR, C_BLACK, "per second", ALIGN_RIGHT, KEY_NONE);
    for (i = 0; i < NTESTS; i++)
        drawspeedrow(dc, i);
    drawlegend(dc);
    drawbox(dc);
    drawrun(dc);
}

static void drawpage(HDC dc)
{
    if (page == P_SYS)
        drawsys(dc);
    else if (page == P_DISP)
        drawdisp(dc);
    else if (page == P_MEM)
        drawmem(dc);
    else
        drawspeed(dc);
}

/* ---- layout and paint ---- */

static void layout(void)
{
    RECT rc;
    int i, x, x0, total = 0, longok, tw;

    GetClientRect(wnd, &rc);
    cw = rc.right;
    ch = rc.bottom;
    narrow = hres == 160;
    xs = hres >= 640 ? 2 : 1;
    cX = narrow ? 8 : 10 * xs;
    cR = cw - cX;
    portX = cX;
    txtX = cX + 62 * xs;
    valX = cX + (narrow ? 76 : 112 * xs);
    pad = narrow ? 2 : (xs == 1 ? 3 : 6);
    rowsW = narrow ? 88 : 130 * xs;
    numR = cX + rowsW;
    boxW = narrow ? 30 : 52 * xs;
    boxX = cR - boxW;
    boxT = Y(CT + 12);
    legW = narrow ? 6 : 10 * xs;
    swW = narrow ? 15 : 23 * xs;
    swH = narrow ? SWH_N : SWH;
    swG = narrow ? 4 : SWGAP;
    rw = narrow ? RINGW_N : RINGW;
    ringW = narrow ? RINGW_N : RINGW * xs;
    pw = narrow ? PORTW_N : PORTW * xs;
    picX = narrow ? PORTW : 0;
    picW = narrow ? PORTW_N : PORTW;
    ringX = narrow ? RINGW : 0;

    /* Full labels when all four tabs fit in the window, short labels otherwise. The
       padding shrinks as far as needed to make the full labels fit. */
    x0 = narrow ? 2 : 4 * xs;
    longok = 0;
    for (pad = narrow ? 2 : (xs == 1 ? 3 : 6); pad >= 0 && !longok; pad--) {
        total = 0;
        for (i = 0; i < NPAGES; i++)
            total += tabwlong[i] + 2 * pad + 1;
        longok = x0 + total + 1 <= cw - x0;
    }
    pad++;
    if (!longok)
        pad = narrow ? 2 : (xs == 1 ? 3 : 6);
    x = x0;
    for (i = 0; i < NPAGES; i++) {
        tabshown[i] = longok ? tabname[i] : tabshort[i];
        tw = longok ? tabwlong[i] : tabwshort[i];
        tabw[i] = tw + 2 * pad + 2;
        tabx[i] = x;
        tabr[i].left = x;
        tabr[i].top = TAB_TOP - 2;
        tabr[i].right = x + tabw[i];
        tabr[i].bottom = BODY_Y + 1;
        x += tabw[i] - 1;               /* a tab shares its right edge with the next */
    }

    contentR.left = 1;
    contentR.top = BODY_Y + 1;
    contentR.right = cw - 1;
    contentR.bottom = ch - 1;
    runr.left = boxX;
    runr.top = Y(CT + 62);
    runr.right = cR;
    runr.bottom = runr.top + 14;
    refr.left = cX;
    refr.top = Y(CT + 95);
    refr.right = cX + refW;
    refr.bottom = refr.top + 14;
}

static void paintall(HDC dc)
{
    chrome(dc);
    pagefill(dc);
    ensureArt();
    drawpage(dc);
}

/* ---- memory and speed ---- */

static void sampleMemory(void)
{
    freeb = GetFreeSpace(0);
    lastKB = freeb / 1024UL > 32767UL ? 32767 : (int)(freeb / 1024UL);
}

static void memTick(HWND w)
{
    HDC dc;
    int before = lastKB;

    sampleMemory();
    if (lastKB == before)
        return;
    dc = GetDC(w);
    initdc(dc);
    drawmemvalue(dc);
    ReleaseDC(w, dc);
}

static void refreshMemory(HWND w)
{
    HDC dc;

    largest = GlobalCompact(0L);
    haveLargest = 1;
    sampleMemory();
    dc = GetDC(w);
    initdc(dc);
    drawmem(dc);
    ReleaseDC(w, dc);
}

/* Each test runs for about a second and counts whole operations. The work box is
   drawn so that the test is pleasant to watch. */
static long runtest(HDC dc, int which)
{
    DWORD t0, t;
    long n = 0;
    RECT in, c, upd;
    HBITMAP old = NULL;
    int iw, ih, cols, rows, k;

    if (which == 3 && !scrollCopy)
        return 0;
    in.left = boxX + 1;
    in.top = boxT + 1;
    in.right = cR - 1;
    in.bottom = boxT + BOXH - 1;
    iw = in.right - in.left;
    ih = in.bottom - in.top;
    cols = iw / 4 > 0 ? iw / 4 : 1;
    rows = ih / 4 > 0 ? ih / 4 : 1;
    FillRect(dc, &in, brWhite);
    if (which == 2 && bmRing)
        old = SelectObject(mem, bmRing);
    if (which == 3) {
        /* Bands of three rows for the scroll test. */
        for (k = 0; k < ih; k += 3) {
            c.left = in.left;
            c.right = in.right;
            c.top = in.top + k;
            c.bottom = c.top + 3 < in.bottom ? c.top + 3 : in.bottom;
            FillRect(dc, &c, ((k / 3) & 1) ? brNavy : brWhite);
        }
    }
    t0 = GetTickCount();
    do {
        if (which == 0) {
            c.left = in.left + 1;
            c.top = in.top + (int)(n % 3) * ROWH;
            c.right = in.right;
            c.bottom = c.top + ROWH;
            ExtTextOut(dc, c.left, c.top, ETO_OPAQUE | ETO_CLIPPED, &c, "Tandy", 5, NULL);
        } else if (which == 1) {
            c.left = in.left + (int)(n % cols) * 4;
            c.top = in.top + (int)((n / cols) % rows) * 4;
            c.right = c.left + 4;
            c.bottom = c.top + 4;
            FillRect(dc, &c, (n & 1) ? brNavy : brWhite);
        } else if (which == 2) {
            if (old)
                BitBlt(dc, in.left + (int)(n % (iw - rw)), in.top + (int)((n / 7) % (ih - RINGH)),
                       rw, RINGH, mem, ringX, 0, SRCCOPY);
        } else {
            scrollCopy(dc, 0, -1, &in, &in, NULL, &upd);
            FillRect(dc, &upd, ((n / 3) & 1) ? brNavy : brWhite);
        }
        n++;
        t = GetTickCount();
    } while (t - t0 < TEST_MS);
    if (old)
        SelectObject(mem, old);
    FillRect(dc, &in, brWhite);
    if (bmRing) {
        /* Leave the copy test's small picture in the box. */
        old = SelectObject(mem, bmRing);
        BitBlt(dc, in.left + (iw - rw) / 2, in.top + (ih - RINGH) / 2, rw, RINGH, mem, ringX, 0, SRCCOPY);
        SelectObject(mem, old);
    }
    return rate(t - t0, n);
}

static void sectionName(char *sec)
{
    char *p = putnum(sec, hres);

    p = addstr(p, "x");
    p = putnum(p, vres);
    p = addstr(p, "x");
    putnum(p, ncol);
}

static void storeRun(void)
{
    int i;
    char sec[16], val[12];

    sectionName(sec);
    for (i = 0; i < speedTests(); i++) {
        long v = speedNow[i];

        if (v > 32767L)
            v = 32767L;
        if (v != speedStored[i]) {
            putnum(val, v);
            WritePrivateProfileString(sec, testname[i], val, speedIni());
            speedStored[i] = v;
        }
    }
}

static void loadRun(void)
{
    int i;
    char sec[16];

    sectionName(sec);
    for (i = 0; i < NTESTS; i++) {
        speedStored[i] = i < speedTests() ?
            GetPrivateProfileInt(sec, testname[i], 0, speedIni()) : 0;
        speedPrev[i] = speedStored[i];
        speedNow[i] = 0;
    }
}

/* One sentence about this run against the last stored run: the average of the
   four ratios, in whole percent. */
static void compareRuns(char *out)
{
    long sum = 0, avg;
    int i, n = 0;
    char *p;

    for (i = 0; i < NTESTS; i++) {
        if (speedPrev[i] > 0 && speedNow[i] > 0) {
            sum += speedNow[i] * 100L / speedPrev[i] - 100L;
            n++;
        }
    }
    if (!n) {
        lstrcpy(out, "Done");
        return;
    }
    avg = sum / n;
    if (avg >= 1) {
        p = putnum(out, avg);
        addstr(p, "% faster");
    } else if (avg <= -1) {
        p = putnum(out, -avg);
        addstr(p, "% slower");
    } else {
        lstrcpy(out, "About the same");
    }
}

/* Redraw the status line and the run button, but only while the speed page is open. */
static void refreshSpeed(HWND w)
{
    HDC dc;

    if (page != P_SPEED)
        return;
    dc = GetDC(w);
    initdc(dc);
    put(dc, cX, Y(CT), cR, C_BLACK, statusTxt, ALIGN_LEFT, KEY_NONE);
    drawrun(dc);
    ReleaseDC(w, dc);
}

static void stopRun(HWND w, char *why)
{
    if (!running)
        return;
    KillTimer(w, TIMER_RUN);
    running = 0;
    lstrcpy(statusTxt, why);
    refreshSpeed(w);
}

static void startRun(HWND w)
{
    HDC dc;
    int i;

    if (running)
        return;
    for (i = 0; i < NTESTS; i++) {
        speedPrev[i] = speedStored[i];
        speedNow[i] = 0;
    }
    running = 1;
    runIdx = 0;
    lstrcpy(statusTxt, scrollCopy ? "Run 1 of 4" : "Run 1 of 3");
    dc = GetDC(w);
    initdc(dc);
    for (i = 0; i < NTESTS; i++)
        drawspeedrow(dc, i);
    put(dc, cX, Y(CT), cR, C_BLACK, statusTxt, ALIGN_LEFT, KEY_NONE);
    drawrun(dc);
    ReleaseDC(w, dc);
    SetTimer(w, TIMER_RUN, RUN_MS, NULL);
}

static void toggleRun(HWND w)
{
    if (running)
        stopRun(w, "Stopped");
    else
        startRun(w);
}

static void runStep(HWND w)
{
    HDC dc;
    char b[MAXBUF], *p;

    if (!running)
        return;
    dc = GetDC(w);
    initdc(dc);
    speedNow[runIdx] = runtest(dc, runIdx);
    drawspeedrow(dc, runIdx);
    runIdx++;
    if (runIdx >= speedTests()) {
        KillTimer(w, TIMER_RUN);
        running = 0;
        storeRun();
        compareRuns(statusTxt);
    } else {
        p = addstr(b, "Run ");
        p = putnum(p, runIdx + 1);
        p = addstr(p, " of ");
        putnum(p, speedTests());
        lstrcpy(statusTxt, b);
    }
    put(dc, cX, Y(CT), cR, C_BLACK, statusTxt, ALIGN_LEFT, KEY_NONE);
    drawrun(dc);
    ReleaseDC(w, dc);
}

/* ---- page switching ---- */

static void setActiveTimers(HWND w)
{
    KillTimer(w, TIMER_MEM);
    if (active && !iconic && page == P_MEM)
        SetTimer(w, TIMER_MEM, MEM_MS, NULL);
}

/* A page change repaints the two tabs and the page area, nothing else. */
static void setpage(HWND w, int p)
{
    int old = page;

    if (p == old)
        return;
    if (old == P_SPEED)
        stopRun(w, "Stopped");
    page = p;
    if (p == P_MEM)
        sampleMemory();
    setActiveTimers(w);
    InvalidateRect(w, &tabr[old], FALSE);
    InvalidateRect(w, &tabr[p], FALSE);
    InvalidateRect(w, &contentR, FALSE);
}

static void stepPage(HWND w, int dir)
{
    setpage(w, (page + dir + NPAGES) % NPAGES);
}

static int onkey(HWND w, WPARAM k)
{
    int back = GetKeyState(VK_SHIFT) < 0;

    if (k == VK_ESCAPE) {
        DestroyWindow(w);
        return 1;
    }
    if (k == VK_LEFT) {
        stepPage(w, -1);
        return 1;
    }
    if (k == VK_RIGHT) {
        stepPage(w, 1);
        return 1;
    }
    if (k == VK_TAB) {
        stepPage(w, back ? -1 : 1);
        return 1;
    }
    if (k == 'S') {
        setpage(w, P_SYS);
        return 1;
    }
    if (k == 'D') {
        setpage(w, P_DISP);
        return 1;
    }
    if (k == 'M') {
        setpage(w, P_MEM);
        return 1;
    }
    if (k == 'P') {
        if (page == P_SPEED && running)
            stopRun(w, "Stopped");
        else
            setpage(w, P_SPEED);
        return 1;
    }
    if (k == 'R' && page == P_MEM) {
        refreshMemory(w);
        return 1;
    }
    if (k == 'R' && page == P_SPEED) {
        toggleRun(w);
        return 1;
    }
    if (k == VK_RETURN && page == P_SPEED) {
        toggleRun(w);
        return 1;
    }
    return 0;
}

static void onclick(HWND w, int x, int y)
{
    POINT pt;
    int i;

    pt.x = x;
    pt.y = y;
    for (i = 0; i < NPAGES; i++) {
        if (PtInRect(&tabr[i], pt)) {
            setpage(w, i);
            return;
        }
    }
    if (page == P_SPEED && PtInRect(&runr, pt))
        toggleRun(w);
    else if (page == P_MEM && PtInRect(&refr, pt))
        refreshMemory(w);
}

/* ---- start and stop ---- */

static void readFacts(HDC dc)
{
    int i, k, seen;
    COLORREF c;

    underW16 = w16Runtime(GetDOSEnvironment());
    if (!underW16) {
        HMODULE gdi = GetModuleHandle("GDI");
        HMODULE user = GetModuleHandle("USER");
        /* These are existing Win3 services in already loaded modules.
           Resolve known ordinals, so W16 need not import unsupported APIs. */
        if (gdi)
            textExtra = (TEXTEXTRAPROC)GetProcAddress(gdi, MAKEINTRESOURCE(8));
        if (user)
            scrollCopy = (SCROLLDCPROC)GetProcAddress(user, MAKEINTRESOURCE(221));
    }
    version = GetVersion();
    accent = GetNearestColor(dc, RGB(0, 0, 128));
    grayc = GetNearestColor(dc, RGB(192, 192, 192));
    flags = GetWinFlags();
    if (underW16) {
        machineName = "W16 under ELKS";
    } else if (flags & WF_PMODE) {
        machineName = "PC compatible";      /* its ROM is out of reach here */
    } else {
        romseg = 0xF000U;
        machineName = machine();
        haveDate = romdate(dateBuf);
    }
    /* The driver's name is in [boot.description] of SYSTEM.INI, or else in [boot]. */
    if (underW16) {
        lstrcpy(drvBuf, "ELKS / Nano-X");
    } else {
        GetPrivateProfileString("boot.description", "display.drv", "", drvBuf,
                                sizeof(drvBuf), "SYSTEM.INI");
        if (!drvBuf[0])
            GetPrivateProfileString("boot", "display.drv", "", drvBuf, sizeof(drvBuf), "SYSTEM.INI");
        if (!drvBuf[0])
            lstrcpy(drvBuf, "Display driver not named");
    }
    ntasks = GetNumTasks();
    hres = GetDeviceCaps(dc, HORZRES);
    vres = GetDeviceCaps(dc, VERTRES);
    ncol = GetDeviceCaps(dc, NUMCOLORS);
    aspx = GetDeviceCaps(dc, ASPECTX);
    aspy = GetDeviceCaps(dc, ASPECTY);
    /* Swatches: all sixteen standard colors when the driver has 16 or more, otherwise
       the distinct colors it maps them to. */
    nsw = 0;
    for (i = 0; i < 16; i++) {
        c = GetNearestColor(dc, vga[i]);
        if (ncol >= 16 || ncol < 0) {
            swatch[nsw++] = c;
            continue;
        }
        seen = 0;
        for (k = 0; k < nsw; k++) {
            if (swatch[k] == c)
                seen = 1;
        }
        if (!seen)
            swatch[nsw++] = c;
    }
    sampleMemory();
}

static int makeTools(HWND w)
{
    HDC dc;
    int i, r;
    BYTE pat[16];
    HBITMAP pbm;
    TEXTMETRIC tm;

    dc = GetDC(w);
    readFacts(dc);
    mem = CreateCompatibleDC(dc);
    brWhite = (HBRUSH)GetStockObject(WHITE_BRUSH);
    brBlack = (HBRUSH)GetStockObject(BLACK_BRUSH);
    brGray = CreateSolidBrush(grayc);
    brNavy = CreateSolidBrush(accent);
    for (i = 0; i < nsw; i++)
        swb[i] = CreateSolidBrush(swatch[i]);
    /* Vertical lines: every other column in each 8-pixel row (rows padded to a word). */
    for (i = 0; i < 16; i++)
        pat[i] = (BYTE)((i & 1) ? 0x00 : 0xAA);
    pbm = CreateBitmap(8, 8, 1, 1, pat);
    brLines = CreatePatternBrush(pbm);
    DeleteObject(pbm);
    /* Horizontal lines: every other row. */
    for (i = 0; i < 16; i++)
        pat[i] = 0;
    for (r = 0; r < 8; r += 2)
        pat[2 * r] = 0xFF;
    pbm = CreateBitmap(8, 8, 1, 1, pat);
    brHoriz = CreatePatternBrush(pbm);
    DeleteObject(pbm);
    fBig = CreateFont(BIG_H, 0, 0, 0, 700, 0, 0, 0, 0, 0, 0, 0, 0, "Helv");
    SelectObject(dc, GetStockObject(SYSTEM_FONT));
    GetTextMetrics(dc, &tm);
    tmH = tm.tmHeight;
    tmAsc = tm.tmAscent;
    for (i = 0; i < NPAGES; i++) {
        tabwlong[i] = textw(dc, tabname[i]);
        tabwshort[i] = textw(dc, tabshort[i]);
    }
    refW = textw(dc, "Refresh") + 14;
    ReleaseDC(w, dc);
    return 1;
}

static void freeTools(void)
{
    int i;

    KillTimer(wnd, TIMER_MEM);
    KillTimer(wnd, TIMER_RUN);
    for (i = 0; i < 16; i++) {
        if (swb[i]) {
            DeleteObject(swb[i]);
            swb[i] = NULL;
        }
    }
    if (brLines)
        DeleteObject(brLines);
    if (brHoriz)
        DeleteObject(brHoriz);
    if (brNavy)
        DeleteObject(brNavy);
    if (brGray)
        DeleteObject(brGray);
    if (fBig)
        DeleteObject(fBig);
    if (bmPort)
        DeleteObject(bmPort);
    if (bmRing)
        DeleteObject(bmRing);
    if (mem)
        DeleteDC(mem);
    brLines = brHoriz = brNavy = brGray = NULL;
    fBig = NULL;
    bmPort = bmRing = NULL;
    mem = NULL;
}

#ifdef __WATCOMC__
LONG FAR PASCAL __export WndProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
#else
LONG FAR PASCAL WndProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
#endif
{
    HDC dc;
    PAINTSTRUCT ps;

    switch (m) {
    case WM_CREATE:
        wnd = w;
        if (!makeTools(w))
            return -1L;
        layout();
        loadRun();
        return 0L;
    case WM_SIZE:
        iconic = (wp == SIZEICONIC);
        if (!iconic) {
            layout();
            InvalidateRect(w, NULL, FALSE);
        }
        setActiveTimers(w);
        return 0L;
    case WM_ACTIVATE:
        active = (wp != WA_INACTIVE);
        if (!active)
            stopRun(w, "Stopped");
        setActiveTimers(w);
        return 0L;
    case WM_ERASEBKGND:
        return 1L;
    case WM_PAINT:
        dc = BeginPaint(w, &ps);
        initdc(dc);
        gated = 1;
        paintall(dc);
        gated = 0;
        EndPaint(w, &ps);
        return 0L;
    case WM_KEYDOWN:
        if (onkey(w, wp))
            return 0L;
        break;
    case WM_LBUTTONDOWN:
        onclick(w, (int)LOWORD(lp), (int)HIWORD(lp));
        return 0L;
    case WM_TIMER:
        if (wp == TIMER_MEM)
            memTick(w);
        else if (wp == TIMER_RUN)
            runStep(w);
        return 0L;
    case WM_DESTROY:
        freeTools();
        PostQuitMessage(0);
        return 0L;
    }
    return DefWindowProc(w, m, wp, lp);
}

int PASCAL WinMain(HINSTANCE hInst, HINSTANCE prev, LPSTR cmd, int show)
{
    WNDCLASS wc;
    HWND w;
    MSG msg;
    RECT want;
    int hr, sw, sh, ww, wh;
    DWORD style;

    inst = hInst;
    if (!prev) {
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = WndProc;
        wc.cbClsExtra = 0;
        wc.cbWndExtra = 0;
        wc.hInstance = hInst;
        wc.hIcon = LoadIcon(hInst, "TABOUT");
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszMenuName = NULL;
        wc.lpszClassName = "TandyAbout";
        if (!RegisterClass(&wc))
            return 1;
    }
    /* The window size follows the screen, so tall or wide logical screens work too. */
    hr = GetSystemMetrics(SM_CXSCREEN);
    if (hr == 160) {
        style = WS_OVERLAPPEDWINDOW;
        want.right = 156;
        want.bottom = 180;
    } else {
        style = WS_CAPTION | WS_SYSMENU;
        want.right = hr >= 640 ? 2 * BASEW : BASEW;
        want.bottom = BASEH;
    }
    want.left = 0;
    want.top = 0;
    AdjustWindowRect(&want, style, FALSE);
    ww = want.right - want.left;
    wh = want.bottom - want.top;
    sw = GetSystemMetrics(SM_CXSCREEN);
    sh = GetSystemMetrics(SM_CYSCREEN);
    w = CreateWindow("TandyAbout", "About This XT", style,
                     (sw - ww) / 2, (sh - wh) / 2, ww, wh,
                     NULL, NULL, hInst, NULL);
    if (!w)
        return 2;
    ShowWindow(w, hr == 160 ? SW_SHOWMAXIMIZED : show);
    UpdateWindow(w);
    while (GetMessage(&msg, NULL, 0, 0)) {
        if (msg.message == WM_KEYDOWN && onkey(w, msg.wParam))
            continue;
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return msg.wParam;
}
