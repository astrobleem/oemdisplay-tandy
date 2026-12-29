/* Slosh: a little fish tank you can shake. Windows 3.0, real mode, 8088.
 *
 * On this machine every drawing call costs about 8 ms and every 100 pixels another 4,
 * so the tank never redraws what has not changed:
 *
 * - The surface is tracked in narrow cells, and level[] holds the row where the water
 *   stands on the screen in each. One bitmap holds a strip of sky, crest and water as
 *   wide as the tank. Copied a few rows higher or lower, it repairs any stretch of
 *   surface in one call, whether the water rose or fell.
 * - A tick repairs the worst stretches first. While the water is wild, a stretch may be
 *   a row or two off, which makes it wide and the wave quick; it settles exactly.
 * - Duck, fish and bubbles are ready-made tiles with a border of their own background,
 *   so one copy draws the new place and wipes the old one. The water is flat under the
 *   duck, and its tile brings that piece of surface along.
 */
#define WINVER 0x0300
#include <windows.h>
#include "WATER.H"
#include "SHEET.H"

#define TIMER_ID 1
#define TICK_MS 55
#define MAXCELL 128
#define NOWHERE (-999)

#define CREST 2                 /* rows of crest on top of the water */
#define REACH 58                /* rows of sky and of water in the strip */
#define FLOOR_ROWS 8            /* sand */
#define DUCK_LINE 12            /* row of the duck picture at the waterline */
#define DUCK_EDGE 2             /* cells and rows of background around the duck */
#define BUBBLE_RISE 3           /* rows a bubble rises at a time */
#define DIVE_TICKS 26
#define NBUBBLE 2
#define NDUCK 8                 /* right: level, up, down, dive; then left */
#define NTILE (NDUCK + 6)
#define TILE_FISH NDUCK         /* fish 0 left and right, fish 1 left and right */
#define TILE_BUBBLE (NDUCK + 4) /* in the water, in the deep */

#define IDM_ABOUT 0x0010        /* system menu IDs need four zero bits at the end */
#define INI_FILE "SLOSH.INI"
#define INI_SECTION "Slosh"

typedef struct {
    int x, w, h, made;
} TILE;

typedef struct {
    int x, y, dir, step;
} FISH;

static HINSTANCE inst;
static HDC sheetDC, maskDC, tileDC, stripDC, floorDC;
static HBITMAP sheetBmp, maskBmp, tileBmp, stripBmp, floorBmp;
static HBRUSH skyBrush, crestBrush, waterBrush, deepBrush, sandBrush;
static COLORREF speckDark, speckLight;
static const int (*cells)[4];
static TILE tile[NTILE];

static int cw, ch;              /* client size */
static int base, deep, sand;    /* rows: water at rest, top of the deep, top of the sand */
static int cu, ncell;           /* cell width in pixels, and how many */
static int fishEdge;            /* pixels beside a fish, and the most it swims at a time */
static unsigned char column[MAXCELL], part[MAXCELL];    /* water column of a cell, and eighths */
static int level[MAXCELL], want[MAXCELL];

static int duckCell = NOWHERE, duckCells, duckLevel, duckTile;     /* as on the screen */
static int duckX, duckV, faceLeft, dive, restless;      /* duckX in sixteenths of a cell */
static FISH fish[2];
static int bubbleX[NBUBBLE], bubbleY[NBUBBLE], bubbleWait[NBUBBLE];

static int pace = 2;            /* stretches of surface repaired per tick */
static int wild;                /* the water keeps the machine busy: fish and bubbles wait */
static int twoColors;
static int measured;
static unsigned ticks, seed;
static int dragging, stirring, running, offsetX, offsetY, lastX, speed, ready;
static int savedX, savedY;
static DWORD lastTick, nextMove;

static int random(int n)
{
    seed = seed * 25173u + 13849u;
    return (int)((seed >> 4) % (unsigned)n);
}

/* ---- Pictures ------------------------------------------------------------- */

