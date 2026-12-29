/* XTEyes 2.0: two eyes for Windows 3.0 on an 8088. The iris glides after the
 * pointer, the eyes blink, wink, cross, droop and nap. Original Win16 code,
 * inspired by xeyes and WinEyes (no WinEyes code or artwork is used).
 *
 * How it stays cheap: everything that repeats is drawn once, when the program
 * starts or the iris color changes. There is an open picture, three lid pictures
 * (quarter, half with the pupils down, closed) and two iris tiles (normal and
 * small pupil). A tile holds the iris and a margin of white, so moving the iris
 * is one BitBlt: the margin wipes out the old iris, and the travel is limited so
 * that the margin never touches the outline. The eyes take turns: a tick draws
 * one eye at most, and a lid coming down copies only the rows that change. A
 * still pointer costs nothing. The timer runs every 60 ms and stops while the
 * window is minimized. */
#define WINVER 0x0300
#include <windows.h>
#include "XTEYES.H"
#include "XTGEOM.H"
#include "BOX.H"

#define TIMER_ID        1
#define TICK_MS         55      /* one clock tick. Windows 3.0 rounds up: 60 would be 110 */
#define DROOP_TICKS     1100    /* 60 s without pointer movement: the lids droop */
#define SLEEP_TICKS     2200    /* 120 s: eyes closed, a small z now and then */
#define RACE_PX         90      /* pointer travel in one tick that startles */
#define STARTLE_TICKS   16      /* small pupils */
#define WAKE_TICKS      20      /* wide open for a moment after a nap */
#define CROSS_TICKS     33      /* about 2 s of crossed eyes */
#define GAZE_TICKS      40      /* keyboard gaze lasts about 2.4 s */
#define BLINK_MIN       67      /* 4 s */
#define BLINK_SPAN      84      /* up to 9 s in all */
#define DOUBLE_GAP      5       /* ticks between the two blinks of a double */
#define Z_EVERY         50      /* ticks between little z's while asleep */
#define Z_RISE          8       /* steps a z takes to rise and fade */
#define Z_STEP          4       /* ticks between two of its steps */
#define WINK_HOLD       3       /* turns a wink stays shut, on top of a blink's one */
#define Z_W             7       /* width of the z beside the right eye */
#define CAPTION_PAD     8       /* rows above and below the eyes */

/* What an eye shows: its lid level. */
#define LV_OPEN         0
#define LV_Q            1       /* quarter closed, pupil centered (blinks) */
#define LV_H            2       /* half closed, pupils down (droop) */
#define LV_C            3       /* closed, with lashes (sleep and blinks) */

/* The pictures kept in memory, one memory DC each. */
#define P_OPEN          0
#define P_Q             1
#define P_H             2
#define P_C             3
#define P_TN            4       /* iris tile, normal pupil */
#define P_TS            5       /* iris tile, small pupil */
#define NPIC            6

#define ROP_AND         0x008800C6L     /* SRCAND */
#define ROP_PAINT       0x00EE0086L     /* SRCPAINT */

/* A blink passes through these levels, one per turn of the eye. */
#define BLINK_STEPS     3
static const int blinkSeq[BLINK_STEPS] = {LV_Q, LV_C, LV_OPEN};
static const int levelPic[4] = {P_OPEN, P_Q, P_H, P_C};

/* Iris and rim colors per palette class (0: 16 colors, 1: 320x4, 2: 640x4 and
 * 640x2), and per iris choice. Each is mapped to the nearest color the screen has.
 * In two colors the iris is a 50% dither. The 640 screens dither the lids too. */
static const COLORREF irisTab[3][3] = {
    {RGB(85, 85, 255), RGB(0, 170, 0), RGB(170, 85, 0)},
    {RGB(0, 255, 255), RGB(255, 0, 255), RGB(255, 255, 255)},
    {RGB(0, 255, 0), RGB(0, 255, 0), RGB(255, 0, 0)}};
