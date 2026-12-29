/* Fly Swat for Windows 3.0, real mode, on an 8088.
 *
 * A picnic seen from above. Flies sit, rub their legs, walk and dart for the food, and the
 * mouse pointer is the swatter. The rules are in GAME.H, the pictures come from ART.PY.
 *
 * On this machine every drawing call costs about 8 ms and every 100 pixels another 4, so:
 *
 * - The whole table (cloth, plates, food, splats) waits in one memory bitmap. Erasing a fly
 *   is one copy from it.
 * - Drawing a fly is one copy too: SRCAND with a white background, which lets the table
 *   show through. No masks, and nothing has to be put together in memory first.
 * - The rules let one fly do something per tick, so a tick is two copies most of the time.
 * - The swatter is a real mouse pointer. Windows moves it for free.
 */
#define WINVER 0x0300
#include <windows.h>
#include <conio.h>
#include <stdlib.h>
#pragma intrinsic(outp)
#include "SWAT.H"
#include "SHEET.H"
#include "GAME.H"
#include "SWATCUR.H"

#define TIMER_ID 1
#define TICK_MS 55
#define SWING_TICKS 3           /* the pointer shows the blow this long */
#define POINTER_STEP 8          /* arrow keys */
#define PSG 0xC0                /* the Tandy sound chip */
#define INI_FILE "SWAT.INI"
#define INI_SECTION "Swat"

/* What is on top of the table. */
enum { CARD_NONE, CARD_START, CARD_ROUND, CARD_PAUSE, CARD_OVER };

typedef struct {
    int on, x, y, pic;
} SHOWN;

static HINSTANCE inst;
static GAME g;
static HDC sheetDC, tableDC, foodDC;
static HBITMAP sheetBmp, tableBmp, foodBmp;
static HBRUSH lineBrush, edgeBrush;
static HBITMAP dotBits;
static HPEN rimPen, ringPen;
static HCURSOR idleCursor, downCursor;
static const int (*cells)[4];
static int wide;                /* 0, 1 or 2: a 160, 320 or 640 screen */
static int colors, cw, ch, bar, textH;
static COLORREF scoreInk, warmInk;

static SHOWN shown[NFLY];       /* the flies as they are on the screen */
static int splatShown[NSPLAT], biteShown[NFOOD];
static int card;                /* the card on the screen */
static RECT cardRect, popRect;
static int popShown;
static char popText[24];
static long scoreShown, bestShown;
static int roundShown, comboShown;

static int soundOwned, soundOn = 1, voiceLeft[4];
static int swing, pointerX, pointerY;
static long savedBest;

/* ---- places and sizes ------------------------------------------------------ */

/* From the rules' 320-wide pixels to this screen. */
static int sx(int x)
{
    return wide == 0 ? x / 2 : wide == 2 ? x * 2 : x;
}

static void setrect(RECT *r, int x, int y, int w, int h)
{
    r->left = x;
    r->top = y;
    r->right = x + w;
    r->bottom = y + h;
}

static int meet(RECT *a, RECT *b)
{
    return a->left < b->right && b->left < a->right && a->top < b->bottom && b->top < a->bottom;
}

static void flyrect(SHOWN *s, RECT *r)
{
    setrect(r, sx(s->x) - cells[0][2] / 2, bar + s->y - FLY_H / 2, cells[0][2], FLY_H);
}

static void foodrect(int i, RECT *r)
{
    setrect(r, sx(g.food[i].x), bar + g.food[i].y, cells[CELL_BURGER][2], FOOD_H);
}

static void splatrect(int i, RECT *r)
{
    const int *c = cells[CELL_SPLAT];

    setrect(r, sx(g.splat[i].x) - c[2] / 2, bar + g.splat[i].y - c[3] / 2, c[2], c[3]);
}

/* ---- sound ------------------------------------------------------------------ */

/* The chip is touched only in real mode, only on a machine with the Tandy signature in its
 * ROM, and only while Windows has given this program the sound device. */