static void freeall(void)
{
    if (sheetDC) DeleteDC(sheetDC);
    if (maskDC) DeleteDC(maskDC);
    if (tileDC) DeleteDC(tileDC);
    if (stripDC) DeleteDC(stripDC);
    if (floorDC) DeleteDC(floorDC);
    if (sheetBmp) DeleteObject(sheetBmp);
    if (maskBmp) DeleteObject(maskBmp);
    if (tileBmp) DeleteObject(tileBmp);
    if (stripBmp) DeleteObject(stripBmp);
    if (floorBmp) DeleteObject(floorBmp);
    if (skyBrush) DeleteObject(skyBrush);
    if (crestBrush) DeleteObject(crestBrush);
    if (waterBrush) DeleteObject(waterBrush);
    if (deepBrush) DeleteObject(deepBrush);
    if (sandBrush) DeleteObject(sandBrush);
}

static void fill(HDC dc, HBRUSH brush, int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0) return;
    SelectObject(dc, brush);
    PatBlt(dc, x, y, w, h, PATCOPY);
}

/* Paints a sprite of the sheet through its mask. */
static void sprite(HDC dc, int cell, int x, int y)
{
    const int *c = cells[cell];

    BitBlt(dc, x, y, c[2], c[3], maskDC, c[0], c[1], SRCAND);
    BitBlt(dc, x, y, c[2], c[3], sheetDC, c[0], c[1], SRCPAINT);
}

/* Black and white dots for two-color screens: lines down for the water, so that the
   strip fits at any height, and a checkerboard for the sand. */
static HBRUSH dots(int checker)
{
    static const BYTE lines[16] = {0x55, 0, 0x55, 0, 0x55, 0, 0x55, 0,
                                   0x55, 0, 0x55, 0, 0x55, 0, 0x55, 0};
    static const BYTE checks[16] = {0x55, 0, 0xAA, 0, 0x55, 0, 0xAA, 0,
                                    0x55, 0, 0xAA, 0, 0x55, 0, 0xAA, 0};
    HBITMAP b = CreateBitmap(8, 8, 1, 1, (LPSTR)(checker ? checks : lines));
    HBRUSH br = NULL;

    if (b) {
        br = CreatePatternBrush(b);
        DeleteObject(b);
    }
    return br;
}

static int makebrushes(int colors, int wide)
{
    speckDark = RGB(0, 0, 0);
    speckLight = RGB(255, 255, 255);
    skyBrush = CreateSolidBrush(RGB(255, 255, 255));
    if (colors > 4) {
        crestBrush = CreateSolidBrush(RGB(0, 255, 255));
        waterBrush = CreateSolidBrush(RGB(0, 0, 255));
        deepBrush = CreateSolidBrush(RGB(0, 0, 128));
        sandBrush = CreateSolidBrush(RGB(128, 128, 0));
        speckDark = RGB(128, 0, 0);
        speckLight = RGB(255, 255, 0);
    } else {
        crestBrush = CreateSolidBrush(RGB(0, 0, 0));
        deepBrush = CreateSolidBrush(RGB(0, 0, 0));
        if (colors == 4) {
            waterBrush = CreateSolidBrush(wide ? RGB(0, 255, 0) : RGB(0, 255, 255));
            sandBrush = CreateSolidBrush(wide ? RGB(255, 0, 0) : RGB(255, 0, 255));
        } else {
            waterBrush = dots(0);
            sandBrush = dots(1);
        }
    }
    return skyBrush && crestBrush && waterBrush && deepBrush && sandBrush;
}

static HDC memory(HDC screen, HBITMAP *bmp, int w, int h)
{
    HDC dc = CreateCompatibleDC(screen);

    if (w) *bmp = CreateCompatibleBitmap(screen, w, h);
    if (!dc || !*bmp) {
        if (dc) DeleteDC(dc);
        return NULL;
    }
    SelectObject(dc, *bmp);
    SetTextColor(dc, RGB(0, 0, 0));
    SetBkColor(dc, RGB(255, 255, 255));
    return dc;
}