static const COLORREF rimTab[3][3] = {
    {RGB(0, 0, 170), RGB(85, 85, 85), RGB(85, 85, 85)},
    {RGB(0, 0, 0), RGB(0, 0, 0), RGB(0, 0, 0)},
    {RGB(0, 0, 0), RGB(0, 0, 0), RGB(0, 0, 0)}};
/* The eyelids go with the iris: aqua over blue, bright green over green (a frog),
 * and pink over brown. */
static const COLORREF lidTab[3][3] = {
    {RGB(0, 170, 170), RGB(85, 255, 85), RGB(255, 85, 85)},
    {RGB(255, 0, 255), RGB(0, 255, 255), RGB(0, 255, 255)},
    {RGB(255, 0, 0), RGB(0, 255, 0), RGB(0, 255, 0)}};

static HINSTANCE hInst;
static XGEOM g;                 /* sizes and travel of the sheet in use */
static int setNo;               /* 0 for 160, 1 for 320, 2 for 640 */
static int iris;                /* 0 blue, 1 green, 2 brown */
static int palClass;            /* palette class, see irisTab */
static int dither;              /* two colors: the iris is a dither */
static COLORREF irisC, rimC, lidC;
static int ox, oy;              /* where the eyes start in the client area */
static int ready;               /* pictures built: drawing is possible */
static int active = 1;          /* blinks and little z's pause when inactive */
static int timerOn;
static HDC winDC, sheetDC, pdc[NPIC];
static HBITMAP sheetBm, sheetDef, pbm[NPIC], pdef[NPIC];
static int shown[2], tileOn[2], dX[2], dY[2], dSmall[2];
static int pupX[2], pupY[2], blinkPh[2], hold[2];
static int wx, wy, savedX, savedY;
static POINT lastPt;
static unsigned seed;
static unsigned long tickNo;
static int idle, napping, asleep, small, restLevel;
static int startle, wakeTicks, crossTicks, gazeTicks, gazeX, gazeY;
static int blinkWait, doubleNext;
static int zRow = -1, zWait, zDrawn, zPrev;

static void SetIris(HWND w, int k);
static void SetNap(void);

static int Abs(int v) { return v < 0 ? -v : v; }
static int Min(int a, int b) { return a < b ? a : b; }
static int Max(int a, int b) { return a > b ? a : b; }
static int EyeX(int i) { return ox + i * (g.ew + g.gap); }

/* L1 normalization keeps the pupil inside a diamond, without sqrt or floating
 * point. Clamp before arithmetic: all intermediate products fit signed 16 bits. */
static int offset(int delta, int other, int radius) {
    int a, b;
    if (delta > 512) delta = 512;
    if (delta < -512) delta = -512;
    if (other > 512) other = 512;
    if (other < -512) other = -512;
    a = Abs(delta);
    b = Abs(other);
    return delta * radius / (a + b + 24);
}

/* Moves cur toward goal by at most max. */
static int Step(int cur, int goal, int max) {
    if (goal > cur + max) return cur + max;
    if (goal < cur - max) return cur - max;
    return goal;
}

static int Rand(int n) {
    seed = seed * 25173u + 13849u;
    return (int)((seed >> 4) % (unsigned)n);
}

/* ---- Pictures ------------------------------------------------------------ */

/* The sheet is chosen by screen width alone; color depth only picks the colors. */
static int SetFor(void) {
    HDC dc;
    int sw, colors;
    sw = GetSystemMetrics(SM_CXSCREEN);
    dc = GetDC(NULL);
    colors = GetDeviceCaps(dc, NUMCOLORS);
    ReleaseDC(NULL, dc);
    dither = colors == 2;
    palClass = colors == 4 ? (sw >= 640 ? 2 : 1) : (colors == 2 ? 2 : 0);
    if (sw < 240) return 0;
    if (sw < 480) return 1;
    return 2;
}

/* The client area is the two eyes with a margin, but never narrower than the caption
 * needs (the 160 screen). */