static int tandychip(void)
{
    unsigned char far *signature = (unsigned char far *)0xF000C000L;

    return !(GetWinFlags() & WF_PMODE) && *signature == 0x21;
}

static void hush(void)
{
    int i;

    for (i = 0; i < 4; i++) {
        if (soundOwned) outp(PSG, 0x9F | (i << 5));
        voiceLeft[i] = 0;
    }
}

static void tone(int voice, int hz, int ticks)
{
    unsigned divider = (unsigned)(111861L / hz);

    if (!soundOwned || !soundOn) return;
    outp(PSG, 0x80 | (voice << 5) | (divider & 15));
    outp(PSG, (divider >> 4) & 63);
    outp(PSG, 0x92 | (voice << 5));
    voiceLeft[voice] = ticks;
}

static void noise(int kind, int loud, int ticks)
{
    if (!soundOwned || !soundOn) return;
    outp(PSG, 0xE0 | kind);
    outp(PSG, 0xF0 | loud);
    voiceLeft[3] = ticks;
}

static void soundtick(void)
{
    int i;

    for (i = 0; i < 4; i++)
        if (voiceLeft[i] && --voiceLeft[i] == 0 && soundOwned) outp(PSG, 0x9F | (i << 5));
}

static void soundevents(void)
{
    int e = g.events;

    g.events = 0;
    if (e & EV_BUZZ) noise(2, 10, 2);           /* a low, quiet buzz */
    if (e & EV_MISS) noise(4, 7, 1);
    if (e & (EV_KILL | EV_HURT)) noise(5, 2, 2);
    if (e & EV_COMBO) tone(0, 784 + 262 * g.combo, 2);
    if (e & EV_BITE) tone(1, 196, 2);
    if (e & EV_GONE) tone(1, 131, 6);
    if (e & EV_ROUND) tone(0, 1047, 5);
    if (e & EV_OVER) tone(0, 110, 14);
}

/* ---- the table -------------------------------------------------------------- */

static void copy(HDC to, HDC from, RECT *r)
{
    BitBlt(to, r->left, r->top, r->right - r->left, r->bottom - r->top, from, r->left, r->top, SRCCOPY);
}

static void put(HDC dc, int cell, int x, int y, DWORD how)
{
    const int *c = cells[cell];

    BitBlt(dc, x, y, c[2], c[3], sheetDC, c[0], c[1], how);
}

static void line(HDC dc, int x, int y, int w, int h)
{
    SelectObject(dc, lineBrush);
    PatBlt(dc, x, y, w, h, PATCOPY);
}

/* A dish as it is now, in its own small bitmap: the food, less the bites. */
static void cook(int i)
{
    static const int biteAt[BITES][2] = {{24, 0}, {0, 12}, {24, 12}, {0, 0}};
    int w = cells[CELL_BURGER][2], b;

    PatBlt(foodDC, i * w, 0, w, FOOD_H, WHITENESS);
    if (g.food[i].bites < BITES) {
        put(foodDC, CELL_BURGER + i, i * w, 0, SRCCOPY);
        for (b = 0; b < g.food[i].bites; b++)
            put(foodDC, CELL_BITE, i * w + sx(biteAt[b][0]), biteAt[b][1], SRCPAINT);
    }
    biteShown[i] = g.food[i].bites;
}