/* Tiles are drawn the first time they are needed, so the tank opens sooner. */
static void maketile(int t)
{
    int x = tile[t].x, w = tile[t].w, h = tile[t].h, line = DUCK_EDGE + DUCK_LINE;

    tile[t].made = 1;
    if (t < NDUCK) {
        BitBlt(tileDC, x, 0, w, h, stripDC, 0, REACH - line, SRCCOPY);
        sprite(tileDC, CELL_DUCK_LEVEL + t, x + DUCK_EDGE * cu, DUCK_EDGE);
    } else if (t < TILE_BUBBLE) {
        fill(tileDC, deepBrush, x, 0, w, h);
        if (twoColors) t |= 2;          /* the plain fish would be black on black */
        sprite(tileDC, CELL_FISH_LEFT + t - TILE_FISH, x + fishEdge, 0);
    } else {
        if (t == TILE_BUBBLE) BitBlt(tileDC, x, 0, w, h, stripDC, 0, REACH + CREST, SRCCOPY);
        else fill(tileDC, deepBrush, x, 0, w, h);
        sprite(tileDC, CELL_BUBBLE, x + 2, 0);
    }
}

static void showtile(HDC dc, int t, int x, int y)
{
    if (!tile[t].made) maketile(t);
    BitBlt(dc, x, y, tile[t].w, tile[t].h, tileDC, tile[t].x, 0, SRCCOPY);
}

static int laytiles(void)
{
    int t, x = 0;
    const int *c;

    for (t = 0; t < NTILE; t++) {
        c = cells[t < NDUCK ? CELL_DUCK_LEVEL + t
                : t < TILE_BUBBLE ? CELL_FISH_LEFT + t - TILE_FISH : CELL_BUBBLE];
        if (t < NDUCK) {
            duckCells = (c[2] + cu - 1) / cu + 2 * DUCK_EDGE;
            tile[t].w = duckCells * cu;
            tile[t].h = c[3] + 2 * DUCK_EDGE;
        } else if (t < TILE_BUBBLE) {
            tile[t].w = c[2] + 2 * fishEdge;
            tile[t].h = c[3];
        } else {
            tile[t].w = c[2] + 4;
            tile[t].h = c[3] + BUBBLE_RISE;
        }
        tile[t].x = x;
        x += (tile[t].w + 7) & ~7;      /* patterns stay in step */
    }
    return x;
}

/* Everything from the deep down: painted once, because nothing here moves. */
static void drawfloor(void)
{
    static const signed char dune[24] = {0, 1, 2, 2, 1, 0, -1, -1, -2, -2, -1, 0,
                                         1, 1, 0, 0, 1, 2, 1, 0, -1, -1, 0, 1};
    static const struct {
        char cell, x, up;       /* x in percent; rows it stands above the sand */
    } thing[] = {
        {CELL_PLANT_TALL, 11, -2}, {CELL_PLANT_BUSH, 38, -2}, {CELL_CHEST, 62, -2},
        {CELL_STARFISH, 76, -3}, {CELL_SHELL, 90, -3}, {CELL_PEBBLE, 30, -2}, {CELL_PEBBLE, 55, -3}};
    int i, x, top, floor = sand - deep;

    fill(floorDC, deepBrush, 0, 0, cw, floor);
    for (i = 0; i < 24; i++) {
        x = (int)((long)i * cw / 24);
        top = floor + dune[i] - 2;
        fill(floorDC, sandBrush, x, top, (int)((long)(i + 1) * cw / 24) - x, ch - deep - top);
    }
    for (i = 0; i < 10; i++) {
        SetPixel(floorDC, (int)((i * 37 + 8) % 100 * (long)cw / 100), floor + 2 + i * 5 % 7,
                 i % 3 ? speckDark : speckLight);
    }
    for (i = 0; i < sizeof(thing) / sizeof(thing[0]); i++)
        sprite(floorDC, thing[i].cell, (int)((long)thing[i].x * cw / 100),
               floor - cells[thing[i].cell][3] - thing[i].up);
}