static void WindowSize(int s, int *cx, int *cy) {
    RECT r;
    int cw = 2 * geom[s].ew + geom[s].gap + 2 * geom[s].pad;
    SetRect(&r, 0, 0, Max(cw, geom[s].minCw), geom[s].eh + 2 * CAPTION_PAD);
    AdjustWindowRect(&r, WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    *cx = r.right - r.left;
    *cy = r.bottom - r.top;
}

/* A true monochrome copy of a one-plane bitmap: LoadBitmap may return a color
 * bitmap, and then the text and background colors would have no effect. */
static HBITMAP LoadMono(LPCSTR name) {
    HDC scr, a = NULL, b = NULL;
    HBITMAP from = NULL, to = NULL, oa, ob;
    BITMAP bm;
    scr = GetDC(NULL);
    a = CreateCompatibleDC(scr);
    b = CreateCompatibleDC(NULL);
    ReleaseDC(NULL, scr);
    from = LoadBitmap(hInst, name);
    if (!a || !b || !from || !GetObject(from, sizeof(BITMAP), &bm)) goto fail;
    to = CreateBitmap(bm.bmWidth, bm.bmHeight, 1, 1, NULL);
    if (!to) goto fail;
    oa = SelectObject(a, from);
    ob = SelectObject(b, to);
    SetBkColor(a, RGB(255, 255, 255));
    BitBlt(b, 0, 0, bm.bmWidth, bm.bmHeight, a, 0, 0, SRCCOPY);
    SelectObject(a, oa);
    SelectObject(b, ob);
    DeleteObject(from);
    DeleteDC(a);
    DeleteDC(b);
    return to;
fail:
    if (to) DeleteObject(to);
    if (from) DeleteObject(from);
    if (a) DeleteDC(a);
    if (b) DeleteDC(b);
    return NULL;
}

/* Picks the iris, rim and lid colors for this screen and the chosen iris. */
static void PickColors(void) {
    HDC dc = GetDC(NULL);
    irisC = GetNearestColor(dc, irisTab[palClass][iris]);
    rimC = GetNearestColor(dc, rimTab[palClass][iris]);
    lidC = dither ? RGB(255, 255, 255) : GetNearestColor(dc, lidTab[palClass][iris]);
    ReleaseDC(NULL, dc);
}

static void FreeArt(void) {
    int p;
    for (p = 0; p < NPIC; p++) {
        if (pdc[p]) {
            if (pdef[p]) SelectObject(pdc[p], pdef[p]);
            DeleteDC(pdc[p]);
        }
        if (pbm[p]) DeleteObject(pbm[p]);
        pdc[p] = NULL;
        pbm[p] = NULL;
        pdef[p] = NULL;
    }
    if (sheetDC) {
        if (sheetDef) SelectObject(sheetDC, sheetDef);
        DeleteDC(sheetDC);
    }
    if (sheetBm) DeleteObject(sheetBm);
    sheetDC = NULL;
    sheetBm = NULL;
    sheetDef = NULL;
    ready = 0;
}

/* One mask of the sheet, drawn into dst. The mask's 1 bits take the background
 * color and its 0 bits the text color, so a mask colors a picture by itself. */
static void Mask(HDC dst, int x, int y, int w, int h, int slot, COLORREF bk,
                 COLORREF text, DWORD rop) {
    SetBkColor(dst, bk);
    SetTextColor(dst, text);
    BitBlt(dst, x, y, w, h, sheetDC, 0, g.slot[slot], rop);
}

/* The iris tile: white margin, rim, iris (or its dither), black pupil, white glint. */
static void BuildTile(int p, int smallPupil) {
    HDC d = pdc[p];
    int pupil = smallPupil ? SL_PS : SL_PD;
    int glint = smallPupil ? SL_GS : SL_GL;
    Mask(d, 0, 0, g.tw, g.th, SL_OD, rimC, RGB(255, 255, 255), SRCCOPY);
    Mask(d, 0, 0, g.tw, g.th, SL_IN0, RGB(255, 255, 255), RGB(0, 0, 0), ROP_AND);
    if (dither) {
        Mask(d, 0, 0, g.tw, g.th, SL_IND, RGB(255, 255, 255), RGB(0, 0, 0), ROP_PAINT);
    } else {
        Mask(d, 0, 0, g.tw, g.th, SL_IN, irisC, RGB(0, 0, 0), ROP_PAINT);
    }
    Mask(d, 0, 0, g.tw, g.th, pupil, RGB(255, 255, 255), RGB(0, 0, 0), ROP_AND);
    Mask(d, 0, 0, g.tw, g.th, glint, RGB(255, 255, 255), RGB(0, 0, 0), ROP_PAINT);
}

/* Copies the normal iris tile into a lid picture, below the lid's lowest row (clip).
 * dy moves the iris: 0 for centered, g.ty for pupils down. */
static void BakeTile(int p, int dy, int clip) {
    int y0 = g.toy + dy;
    int skip = clip - y0;
    if (skip < 0) skip = 0;
    if (skip >= g.th) return;
    BitBlt(pdc[p], g.tox, y0 + skip, g.tw, g.th - skip, pdc[P_TN], 0, skip, SRCCOPY);
}

/* A lid picture: the open eye, the lid filled, then the iris under it when it shows. */
static void BuildLid(int p, int ln, int lf, int dy, int bake, int clip) {
    HDC d = pdc[p];
    BitBlt(d, 0, 0, g.ew, g.eh, pdc[P_OPEN], 0, 0, SRCCOPY);
    Mask(d, 0, 0, g.ew, g.eh, ln, RGB(255, 255, 255), RGB(0, 0, 0), ROP_AND);
    Mask(d, 0, 0, g.ew, g.eh, lf, lidC, RGB(0, 0, 0), ROP_PAINT);
    if (bake) BakeTile(p, dy, clip);
}

/* Builds every picture for the current colors. About thirty GDI calls, once. */
static void BuildAll(void) {
    Mask(pdc[P_OPEN], 0, 0, g.ew, g.eh, SL_EO, RGB(255, 255, 255), RGB(0, 0, 0), SRCCOPY);
    BuildTile(P_TN, 0);
    BuildTile(P_TS, 1);
    BuildLid(P_Q, SL_LNQ, SL_LFQ, 0, 0, 0);
    BuildLid(P_H, SL_LNH, SL_LFH, g.ty, 1, g.clipH);
    BuildLid(P_C, SL_LNC, SL_LFC, 0, 0, 0);
    Mask(pdc[P_C], 0, 0, g.ew, g.eh, SL_LAC, RGB(255, 255, 255), RGB(0, 0, 0), ROP_AND);
}

static int LoadArt(int s) {
    HDC scr;
    int p, ok = 1;
    FreeArt();
    g = geom[s];
    setNo = s;
    PickColors();
    sheetDC = CreateCompatibleDC(NULL);
    sheetBm = LoadMono(MAKEINTRESOURCE(g.colId));
    if (!sheetDC || !sheetBm) {
        FreeArt();
        return 0;
    }
    sheetDef = SelectObject(sheetDC, sheetBm);
    scr = GetDC(NULL);
    for (p = 0; p < NPIC; p++) {
        int w = p >= P_TN ? g.tw : g.ew;
        int h = p >= P_TN ? g.th : g.eh;
        pdc[p] = CreateCompatibleDC(scr);
        pbm[p] = CreateCompatibleBitmap(scr, w, h);
        if (!pdc[p] || !pbm[p]) {
            ok = 0;
        } else {
            pdef[p] = SelectObject(pdc[p], pbm[p]);
        }
    }
    ReleaseDC(NULL, scr);
    if (!ok) {
        FreeArt();
        return 0;
    }
    BuildAll();
    ready = 1;
    return 1;
}

/* ---- Drawing ----------------------------------------------------------- */

/* Rows from..to of a picture, at its eye. */
static void ShowRows(int i, int p, int from, int to) {
    BitBlt(winDC, EyeX(i), oy + from, g.ew, to - from, pdc[p], 0, from, SRCCOPY);
}

/* The iris at the pupil's place. Its white margin wipes the old iris (the travel
 * step never exceeds the margin), so no separate erase is needed. */
static void ShowTile(int i) {
    int p = small ? P_TS : P_TN;
    BitBlt(winDC, EyeX(i) + g.tox + pupX[i], oy + g.toy + pupY[i], g.tw, g.th,
           pdc[p], 0, 0, SRCCOPY);
    dX[i] = pupX[i];
    dY[i] = pupY[i];
    dSmall[i] = small;
    tileOn[i] = 1;
}

/* Sets an eye's lid level. The quarter lid only covers the top rows and leaves the
 * iris alone; the closed lid is the same as the quarter lid above topQ. An open eye
 * gets its iris too. */
static void SetLevel(int i, int lv) {
    int from = lv == LV_C && shown[i] == LV_Q ? g.topQ : 0;
    shown[i] = lv;
    ShowRows(i, levelPic[lv], from, lv == LV_Q ? g.clipQ : g.eh);
    if (lv != LV_Q) tileOn[i] = 0;
    if (lv == LV_OPEN) ShowTile(i);
}

/* Repaints both eyes from their current state (after a color change or paint). */
static void RedrawEyes(void) {
    int i;
    for (i = 0; i < 2; i++) {
        SetLevel(i, shown[i] == LV_Q ? LV_OPEN : shown[i]);
    }
}

/* The little z of a sleeper: drawn on white, erased on the next step. */
static void DrawZ(int y, int show) {
    RECT r;
    int zx = EyeX(1) + g.ew + 2;
    if (zDrawn) {
        SetRect(&r, zx, zPrev, zx + Z_W, zPrev + 10);
        FillRect(winDC, &r, GetStockObject(WHITE_BRUSH));
    }
    if (show) {
        SetBkMode(winDC, TRANSPARENT);
        TextOut(winDC, zx, y, "z", 1);
    }
    zDrawn = show;
    zPrev = y;
}

/* ---- Behaviour --------------------------------------------------------- */

/* Pupil goal in tile travel: follow the pointer, or cross, or gaze. */
static void Goal(POINT pt, int i, int *gx, int *gy) {
    int dx, dy;
    if (gazeTicks > 0) {
        *gx = gazeX * g.tx;
        *gy = gazeY * g.ty;
        return;
    }
    if (crossTicks > 0) {
        *gx = i == 0 ? g.tx : -g.tx;
        *gy = 0;
        return;
    }
    dx = pt.x - (EyeX(i) + g.ew / 2);
    dy = pt.y - (oy + g.eh / 2);
    *gx = offset(dx, dy, g.tx);
    *gy = offset(dy, dx, g.ty);
}

/* Starts a blink for both eyes now and then, sometimes a double. */
static void BlinkStep(void) {
    if (blinkWait > 0) blinkWait--;
    if (blinkWait == 0 && !asleep && startle == 0 && wakeTicks == 0) {
        blinkPh[0] = 0;
        blinkPh[1] = 0;
        if (doubleNext) {
            doubleNext = 0;
            blinkWait = BLINK_MIN + Rand(BLINK_SPAN);
        } else if (Rand(4) == 0) {
            doubleNext = 1;
            blinkWait = DOUBLE_GAP;
        } else {
            blinkWait = BLINK_MIN + Rand(BLINK_SPAN);
        }
    }
}

/* The level an eye should show on its turn: the next step of a blink, or the rest.
 * Looking up, the iris is where the quarter lid would be, so that step is left out. */
static int WantLevel(int i) {
    int lv;
    if (blinkPh[i] >= 0) {
        lv = blinkSeq[blinkPh[i]];
        if (lv == LV_Q && (shown[i] != LV_OPEN || g.toy + dY[i] < g.clipQ))
            lv = blinkSeq[++blinkPh[i]];
        if (lv == LV_C && hold[i] > 0) hold[i]--;
        else if (++blinkPh[i] >= BLINK_STEPS) blinkPh[i] = -1;
        return lv;
    }
    return restLevel;
}

/* A small z rises now and then while the eyes are closed for the night. */
static void ZStep(void) {
    if (!asleep) {
        if (zDrawn) DrawZ(0, 0);
        zRow = -1;
        zWait = Z_EVERY / 2;
        return;
    }
    if (zRow < 0) {
        if (--zWait > 0) return;
        zRow = 0;
        zWait = Z_EVERY;
    } else {
        if (tickNo % Z_STEP) return;
        zRow++;
    }
    if (zRow > Z_RISE) {
        DrawZ(0, 0);
        zRow = -1;
        return;
    }
    DrawZ(oy + g.eh / 2 - zRow * 2, 1);
}

/* One 55 ms tick. The eyes take turns, and an eye is drawn only if it changed. */
static void Tick(HWND w) {
    POINT pt;
    int was, turn, lv, gx, gy;
    if (!ready || IsIconic(w) || !IsWindowVisible(w)) return;
    GetCursorPos(&pt);
    ScreenToClient(w, &pt);
    if (pt.x != lastPt.x || pt.y != lastPt.y) {
        if (Abs(pt.x - lastPt.x) + Abs(pt.y - lastPt.y) > RACE_PX) startle = STARTLE_TICKS;
        lastPt = pt;
        idle = 0;
        napping = 0;
    } else if (idle < 30000) {
        idle++;
    }
    was = asleep;
    asleep = napping || idle >= SLEEP_TICKS;
    if (was && !asleep) wakeTicks = WAKE_TICKS;
    if (asleep) {
        blinkPh[0] = -1;
        blinkPh[1] = -1;
    }
    if (active) {
        BlinkStep();
        ZStep();
    }
    small = startle > 0 || wakeTicks > 0;
    if (asleep) {
        restLevel = LV_C;
    } else if (startle > 0 || wakeTicks > 0) {
        restLevel = LV_OPEN;
    } else {
        restLevel = idle >= DROOP_TICKS ? LV_H : LV_OPEN;
    }
    turn = (int)(tickNo & 1);
    tickNo++;
    lv = WantLevel(turn);
    if (!asleep && lv == LV_OPEN) {
        Goal(pt, turn, &gx, &gy);
        pupX[turn] = Step(pupX[turn], gx, g.mx);
        pupY[turn] = Step(pupY[turn], gy, g.my);
    }
    if (lv != shown[turn]) {
        SetLevel(turn, lv);
    } else if (lv == LV_OPEN && (!tileOn[turn] || pupX[turn] != dX[turn] ||
                                 pupY[turn] != dY[turn] || small != dSmall[turn])) {
        ShowTile(turn);
    }
    if (startle > 0) startle--;
    if (wakeTicks > 0) wakeTicks--;
    if (crossTicks > 0) crossTicks--;
    if (gazeTicks > 0) gazeTicks--;
}

static void WakeUp(void) {
    napping = 0;
    idle = 0;
}

static void Wink(int i) {
    blinkPh[i] = 0;
    hold[i] = WINK_HOLD;
}

/* Click an eye to wink it, click between the eyes to cross them, right-click to blink. */
static void Click(int x, int y, int right) {
    int i, hit = -1;
    WakeUp();
    if (right) {
        blinkPh[0] = 0;
        blinkPh[1] = 0;
        return;
    }
    for (i = 0; i < 2; i++) {
        if (x >= EyeX(i) && x < EyeX(i) + g.ew && y >= oy && y < oy + g.eh) hit = i;
    }
    if (hit >= 0) {
        Wink(hit);
        return;
    }
    if (x >= EyeX(0) + g.ew && x < EyeX(1)) crossTicks = CROSS_TICKS;
}

static void Key(HWND w, int vk) {
    switch (vk) {
    case VK_LEFT:  gazeX = -1; gazeY = 0;  gazeTicks = GAZE_TICKS; break;
    case VK_RIGHT: gazeX = 1;  gazeY = 0;  gazeTicks = GAZE_TICKS; break;
    case VK_UP:    gazeX = 0;  gazeY = -1; gazeTicks = GAZE_TICKS; break;
    case VK_DOWN:  gazeX = 0;  gazeY = 1;  gazeTicks = GAZE_TICKS; break;
    case VK_ESCAPE:
        WakeUp();
        crossTicks = 0;
        gazeTicks = 0;
        break;
    case VK_SPACE:
    case 'B':
        blinkPh[0] = 0;
        blinkPh[1] = 0;
        break;
    case 'L': Wink(0); break;
    case 'R': Wink(1); break;
    case 'C': crossTicks = CROSS_TICKS; break;
    case 'N': napping = 1; break;
    case 'I': SetIris(w, (iris + 1) % 3); break;
    }
}

/* ---- Settings and menu ------------------------------------------------- */

static void LoadSettings(void) {
    iris = GetPrivateProfileInt(INI_APP, "Iris", 0, INI_FILE);
    if (iris < 0 || iris > 2) iris = 0;
    wx = GetPrivateProfileInt(INI_APP, "X", 4, INI_FILE);
    wy = GetPrivateProfileInt(INI_APP, "Y", 24, INI_FILE);
    savedX = wx;
    savedY = wy;
}

/* The position is written once, when the program ends, and only if it moved. */
static void SavePosition(void) {
    char buf[8];
    if (wx == savedX && wy == savedY) return;
    wsprintf(buf, "%d", wx);
    WritePrivateProfileString(INI_APP, "X", buf, INI_FILE);
    wsprintf(buf, "%d", wy);
    WritePrivateProfileString(INI_APP, "Y", buf, INI_FILE);
}

static void UpdateMenu(HWND w) {
    HMENU sys = GetSystemMenu(w, FALSE);
    CheckMenuItem(sys, IDM_BLUE, MF_BYCOMMAND | (iris == 0 ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(sys, IDM_GREEN, MF_BYCOMMAND | (iris == 1 ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(sys, IDM_BROWN, MF_BYCOMMAND | (iris == 2 ? MF_CHECKED : MF_UNCHECKED));
}

static void AddMenus(HWND w) {
    HMENU sys = GetSystemMenu(w, FALSE);
    /* The window has one size. Without these two the menu fits on 200 lines. */
    DeleteMenu(sys, SC_SIZE, MF_BYCOMMAND);
    DeleteMenu(sys, SC_MAXIMIZE, MF_BYCOMMAND);
    AppendMenu(sys, MF_SEPARATOR, 0, NULL);
    AppendMenu(sys, MF_STRING, IDM_BLUE, "Bl&ue");
    AppendMenu(sys, MF_STRING, IDM_GREEN, "&Green");
    AppendMenu(sys, MF_STRING, IDM_BROWN, "&Brown");
    AppendMenu(sys, MF_STRING, IDM_NAP, "Na&p now");
    AppendMenu(sys, MF_STRING, IDM_ABOUT, "&About XTEyes...");
    UpdateMenu(w);
}

/* A new iris color: the colors are picked again, the pictures rebuilt, the eyes redrawn. */
static void SetIris(HWND w, int k) {
    char buf[8];
    iris = k;
    PickColors();
    if (ready) {
        BuildAll();
        RedrawEyes();
    }
    wsprintf(buf, "%d", k);
    WritePrivateProfileString(INI_APP, "Iris", buf, INI_FILE);
    UpdateMenu(w);
}

static void SetNap(void) {
    napping = 1;
}

static void About(HWND w) {
    box(hInst, w,
        "XTEyes 2.0\nWindows 3.0 / 8088\n\n"
        "Inspired by xeyes and\nWinEyes (Michael Duerr).\n"
        "Original Win16 implementation.\n"
        "MIT license; see LICENSE.TXT.",
        "About", BOX_OK);
}

/* ---- Window procedure -------------------------------------------------- */

long FAR PASCAL WndProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    PAINTSTRUCT ps;
    RECT r, cr;
    switch (m) {
    case WM_CREATE:
        if (!SetTimer(w, TIMER_ID, TICK_MS, NULL)) {
            MessageBox(w, "No timer is free,\nso the eyes\ncannot move.", "XTEyes", MB_OK);
            return -1;
        }
        timerOn = 1;
        winDC = GetDC(w);
        AddMenus(w);
        if (!LoadArt(SetFor())) {
            MessageBox(w, "Not enough memory\nfor the eyes.\nClose some windows.", "XTEyes", MB_OK);
        } else {
            GetClientRect(w, &cr);
            ox = Max(0, (cr.right - (2 * g.ew + g.gap)) / 2);
            oy = Max(0, (cr.bottom - g.eh) / 2);
        }
        GetCursorPos(&lastPt);
        ScreenToClient(w, &lastPt);
        seed = (unsigned)GetTickCount();
        blinkWait = BLINK_MIN + Rand(BLINK_SPAN);
        blinkPh[0] = -1;
        blinkPh[1] = -1;
        return 0;
    case WM_SYSCOMMAND:
        switch (wp & 0xFFF0) {
        case IDM_ABOUT: About(w); return 0;
        case IDM_BLUE: SetIris(w, 0); return 0;
        case IDM_GREEN: SetIris(w, 1); return 0;
        case IDM_BROWN: SetIris(w, 2); return 0;
        case IDM_NAP: SetNap(); return 0;
        }
        break;
    case WM_TIMER:
        Tick(w);
        return 0;
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED && timerOn) {
            KillTimer(w, TIMER_ID);
            timerOn = 0;
        } else if (wp != SIZE_MINIMIZED && !timerOn) {
            timerOn = SetTimer(w, TIMER_ID, TICK_MS, NULL) != 0;
        }
        break;
    case WM_MOVE:
        if (ready) {
            GetWindowRect(w, &r);
            wx = r.left;
            wy = r.top;
            startle = STARTLE_TICKS;
        }
        return 0;
    case WM_ACTIVATE:
        active = LOWORD(wp) != WA_INACTIVE;
        return 0;
    case WM_KEYDOWN:
        Key(w, (int)wp);
        return 0;
    case WM_LBUTTONDOWN:
        Click(LOWORD(lp), HIWORD(lp), 0);
        return 0;
    case WM_RBUTTONDOWN:
        Click(LOWORD(lp), HIWORD(lp), 1);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        /* An iconized window is painted by the class icon: stay out of it. */
        if (IsIconic(w)) return DefWindowProc(w, m, wp, lp);
        BeginPaint(w, &ps);
        FillRect(winDC, &ps.rcPaint, GetStockObject(WHITE_BRUSH));
        if (ready) RedrawEyes();
        zDrawn = 0;
        EndPaint(w, &ps);
        return 0;
    case WM_DESTROY:
        SavePosition();
        if (timerOn) KillTimer(w, TIMER_ID);
        FreeArt();
        ReleaseDC(w, winDC);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(w, m, wp, lp);
}

int PASCAL WinMain(HINSTANCE h, HINSTANCE prev, LPSTR cmd, int show) {
    WNDCLASS wc;
    HWND w;
    MSG msg;
    int s, cx, cy, sw, sh;
    hInst = h;
    LoadSettings();
    if (!prev) {
        wc.style = CS_OWNDC;            /* one DC for the window, kept for the eyes */
        wc.lpfnWndProc = WndProc;
        wc.cbClsExtra = 0;
        wc.cbWndExtra = 0;
        wc.hInstance = h;
        wc.hIcon = LoadIcon(h, "XTEYES");
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = GetStockObject(WHITE_BRUSH);
        wc.lpszMenuName = NULL;
        wc.lpszClassName = "XTEyes";
        if (!RegisterClass(&wc)) return 0;
    }
    s = SetFor();
    WindowSize(s, &cx, &cy);
    sw = GetSystemMetrics(SM_CXSCREEN);
    sh = GetSystemMetrics(SM_CYSCREEN);
    wx = Max(0, Min(wx, sw - cx));
    wy = Max(0, Min(wy, sh - cy));
    w = CreateWindow("XTEyes", "XTEyes", WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                     wx, wy, cx, cy, NULL, NULL, h, NULL);
    if (!w) return 0;
    ShowWindow(w, show);
    UpdateWindow(w);
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return msg.wParam;
}