/* Lays a part of the table in memory: cloth, plates, food and splats. */
static void lay(RECT *part)
{
    RECT r;
    int i, x, y, w = cells[CELL_BURGER][2];

    SaveDC(tableDC);
    IntersectClipRect(tableDC, part->left, part->top, part->right, part->bottom);
    PatBlt(tableDC, part->left, part->top, part->right - part->left, part->bottom - part->top, WHITENESS);
    for (x = 15; x < GW; x += 27)
        if (sx(x) < part->right && sx(x + 4) >= part->left) {
            line(tableDC, sx(x), bar, sx(2), GH);
            line(tableDC, sx(x + 4), bar, 1, GH);
        }
    for (y = bar + 10; y < ch; y += 22)
        if (y < part->bottom && y + 5 > part->top) {
            line(tableDC, 0, y, cw, 2);
            line(tableDC, 0, y + 4, cw, 1);
        }
    SelectObject(tableDC, GetStockObject(WHITE_BRUSH));
    for (i = 0; i < NFOOD; i++) {
        setrect(&r, sx(g.food[i].x - 6), bar + g.food[i].y + 6, w + sx(12), FOOD_H + 2);
        if (!meet(&r, part) && g.food[i].bites >= BITES) continue;
        if (meet(&r, part)) {
            SelectObject(tableDC, rimPen);
            Ellipse(tableDC, r.left, r.top, r.right, r.bottom);
            SelectObject(tableDC, ringPen);
            Ellipse(tableDC, r.left + sx(8), r.top + 5, r.right - sx(8), r.bottom - 5);
        }
        foodrect(i, &r);
        if (meet(&r, part)) BitBlt(tableDC, r.left, r.top, w, FOOD_H, foodDC, i * w, 0, SRCAND);
    }
    SelectObject(tableDC, edgeBrush);
    PatBlt(tableDC, 0, bar, cw, 2, PATCOPY);
    PatBlt(tableDC, 0, ch - 2, cw, 2, PATCOPY);
    PatBlt(tableDC, 0, bar, sx(2), GH, PATCOPY);
    PatBlt(tableDC, cw - sx(2), bar, sx(2), GH, PATCOPY);
    for (i = 0; i < NSPLAT; i++) {
        if (!g.splat[i].life) continue;
        splatrect(i, &r);
        if (meet(&r, part)) put(tableDC, CELL_SPLAT, r.left, r.top, SRCAND);
    }
    RestoreDC(tableDC, -1);
}

/* ---- flies ------------------------------------------------------------------ */

static int textwidth(HDC dc, char *s)
{
    return LOWORD(GetTextExtent(dc, s, lstrlen(s)));
}

static void write(HDC dc, int x, int y, char *s, COLORREF ink, int bold)
{
    SetTextColor(dc, ink);
    TextOut(dc, x, y, s, lstrlen(s));
    if (bold) TextOut(dc, x + 1, y, s, lstrlen(s));
}

static void showfly(HDC dc, int i)
{
    RECT r;

    flyrect(&shown[i], &r);
    put(dc, shown[i].pic, r.left, r.top, SRCAND);
}

/* The first pass of the text brings its own white label. */
static void showpop(HDC dc)
{
    SetBkMode(dc, OPAQUE);
    write(dc, popRect.left, popRect.top, popText, RGB(0, 0, 0), 0);
    SetBkMode(dc, TRANSPARENT);
    write(dc, popRect.left + 1, popRect.top, popText, RGB(0, 0, 0), 0);
}

/* Brings a part of the table back to the screen, with the flies and points that are on it. */
static void restore(HDC dc, RECT *part)
{
    RECT r;
    int i;

    copy(dc, tableDC, part);
    for (i = 0; i < NFLY; i++) {
        if (!shown[i].on) continue;
        flyrect(&shown[i], &r);
        if (!meet(&r, part)) continue;
        /* The part of the fly outside is still there. AND does not mind painting it twice. */
        showfly(dc, i);
    }
    if (popShown && meet(&popRect, part)) showpop(dc);
}

/* Moves the flies that changed. Usually that is one: a copy to erase it, a copy to draw it. */
static void syncflies(HDC dc)
{
    SHOWN now;
    RECT r;
    int i;

    for (i = 0; i < NFLY; i++) {
        FLY *f = &g.fly[i];

        now.on = f->state != FLY_NONE;
        now.x = f->x;
        now.y = f->y;
        /* Rubbing its legs, a sitting fly looks the other way for a moment. */
        now.pic = f->kind * 4 + (f->state == FLY_AIR ? 2 : 0) + ((f->left != 0) ^ (f->frame == 2 && f->state == FLY_SIT));
        if (now.on == shown[i].on && (!now.on || (now.x == shown[i].x && now.y == shown[i].y && now.pic == shown[i].pic)))
            continue;
        if (shown[i].on) {
            flyrect(&shown[i], &r);
            shown[i].on = 0;
            restore(dc, &r);
        }
        shown[i] = now;
        if (now.on) showfly(dc, i);
    }
}