static int maketank(HWND w)
{
    HDC screen;
    RECT r;
    int i, colors, sw, width;
    LPSTR sheet, mask;

    GetClientRect(w, &r);
    cw = r.right;
    ch = r.bottom;
    base = ch / 3 + 2;
    deep = base + HMAX / 16 + CREST + 3;
    sand = ch - FLOOR_ROWS;
    screen = GetDC(w);
    colors = GetDeviceCaps(screen, NUMCOLORS);
    twoColors = colors == 2;
    sw = GetSystemMetrics(SM_CXSCREEN);
    if (sw < 240) {
        cu = 1;
        sheet = "SHEET160";
        mask = "MASK160";
        cells = cells160;
    } else if (sw < 480) {
        cu = 2;
        sheet = colors > 4 ? "SHEET320" : "SHEET320F";
        mask = "MASK320";
        cells = cells320;
    } else {
        cu = 4;
        sheet = "SHEET640F";
        mask = "MASK640";
        cells = cells640;
    }
    fishEdge = cu > 2 ? 6 : cu + 1;
    ncell = bound((cw + cu - 1) / cu, 1, MAXCELL);
    for (i = 0; i < ncell; i++) {
        long at = (long)i * (SAMPLES - 1) * 8 / (ncell > 1 ? ncell - 1 : 1);

        column[i] = (unsigned char)(at / 8);
        part[i] = (unsigned char)(at % 8);
        level[i] = base;
    }
    width = laytiles();
    sheetBmp = LoadBitmap(inst, sheet);
    maskBmp = LoadBitmap(inst, mask);
    sheetDC = memory(screen, &sheetBmp, 0, 0);
    maskDC = memory(screen, &maskBmp, 0, 0);
    tileDC = memory(screen, &tileBmp, width, tile[0].h);
    stripDC = memory(screen, &stripBmp, cw, 2 * REACH + CREST);
    floorDC = memory(screen, &floorBmp, cw, ch - deep);
    ReleaseDC(w, screen);
    if (!makebrushes(colors, sw >= 480)) return 0;
    if (!sheetDC || !maskDC || !tileDC || !stripDC || !floorDC) return 0;
    fill(stripDC, skyBrush, 0, 0, cw, REACH);
    fill(stripDC, crestBrush, 0, REACH, cw, CREST);
    fill(stripDC, waterBrush, 0, REACH + CREST, cw, REACH);
    drawfloor();

    seed = (unsigned)GetTickCount();
    duckX = (ncell - duckCells) / 2 * 16;
    restless = 100;
    for (i = 0; i < 2; i++) {
        fish[i].dir = i ? -1 : 1;
        fish[i].step = i ? fishEdge : fishEdge * 2 / 3;
        fish[i].x = (i ? 2 : 1) * cw / 3;
        fish[i].y = deep + 1 + i * 10;
    }
    for (i = 0; i < NBUBBLE; i++) {
        bubbleY[i] = NOWHERE;
        bubbleWait[i] = 2 + 5 * i;
    }
    return 1;
}

/* ---- The surface ---------------------------------------------------------- */

static int underduck(int cell)
{
    return cell >= duckCell && cell < duckCell + duckCells;
}

/* One copy from the strip: rows top..bottom of some cells, for water standing at row n. */
static void repair(HDC dc, int cell, int count, int top, int bottom, int n)
{
    int x = cell * cu, w = count * cu;

    if (x + w > cw) w = cw - x;
    if (bottom > top)
        BitBlt(dc, x, top, w, bottom - top, stripDC, x, REACH + top - n, SRCCOPY);
}

static int height_at(int cell)
{
    int a = column[cell], h = height[a];

    if (part[cell]) h += (height[a + 1] - h) * part[cell] / 8;
    return base + ((h + 1032) >> 4) - 64;       /* rounds down and up alike */
}

/* Finds how far the screen is behind the water. */
static int plan(void)
{
    int i, d, worst = 0;

    for (i = 0; i < ncell; i++) {
        if (underduck(i)) {
            want[i] = level[i];
            continue;
        }
        want[i] = height_at(i);
        d = want[i] - level[i];
        if (d < 0) d = -d;
        if (d > worst) worst = d;
    }
    return worst;
}