/* ---- text on top of the table ----------------------------------------------- */

static void center(HDC dc, int y, char *s, COLORREF ink, int bold)
{
    write(dc, (cardRect.left + cardRect.right - textwidth(dc, s)) / 2, y, s, ink, bold);
}

static void drawcard(HDC dc)
{
    static char *kinds[2][NKIND] = {
        {"10", "25 quick", "50 twice", "a bee: no!"},
        {"10 points", "25, and quick", "50, takes two hits", "a bee: leave it alone!"}};
    static char *dish[NFOOD] = {"burger", "melon", "cupcake"};
    char s[48];
    int i, y = cardRect.top + 5, row = textH + 2, x;
    COLORREF black = RGB(0, 0, 0);

    SelectObject(dc, GetStockObject(BLACK_PEN));
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    Rectangle(dc, cardRect.left, cardRect.top, cardRect.right, cardRect.bottom);
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, cardRect.left + sx(2), cardRect.top + 2, cardRect.right - sx(2), cardRect.bottom - 2);
    switch (card) {
    case CARD_START:
        center(dc, y, wide ? "Keep the flies off the food!" : "Guard the food!", warmInk, 1);
        x = cardRect.left + sx(14);
        for (i = 0; i < NKIND; i++) {
            y += row;
            put(dc, i * 4, x, y + (textH - FLY_H) / 2, SRCAND);
            write(dc, x + sx(24), y, kinds[wide != 0][i], black, 0);
        }
        center(dc, y + row + 1, "Click to start", black, 1);
        break;
    case CARD_ROUND:
        wsprintf(s, "Round %d", g.round);
        center(dc, y, s, warmInk, 1);
        center(dc, y + row, g.round == 1 ? "Here they come!" : "A fresh plate!", black, 0);
        break;
    case CARD_PAUSE:
        center(dc, y, "Paused", warmInk, 1);
        center(dc, y + row, "Click to go on", black, 0);
        break;
    case CARD_OVER:
        center(dc, y, "All the food is gone!", warmInk, wide != 0);
        wsprintf(s, g.score && g.score == g.best ? "%ld, your best yet" : "%ld points", g.score);
        center(dc, y + row, s, black, 0);
        center(dc, y + 2 * row, wide ? "Click for another picnic" : "Click to play again", black, 0);
        break;
    }
}

/* Shows a card, or takes it away, and only if that is a change. */
static void setcard(HDC dc, int which)
{
    int w, h;

    if (which == card) return;
    if (card) {
        card = CARD_NONE;
        restore(dc, &cardRect);
    }
    card = which;
    if (!card) return;
    w = card == CARD_START || card == CARD_OVER ? sx(210) : sx(150);
    h = card == CARD_START ? 6 : card == CARD_OVER ? 3 : 2;
    if (wide == 0) w = card == CARD_START ? 146 : card == CARD_OVER ? 146 : 110;
    h = h * (textH + 2) + 10;
    setrect(&cardRect, (cw - w) / 2, bar + (GH - h) / 2, w, h);
    drawcard(dc);
}

/* The points stand over the splat for a second. */
static void syncpop(HDC dc)
{
    int w;

    if (g.popLife == POP_TICKS && g.combo) {
        if (popShown) {
            popShown = 0;
            restore(dc, &popRect);
        }
        wsprintf(popText, g.combo > 1 ? "+%d x%d" : "+%d", g.popPoints / g.combo, g.combo);
        w = textwidth(dc, popText) + 1;     /* the second pass is a pixel to the right */
        setrect(&popRect, gClamp(sx(g.popX) - w / 2, sx(3), cw - w - sx(3)), bar + gClamp(g.popY - 12 - textH, 3, GH - textH - 3), w, textH);
        showpop(dc);
        popShown = 1;
        g.popLife--;                    /* so that the next tick does not draw it again */
    } else if (!g.popLife && popShown) {
        popShown = 0;
        restore(dc, &popRect);
    }
}

static void field(HDC dc, int x, int w, char *s, COLORREF ink)
{
    RECT r;

    setrect(&r, x, 0, w, bar);
    SetTextColor(dc, ink);
    SetBkColor(dc, RGB(0, 0, 0));
    ExtTextOut(dc, x + sx(4), (bar - textH) / 2, ETO_OPAQUE, &r, s, lstrlen(s), NULL);
    SetBkColor(dc, RGB(255, 255, 255));
}

static void syncbar(HDC dc)
{
    char s[24];

    if (g.score != scoreShown) {
        scoreShown = g.score;
        wsprintf(s, "%ld", g.score);
        field(dc, 0, sx(84), s, scoreInk);
    }
    if (g.combo != comboShown) {
        comboShown = g.combo;
        wsprintf(s, "x%d", g.combo);
        field(dc, sx(84), sx(40), g.combo > 1 ? s : "", scoreInk);
    }
    if (g.round != roundShown) {
        roundShown = g.round;
        wsprintf(s, wide ? "Round %d" : "R%d", g.round);
        field(dc, sx(124), sx(76), s, RGB(255, 255, 255));
    }
    if (g.best != bestShown) {
        bestShown = g.best;
        wsprintf(s, wide ? "Best %ld" : "%ld", g.best);
        field(dc, sx(200), cw - sx(200), s, RGB(255, 255, 255));
    }
}

/* ---- keeping the screen up to date ------------------------------------------ */

static void preparedc(HDC dc)
{
    SelectObject(dc, GetStockObject(SYSTEM_FONT));
    SetBkMode(dc, TRANSPARENT);
}

/* Compares the game with what is on the screen and draws the difference. */
static void sync(HWND w)
{
    HDC dc;
    RECT r;
    int i, want;

    if (IsIconic(w)) return;            /* WM_PAINT catches up */
    dc = GetDC(w);
    preparedc(dc);
    want = g.paused ? CARD_PAUSE : g.over ? CARD_OVER : !g.playing ? CARD_START : g.banner ? CARD_ROUND : CARD_NONE;
    if (want != card && card) setcard(dc, CARD_NONE);
    /* Nothing below may draw on the card. */
    if (card) ExcludeClipRect(dc, cardRect.left, cardRect.top, cardRect.right, cardRect.bottom);
    for (i = 0; i < NSPLAT; i++) {
        if ((g.splat[i].life != 0) == (splatShown[i] != 0)) continue;
        splatShown[i] = g.splat[i].life != 0;
        splatrect(i, &r);
        if (splatShown[i]) {
            put(tableDC, CELL_SPLAT, r.left, r.top, SRCAND);
            put(dc, CELL_SPLAT, r.left, r.top, SRCAND);
        } else {
            lay(&r);
            restore(dc, &r);
        }
    }
    for (i = 0; i < NFOOD; i++) {
        if (g.food[i].bites == biteShown[i]) continue;
        cook(i);
        foodrect(i, &r);
        lay(&r);
        restore(dc, &r);
    }
    syncflies(dc);
    syncpop(dc);
    if (want != card) {
        SelectClipRgn(dc, NULL);
        setcard(dc, want);
    }
    syncbar(dc);
    ReleaseDC(w, dc);
    soundevents();
}

static void repaint(HWND w)
{
    PAINTSTRUCT ps;
    RECT r;
    HDC dc = BeginPaint(w, &ps);

    preparedc(dc);
    r = ps.rcPaint;
    if (r.top < bar) {
        scoreShown = bestShown = -1L;
        roundShown = comboShown = -1;
        syncbar(dc);
        r.top = bar;
    }
    if (r.bottom > r.top) restore(dc, &r);
    if (card) drawcard(dc);
    EndPaint(w, &ps);
}