/* Repairs the stretch around the cell that is furthest behind. */
static int repairworst(HDC dc, int slack)
{
    int i, a, b, n, d, worst = 0, at = 0, top, bottom;
    int widest = ncell / 6;

    for (i = 0; i < ncell; i++) {
        d = want[i] - level[i];
        if (d < 0) d = -d;
        if (d > worst) {
            worst = d;
            at = i;
        }
    }
    if (!worst) return 0;
    n = want[at];
    if (!slack) widest = ncell;
    for (a = at; a > 0 && at - a < widest && !underduck(a - 1); a--) {
        d = want[a - 1] - n;
        if (d > slack || d < -slack) break;
    }
    for (b = at; b < ncell - 1 && b - at < widest && !underduck(b + 1); b++) {
        d = want[b + 1] - n;
        if (d > slack || d < -slack) break;
    }
    while (want[a] == level[a]) a++;        /* cells at the ends that are fine already */
    while (want[b] == level[b]) b--;
    top = bottom = n;
    for (i = a; i <= b; i++) {
        if (level[i] < top) top = level[i];
        if (level[i] > bottom) bottom = level[i];
        level[i] = n;
    }
    repair(dc, a, b - a + 1, top, bottom + CREST, n);
    return 1;
}

/* ---- The inhabitants ------------------------------------------------------ */

/* The duck floats on the middle of its patch, slides downhill and looks where it goes. */
static void moveduck(HDC dc)
{
    int c = duckCell == NOWHERE ? duckX / 16 : duckCell;
    int mid = bound(c + duckCells / 2, 0, ncell - 1);
    int n = height_at(mid), slope, t, top, old, x;

    slope = height_at(bound(mid + duckCells / 4, 0, ncell - 1))
          - height_at(bound(mid - duckCells / 4, 0, ncell - 1));
    duckV = bound(duckV + slope * 3, -34, 34);
    duckV -= duckV / 8;
    duckX += duckV;
    if (duckX < 0 || duckX > (ncell - duckCells) * 16) {
        duckX = bound(duckX, 0, (ncell - duckCells) * 16);
        duckV = -duckV / 2;
    }
    if (duckV > 6) faceLeft = 0;
    if (duckV < -6) faceLeft = 1;
    if (duckCell != NOWHERE) c = bound(duckX / 16, duckCell - DUCK_EDGE, duckCell + DUCK_EDGE);

    if (dive) t = 3;
    else t = slope <= -2 ? 1 : slope >= 2 ? 2 : 0;
    if (faceLeft) t += 4;
    if (c == duckCell && n == duckLevel && t == duckTile) return;

    top = n - DUCK_LINE - DUCK_EDGE;
    old = duckCell == NOWHERE ? top : duckLevel - DUCK_LINE - DUCK_EDGE;
    /* The border wipes small moves. After a jump, sky or water fills what is left. */
    if (top > old + DUCK_EDGE) repair(dc, c, duckCells, old, top, n);
    x = c * cu;
    showtile(dc, t, x, top);
    if (top < old - DUCK_EDGE) repair(dc, c, duckCells, top + tile[t].h, old + tile[t].h, n);
    duckCell = c;
    duckLevel = n;
    duckTile = t;
    for (x = c; x < c + duckCells && x < ncell; x++) level[x] = n;
}

static void splash(int cell, int amount)
{
    kick(column[bound(cell, 0, ncell - 1)], amount);
}

static void startdive(void)
{
    if (dive || duckCell == NOWHERE) return;
    dive = DIVE_TICKS;
    splash(duckCell + duckCells / 2, 60);
}

static void movefish(HDC dc, int k)
{
    FISH *f = &fish[k];
    int most = cw - tile[TILE_FISH].w;

    f->x += f->dir * f->step;
    if (f->x < 0 || f->x > most) {
        f->x = bound(f->x, 0, most);
        f->dir = -f->dir;
    }
    showtile(dc, TILE_FISH + 2 * k + (f->dir > 0), f->x, f->y);
}