/* ---- playing ---------------------------------------------------------------- */

static void loadbest(void)
{
    char s[16];

    GetPrivateProfileString(INI_SECTION, "High", "0", s, sizeof(s), INI_FILE);
    g.best = atol(s);
    if (g.best < 0L || g.best > SCORE_MAX) g.best = 0L;
    savedBest = g.best;
}

static void savebest(void)
{
    char s[16];

    if (g.best == savedBest) return;
    savedBest = g.best;
    wsprintf(s, "%ld", g.best);
    WritePrivateProfileString(INI_SECTION, "High", s, INI_FILE);
}

/* A new game needs no fresh screen: sync wipes what is left of the old one. */
static void start(HWND w)
{
    gNew(&g);
    sync(w);
}

static void pause(HWND w, int on)
{
    if (!g.playing || g.paused == on) return;
    g.paused = on;
    if (on) hush();
    sync(w);
}

static void swat(HWND w, int x, int y)
{
    swing = SWING_TICKS;
    SetCursor(downCursor);
    gSwat(&g, wide == 0 ? x * 2 : wide == 2 ? x / 2 : x, y - bar);
    if (g.over) savebest();
    sync(w);
}

/* A click or Space means whatever the card says; without a card, it swats. */
static void act(HWND w, int x, int y)
{
    if (g.paused) pause(w, 0);
    else if (!g.playing) start(w);
    else swat(w, x, y);
}

static void nudge(HWND w, int dx, int dy)
{
    POINT p;

    p.x = gClamp(pointerX + sx(dx), 0, cw - 1);
    p.y = gClamp(pointerY + dy, bar, ch - 1);
    pointerX = p.x;
    pointerY = p.y;
    ClientToScreen(w, &p);
    SetCursorPos(p.x, p.y);
}

static void tick(HWND w)
{
    soundtick();
    if (swing && --swing == 0) SetCursor(idleCursor);
    if (!g.playing || g.paused) return;
    gTick(&g, wide == 0 ? pointerX * 2 : wide == 2 ? pointerX / 2 : pointerX, pointerY - bar);
    if (g.over) savebest();
    sync(w);
}

/* ---- setting up --------------------------------------------------------------- */

static HCURSOR makecursor(int down)
{
    static unsigned char keep[128], flip[128];
    int w = GetSystemMetrics(SM_CXCURSOR), h = GetSystemMetrics(SM_CYCURSOR);
    const unsigned long *a = swatAnd[wide][down], *b = swatXor[wide][down];
    int x, y, at, hotx = swatHotX[wide], hoty = SWAT_HOT_Y;

    if (w < 16 || w > 32 || h < 16 || h > 32 || (w & 7)) return LoadCursor(NULL, IDC_CROSS);
    if (h < 32) {                       /* the Tandy and CGA drivers: 32x16 */
        a = swatAnd16[wide][down];
        b = swatXor16[wide][down];
        hotx = swatHotX16[wide];
        hoty = SWAT_HOT_Y16;
        h = 16;
    }
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x += 8) {
            at = y * (w / 8) + x / 8;
            keep[at] = (unsigned char)(a[y] >> (24 - x));
            flip[at] = (unsigned char)(b[y] >> (24 - x));
        }
    return CreateCursor(inst, hotx, hoty, w, h, (LPSTR)keep, (LPSTR)flip);
}

static HDC memory(HDC screen, HBITMAP *bmp, int w, int h)
{
    HDC dc = CreateCompatibleDC(screen);

    if (w) *bmp = CreateCompatibleBitmap(screen, w, h);
    if (dc && *bmp) SelectObject(dc, *bmp);
    return dc;
}

/* Gray dots. The Tandy drivers for 2 and 4 colors have no gray and draw a gray brush in white. */
static HBRUSH dotBrush(void)
{
    static const unsigned short dots[8] = {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55};

    if (!dotBits)
        dotBits = CreateBitmap(8, 8, 1, 1, (LPSTR)dots);
    return dotBits ? CreatePatternBrush(dotBits) : NULL;
}

static int setup(HWND w)
{
    HDC screen = GetDC(w);
    RECT all;
    int i;

    colors = GetDeviceCaps(screen, NUMCOLORS);
    sheetBmp = LoadBitmap(inst, MAKEINTRESOURCE(wide == 0 ? BM_SHEETA : wide == 2 ? BM_SHEETD
                                                : colors > 4 ? BM_SHEETB : BM_SHEETC));
    sheetDC = memory(screen, &sheetBmp, 0, 0);
    tableDC = memory(screen, &tableBmp, cw, ch);
    foodDC = memory(screen, &foodBmp, NFOOD * cells[CELL_BURGER][2], FOOD_H);
    ReleaseDC(w, screen);
    /* Light red squares, or dots where there is only black and white. */
    lineBrush = colors == 2 ? dotBrush()
              : CreateSolidBrush(wide == 1 && colors == 4 ? RGB(255, 0, 255) : RGB(255, 0, 0));
    edgeBrush = CreateSolidBrush(colors > 4 ? RGB(128, 128, 0) : RGB(0, 0, 0));
    rimPen = CreatePen(PS_SOLID, 1, colors > 4 ? RGB(128, 128, 128) : RGB(0, 0, 0));
    ringPen = CreatePen(PS_SOLID, 1, colors > 4 ? RGB(192, 192, 192) : wide == 1 ? RGB(0, 255, 255) : RGB(0, 255, 0));
    scoreInk = colors > 4 ? RGB(255, 255, 0) : RGB(255, 255, 255);
    warmInk = colors == 2 ? RGB(0, 0, 0) : wide == 1 && colors == 4 ? RGB(255, 0, 255) : RGB(255, 0, 0);
    idleCursor = makecursor(0);
    downCursor = makecursor(1);
    if (!sheetBmp || !tableBmp || !foodBmp || !sheetDC || !tableDC || !foodDC) return 0;
    if (!lineBrush || !edgeBrush || !rimPen || !ringPen || !idleCursor || !downCursor) return 0;
    g.seed = (unsigned)GetTickCount();
    gReset(&g);
    loadbest();
    for (i = 0; i < NFOOD; i++) cook(i);
    setrect(&all, 0, bar, cw, GH);
    lay(&all);
    if (tandychip()) soundOwned = OpenSound() > 0;
    hush();
    return SetTimer(w, TIMER_ID, TICK_MS, NULL) != 0;
}

static void cleanup(HWND w)
{
    static int done;

    if (done) return;               /* a failed WM_CREATE may still be followed by WM_DESTROY */
    done = 1;
    g.playing = 0;                  /* losing the focus afterward must not draw anything */
    KillTimer(w, TIMER_ID);
    hush();
    if (soundOwned) CloseSound();
    soundOwned = 0;
    if (sheetDC) DeleteDC(sheetDC);
    if (tableDC) DeleteDC(tableDC);
    if (foodDC) DeleteDC(foodDC);
    if (sheetBmp) DeleteObject(sheetBmp);
    if (tableBmp) DeleteObject(tableBmp);
    if (foodBmp) DeleteObject(foodBmp);
    if (lineBrush) DeleteObject(lineBrush);
    if (dotBits) DeleteObject(dotBits);
    if (edgeBrush) DeleteObject(edgeBrush);
    if (rimPen) DeleteObject(rimPen);
    if (ringPen) DeleteObject(ringPen);
    if (idleCursor) DestroyCursor(idleCursor);
    if (downCursor) DestroyCursor(downCursor);
}