/* A bubble leaves the chest, wobbles up and pops under the surface. */
static void movebubble(HDC dc, int k)
{
    int x = bubbleX[k], y = bubbleY[k], w = tile[TILE_BUBBLE].w, h = tile[TILE_BUBBLE].h;
    int a, b, surface, unit = cu > 2 ? 2 : 1;

    if (y == NOWHERE) {
        if (--bubbleWait[k] > 0) return;
        bubbleX[k] = (62 * cw / 100 + cells[CELL_CHEST][2] / 2 - w / 2) & ~1;
        bubbleY[k] = sand - cells[CELL_CHEST][3] - h - 1;
        showtile(dc, TILE_BUBBLE + 1, bubbleX[k], bubbleY[k]);
        return;
    }
    a = bound(x / cu, 0, ncell - 1);
    b = bound((x + w - 1) / cu, 0, ncell - 1);
    surface = level[a] > level[b] ? level[a] : level[b];
    surface += CREST;
    if (underduck(a) || underduck(b)) surface += tile[0].h - DUCK_LINE - DUCK_EDGE;
    bubbleY[k] = y - BUBBLE_RISE;
    /* Never half in the deep: go from below the line to above it in one move. */
    if (y >= deep && bubbleY[k] < deep) bubbleY[k] = deep - h;
    if (bubbleY[k] <= surface + 1) {
        if (y < surface) y = surface;
        if (y >= deep) fill(dc, deepBrush, x, y, w, h);
        else if (y < bubbleY[k] + BUBBLE_RISE + h)
            BitBlt(dc, x, y, w, bubbleY[k] + BUBBLE_RISE + h - y, stripDC, x, REACH + CREST, SRCCOPY);
        bubbleY[k] = NOWHERE;
        bubbleWait[k] = 4 + random(12);
        return;
    }
    if (y >= deep && bubbleY[k] < deep) fill(dc, deepBrush, x, y, w, h);
    bubbleX[k] = x + ((ticks / 6 + k & 2) ? unit : -unit);
    showtile(dc, bubbleY[k] < deep ? TILE_BUBBLE : TILE_BUBBLE + 1, bubbleX[k], bubbleY[k]);
}

/* ---- Time ----------------------------------------------------------------- */

/* Repaints an exposed part of the tank from what is known to be on the screen. */
static void repaint(HDC dc, RECT *area)
{
    int a, b, k;

    for (a = 0; a < ncell; a = b) {
        for (b = a + 1; b < ncell && level[b] == level[a]; b++) ;
        if (b * cu <= area->left || a * cu >= area->right) continue;
        fill(dc, skyBrush, a * cu, 0, (b - a) * cu, level[a]);
        repair(dc, a, b - a, level[a], deep, level[a]);
    }
    if (area->bottom > deep)
        BitBlt(dc, area->left, deep, area->right - area->left, ch - deep, floorDC, area->left, 0, SRCCOPY);
    if (duckCell != NOWHERE)
        showtile(dc, duckTile, duckCell * cu, duckLevel - DUCK_LINE - DUCK_EDGE);
    for (k = 0; k < 2; k++)
        showtile(dc, TILE_FISH + 2 * k + (fish[k].dir > 0), fish[k].x, fish[k].y);
    for (k = 0; k < NBUBBLE; k++)
        if (bubbleY[k] != NOWHERE)
            showtile(dc, bubbleY[k] < deep ? TILE_BUBBLE : TILE_BUBBLE + 1, bubbleX[k], bubbleY[k]);
}

/* A share of the work for every tick, so that none is long: the duck twice in six
   ticks, each fish and bubble once, the surface whenever it is behind. */
static void animate(HWND w)
{
    HDC dc;
    int i, worst, slack, runs = pace, turn = ticks++ % 6;

    if (dive && !--dive) splash(duckCell + duckCells / 2, -50);
    if (!--restless) {
        restless = 250 + random(400);
        startdive();
    }
    dc = GetDC(w);
    if (turn == 1 || turn == 4) {
        moveduck(dc);
        runs = wild ? 0 : pace / 2;
    } else if (!wild) {
        if (turn == 0) movefish(dc, 0);
        else if (turn == 2) movefish(dc, 1);
        else movebubble(dc, turn == 5);
    }
    worst = plan();
    wild = worst > 6 && pace < 4;
    slack = worst > 5 ? 2 : worst > 2 ? 1 : 0;
    for (i = 0; i < runs && repairworst(dc, slack); i++) ;
    ReleaseDC(w, dc);
}

/* Remembers where the window was left, and writes only a change. */
static void saveposition(HWND w)
{
    char buf[12];
    RECT r;

    GetWindowRect(w, &r);
    if (IsIconic(w) || (r.left == savedX && r.top == savedY)) return;
    savedX = r.left;
    savedY = r.top;
    wsprintf(buf, "%d", savedX);
    WritePrivateProfileString(INI_SECTION, "Left", buf, INI_FILE);
    wsprintf(buf, "%d", savedY);
    WritePrivateProfileString(INI_SECTION, "Top", buf, INI_FILE);
}

static void stopdrag(HWND w)
{
    if (!dragging) return;
    dragging = 0;
    if (GetCapture() == w) ReleaseCapture();
    saveposition(w);
}

/* Follows the pointer while the title bar is held, inside the screen. A move copies the
   whole window, so the next one waits until half as much time has passed for the rest. */
static void follow(HWND w, RECT *r)
{
    POINT p;
    DWORD start;
    int x, y, ww = r->right - r->left, hh = r->bottom - r->top;

    if (!dragging) return;
    if (GetCapture() != w) {
        dragging = 0;
        return;
    }
    start = GetTickCount();
    if (start < nextMove) return;
    GetCursorPos(&p);
    x = bound(p.x - offsetX, 0, GetSystemMetrics(SM_CXSCREEN) - ww);
    y = bound(p.y - offsetY, 0, GetSystemMetrics(SM_CYSCREEN) - hh);
    if (x == r->left && y == r->top) return;
    MoveWindow(w, x, y, ww, hh, TRUE);
    r->left = x;
    nextMove = GetTickCount();
    nextMove += (nextMove - start) / 2;
}

/* One step of everything. The water feels the window's own speed-ups and stops. */
static void tick(HWND w)
{
    RECT r;
    DWORD now = GetTickCount(), dt;
    int v, a;

    GetWindowRect(w, &r);
    if (!ready) {
        lastX = r.left;
        lastTick = now - TICK_MS;
        ready = 1;
    }
    follow(w, &r);
    dt = now - lastTick;
    if (dt > 250L) speed = 0;
    if (dt < 32L) dt = 32L;
    if (dt > 200L) dt = 200L;
    v = bound((int)((long)bound(r.left - lastX, -120, 120) * TICK_MS / (long)dt), -24, 24);
    a = bound(v - speed, -24, 24);
    speed = v;
    lastX = r.left;
    lastTick = now;
    step(a);
    if (!IsIconic(w)) animate(w);
}

/* The tank sleeps while it is an icon or another window is in use. */
static void run(HWND w, int on)
{
    if (on && !running) {
        running = SetTimer(w, TIMER_ID, TICK_MS, NULL) != 0;
        ready = 0;
    } else if (!on && running) {
        KillTimer(w, TIMER_ID);
        running = 0;
    }
}

/* A poke above the surface pushes it down, one below lifts it. A poked duck dives. */
static void poke(int x, int y, int click)
{
    int cell = bound(x / cu, 0, ncell - 1);

    if (click && underduck(cell) && y < duckLevel + 8 && y > duckLevel - DUCK_LINE) startdive();
    else splash(cell, y < level[cell] ? 96 : -96);
}

static void key(WPARAM k)
{
    switch (k) {
    case VK_LEFT:  tilt(-1); break;
    case VK_RIGHT: tilt(1); break;
    case VK_SPACE: kick(random(SAMPLES), 120); break;
    case 'D':      startdive(); break;
    }
}