/* Measures the text once; the window's size depends on it. */
static void measure(void)
{
    HDC dc = GetDC(NULL);
    TEXTMETRIC tm;
    int sw = GetSystemMetrics(SM_CXSCREEN);

    SelectObject(dc, GetStockObject(SYSTEM_FONT));
    GetTextMetrics(dc, &tm);
    ReleaseDC(NULL, dc);
    textH = tm.tmHeight;
    bar = textH + 2;
    wide = sw < 240 ? 0 : sw < 480 ? 1 : 2;
    cells = wide == 0 ? cellsA : wide == 2 ? cellsD : cellsB;
    cw = sx(GW);
    ch = bar + GH;
}

LONG FAR PASCAL WndProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_CREATE:
        if (!setup(w)) {
            cleanup(w);
            return -1L;
        }
        card = CARD_NONE;
        return 0L;
    case WM_ERASEBKGND:
        return 1L;
    case WM_PAINT:
        repaint(w);
        if (!g.playing || g.paused) sync(w);    /* a card that is not up yet */
        return 0L;
    case WM_TIMER:
        tick(w);
        return 0L;
    case WM_SETCURSOR:
        if (LOWORD(lp) != HTCLIENT) break;
        SetCursor(swing ? downCursor : idleCursor);
        return 1L;
    case WM_MOUSEMOVE:
        pointerX = LOWORD(lp);
        pointerY = HIWORD(lp);
        return 0L;
    case WM_LBUTTONDOWN:
        pointerX = LOWORD(lp);
        pointerY = HIWORD(lp);
        act(w, pointerX, pointerY);
        return 0L;
    case WM_KEYDOWN:
        switch (wp) {
        case VK_LEFT:  nudge(w, -POINTER_STEP, 0); break;
        case VK_RIGHT: nudge(w, POINTER_STEP, 0); break;
        case VK_UP:    nudge(w, 0, -POINTER_STEP); break;
        case VK_DOWN:  nudge(w, 0, POINTER_STEP); break;
        case VK_SPACE:
        case VK_RETURN:
            if (!(lp & 0x40000000L)) act(w, pointerX, pointerY);
            break;
        case 'P':      pause(w, !g.paused); break;
        case 'N':      start(w); break;
        case 'S':
            soundOn = !soundOn;
            if (!soundOn) hush();
            break;
        case VK_ESCAPE: DestroyWindow(w); break;
        }
        return 0L;
    case WM_KILLFOCUS:
        pause(w, 1);
        hush();
        return 0L;
    case WM_DESTROY:
        savebest();
        cleanup(w);
        PostQuitMessage(0);
        return 0L;
    }
    return DefWindowProc(w, m, wp, lp);
}

int PASCAL WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR cmd, int show)
{
    static char title[] = "Fly Swat";
    WNDCLASS wc;
    HWND w;
    MSG msg;
    RECT r;
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    int x, y;

    inst = instance;
    if (previous) {                 /* one picnic at a time: the sound chip has one voice for flies */
        w = FindWindow("TandyFlySwat", NULL);
        if (w) {
            ShowWindow(w, SW_RESTORE);
            BringWindowToTop(w);
        }
        return 0;
    }
    wc.style = 0;
    wc.lpfnWndProc = WndProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = LoadIcon(instance, "SWAT");
    wc.hCursor = NULL;
    wc.hbrBackground = NULL;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "TandyFlySwat";
    if (!RegisterClass(&wc)) return 1;
    measure();
    setrect(&r, 0, 0, cw, ch);
    AdjustWindowRect(&r, style, FALSE);
    r.right -= r.left;
    r.bottom -= r.top;
    x = (GetSystemMetrics(SM_CXSCREEN) - r.right) / 2;
    y = (GetSystemMetrics(SM_CYSCREEN) - r.bottom) / 2;
    w = CreateWindow("TandyFlySwat", title, style, x < 0 ? 0 : x, y < 0 ? 0 : y, r.right, r.bottom, NULL, NULL, instance, NULL);
    if (!w) {
        MessageBox(NULL, "Fly Swat needs\nmore memory.\nClose a program\nand try again.", title, MB_OK);
        return 2;
    }
    ShowWindow(w, show);
    UpdateWindow(w);
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
}