LONG FAR PASCAL WndProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    PAINTSTRUCT ps;
    HMENU sys;
    DWORD start;
    POINT p;
    RECT r;

    switch (m) {
    case WM_CREATE:
        if (!maketank(w)) {
            freeall();
            return -1L;
        }
        sys = GetSystemMenu(w, FALSE);
        DeleteMenu(sys, SC_SIZE, MF_BYCOMMAND);
        DeleteMenu(sys, SC_MAXIMIZE, MF_BYCOMMAND);
        AppendMenu(sys, MF_SEPARATOR, 0, NULL);
        AppendMenu(sys, MF_STRING, IDM_ABOUT, "&About Slosh...");
        return 0;
    case WM_SYSCOMMAND:
        if (wp == IDM_ABOUT) {
            MessageBox(w, "Drag the title bar to shake the tank.\n"
                          "Click or stir the water. Click the duck.\n\n"
                          "Left and Right push, Space drops\na pebble, D sends the duck diving.",
                       "Slosh", MB_OK);
            return 0;
        }
        break;
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED) run(w, 0);
        else if (GetActiveWindow() == w) run(w, 1);
        break;
    case WM_ACTIVATE:
        if (!wp) {
            stopdrag(w);
            stirring = 0;
        }
        run(w, wp && !IsIconic(w));
        break;
    case WM_TIMER:
        tick(w);
        return 0;
    case WM_NCLBUTTONDOWN:
        if (wp == HTCAPTION) {
            SetActiveWindow(w);
            GetCursorPos(&p);
            GetWindowRect(w, &r);
            offsetX = p.x - r.left;
            offsetY = p.y - r.top;
            dragging = 1;
            nextMove = 0;
            SetCapture(w);
            return 0;
        }
        break;
    case WM_LBUTTONDOWN:
        SetCapture(w);
        stirring = 1;
        poke(LOWORD(lp), HIWORD(lp), 1);
        return 0;
    case WM_MOUSEMOVE:
        /* The mouse comes before the timer, so a busy mouse has to keep the time too. */
        if ((dragging || stirring) && GetTickCount() - lastTick >= TICK_MS) {
            if (stirring) poke(bound((int)LOWORD(lp), 0, cw), (int)HIWORD(lp), 0);
            tick(w);
        }
        return 0;
    case WM_LBUTTONUP:
        if (dragging) {
            nextMove = 0;
            tick(w);
        }
        stopdrag(w);
        if (stirring && GetCapture() == w) ReleaseCapture();
        stirring = 0;
        return 0;
    case WM_CANCELMODE:
        stopdrag(w);
        stirring = 0;
        break;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) stopdrag(w);
        else key(wp);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        if (IsIconic(w)) break;
        BeginPaint(w, &ps);
        start = GetTickCount();
        if (duckCell == NOWHERE) moveduck(ps.hdc);
        repaint(ps.hdc, &ps.rcPaint);
        /* The first full picture shows how fast this machine draws. */
        if (!measured) {
            measured = 1;
            start = GetTickCount() - start;
            pace = start < 100L ? 12 : bound((int)(1600L / start), 2, 12);
        }
        EndPaint(w, &ps);
        return 0;
    case WM_DESTROY:
        stopdrag(w);
        saveposition(w);
        run(w, 0);
        freeall();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(w, m, wp, lp);
}

int PASCAL WinMain(HINSTANCE hInstance, HINSTANCE prev, LPSTR cmd, int show)
{
    WNDCLASS wc;
    HWND w;
    MSG msg;
    int sw, sh, ww, hh, x, y;

    inst = hInstance;
    if (!prev) {
        wc.style = 0;
        wc.lpfnWndProc = WndProc;
        wc.cbClsExtra = 0;
        wc.cbWndExtra = 0;
        wc.hInstance = hInstance;
        wc.hIcon = LoadIcon(hInstance, "SLOSH");
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszMenuName = NULL;
        wc.lpszClassName = "TandySlosh";
        if (!RegisterClass(&wc)) return 1;
    }
    sw = GetSystemMetrics(SM_CXSCREEN);
    sh = GetSystemMetrics(SM_CYSCREEN);
    ww = sw < 240 ? 128 : sw < 480 ? 200 : 400;
    hh = 140;
    x = GetPrivateProfileInt(INI_SECTION, "Left", (sw - ww) / 2, INI_FILE);
    y = GetPrivateProfileInt(INI_SECTION, "Top", (sh - hh) / 2, INI_FILE);
    savedX = x = bound(x, 0, sw - ww);
    savedY = y = bound(y, 0, sh - hh);
    w = CreateWindow("TandySlosh", "Slosh", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_BORDER,
                     x, y, ww, hh, NULL, NULL, hInstance, NULL);
    if (!w) {
        MessageBox(NULL, "Slosh needs more memory. Close a program and try again.", "Slosh", MB_OK);
        return 2;
    }
    ShowWindow(w, show);
    UpdateWindow(w);
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return msg.wParam;
}
