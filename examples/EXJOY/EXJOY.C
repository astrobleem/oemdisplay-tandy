/* EXJOY: a Tandy 1000 EX joystick tester for Windows 3.0 real mode.
 *
 * Two fields (Left and Right) show each stick as a round knob, the range it
 * has reached as a dotted box, and the two buttons of each stick as lamps. The raw
 * numbers are loop counts for this machine speed, not degrees.
 *
 * It stays fast on an 8088: the field, labels and frames live in one off-screen
 * picture that is copied with a single BitBlt; a moving knob is composed in a
 * second off-screen picture and copied to the screen once; numbers are redrawn only
 * when they change and about twice a second; and the screen is never repainted
 * in full during play. Polling runs 9 times a second from a 110 ms timer.
 */
#define WINVER 0x0300
#include <windows.h>
#include "JOYCORE.H"
#include "EXJOY.H"
#include "BOX.H"

#define TICK_MS     110     /* about 9 polls a second; Windows timers step by 55 ms */
#define TEXT_EVERY  4       /* numbers are checked every fourth poll (about 2 a second) */
#define TRAIL_EVERY 12       /* the range box is redrawn about once a second */
#define DEAD_RING   10      /* deadzone ring radius, in percent of the field */
#define DESIGN_W    300     /* client width in units (1 unit = 1/320 of the screen) */
#define TIMER_ID    1
#define INI_FILE    "EXJOY.INI"
#define INI_SECTION "Calibration"

#define BTN_H       16

/* A picture and the memory DC that holds it. */
typedef struct {
    HDC dc;
    HBITMAP bm;
    HBITMAP old;
    int width, height;
} PICTURE;

static HINSTANCE instance;
static HWND mainWindow;
static HWND pauseButton, calibrateButton, resetButton;
static HDC winDC;                   /* the window's own DC, kept for the whole run */
static int horz;                    /* screen width: 160, 320 or 640 */
static int colors;                  /* 2, 4 or 16 */
static int digitW;                  /* width of one digit of a readout, in pixels */
static int stacked;                 /* 160 mode: the readouts sit under each field */
static int headY;
static int fieldY;
static int fieldH;
static int lampY, lampDown;         /* first lamp, and how far below it the second one is */
static int readY;
static int btnY;
static int promptY;
static int noticeY;
static int rowH;
static int colX[2];                 /* left edge of each pad's column of lamps and readouts */
static int lampSlot, valOff, labelGap;  /* spacing in the column; set by layoutRows */
static int clientW, clientH, fieldW;    /* in pixels */
static int padX[2];                 /* field left edges: 0 is Left, 1 is Right */
static int knobX[2], knobY[2];      /* knob top-left as it is on screen */
static int lampShown[4];            /* lamp state as it is on screen */
static char shown[2][2][12];        /* readout text as it is on screen */
static char notice[32];
static PICTURE scene, base, knob, lampOn, lampOff;
static HBRUSH trailBrush;           /* light gray on 16 colors, dots on fewer */
static HBRUSH crossBrush;           /* gray on 16 colors, dots on fewer */
static HBITMAP dotBits;
static int shownAny[2];             /* the trail box on screen, per pad */
static int trailDirty[2];           /* the box grew since it was last drawn */
static RECT shownBox[2];
static unsigned char raw[JOY_SAMPLES];
static JOY_SAMPLE sample;
static JOY_CAL cal, calBefore;       /* calBefore: for a canceled calibration */
static JOY_TRAIL trail[2];
static int pos[2][2];               /* field positions 0..100 for X and Y of each pad */
static int demo, held, inactive, wizard, calibrated, ticks;
static unsigned polls;

/* Pad 0 is the Left stick (raw axes 2 and 3, lamp bits 2 and 3);
   pad 1 is the Right stick (raw axes 0 and 1, lamp bits 0 and 1). */
static const int padAxis[2] = {2, 0};
static const int padLampShift[2] = {2, 0};

/* 16 directions at 22.5 degrees, times 1000, for the deadzone ring. */
static const int cosTable[16] = {
    1000, 924, 707, 383, 0, -383, -707, -924, -1000, -924, -707, -383, 0, 383, 707, 924
};
static const int sinTable[16] = {
    0, 383, 707, 924, 1000, 924, 707, 383, 0, -383, -707, -924, -1000, -924, -707, -383
};

static void clearTrail(void);
static int knobLeft(int p, int x);
static int knobTop(int y);
static int lampX(int p, int b);

/* Scale a width in units to pixels: 160 is half, 320 is the same, 640 is double. */
static int units(int u)
{
    return (int)((long)u * horz / 320L);
}

static const char *axisName(int a)
{
    static const char *names[4] = {"RX", "RY", "LX", "LY"};

    return names[a];
}

/* The same axes, for people. */
static const char *axisWords(int a)
{
    static const char *words[4] = {"Right X", "Right Y", "Left X", "Left Y"};

    return words[a];
}

/* ---------- pictures ---------- */

static int pictureMake(PICTURE *p, HDC screen, HBITMAP bm)
{
    BITMAP info;

    p->dc = NULL;
    p->bm = bm;
    p->old = NULL;
    p->width = p->height = 0;
    if (!bm) {
        return 0;
    }
    GetObject(bm, sizeof(BITMAP), (LPSTR)&info);
    p->width = info.bmWidth;
    p->height = info.bmHeight;
    p->dc = CreateCompatibleDC(screen);
    if (!p->dc) {
        return 0;
    }
    p->old = SelectObject(p->dc, bm);
    return 1;
}

static void pictureFree(PICTURE *p)
{
    if (p->dc) {
        SelectObject(p->dc, p->old);
        DeleteDC(p->dc);
    }
    if (p->bm) {
        DeleteObject(p->bm);
    }
    p->dc = NULL;
    p->bm = NULL;
    p->old = NULL;
}

/* One-bit copy of a picture, so colors can be chosen on two-color screens.
   White pixels become 1 (background color); everything else becomes 0 (text color). */
static HBITMAP monoCopy(HBITMAP from)
{
    BITMAP info;
    HBITMAP to;
    HDC a, b;
    HBITMAP oldA, oldB;

    GetObject(from, sizeof(BITMAP), (LPSTR)&info);
    to = CreateBitmap(info.bmWidth, info.bmHeight, 1, 1, NULL);
    if (!to) {
        return NULL;
    }
    a = CreateCompatibleDC(NULL);
    b = CreateCompatibleDC(NULL);
    if (!a || !b) {
        if (a) {
            DeleteDC(a);
        }
        if (b) {
            DeleteDC(b);
        }
        DeleteObject(to);
        return NULL;
    }
    oldA = SelectObject(a, from);
    oldB = SelectObject(b, to);
    SetBkColor(a, RGB(255, 255, 255));
    BitBlt(b, 0, 0, info.bmWidth, info.bmHeight, a, 0, 0, SRCCOPY);
    SelectObject(a, oldA);
    SelectObject(b, oldB);
    DeleteDC(a);
    DeleteDC(b);
    return to;
}

/* Loads a picture from the resources. Two-color screens get a one-bit copy. */
static HBITMAP loadPicture(int id)
{
    HBITMAP bm, mono;

    bm = LoadBitmap(instance, MAKEINTRESOURCE(id));
    if (!bm || colors != 2) {
        return bm;
    }
    mono = monoCopy(bm);
    DeleteObject(bm);
    return mono;
}

/* ---------- drawing helpers ---------- */

static void drawText(HDC dc, int x, int y, int w, char *s)
{
    RECT r;

    r.left = x;
    r.top = y;
    r.right = x + w;
    r.bottom = y + rowH;
    ExtTextOut(dc, x, y, ETO_OPAQUE, &r, s, lstrlen(s), NULL);
}

static void drawRing(HDC dc, int p)
{
    POINT pts[16];
    int rx, ry, cx, cy, i;
    HPEN pen, oldPen;
    HBRUSH oldBrush;

    rx = joy_span(DEAD_RING, fieldW);
    ry = joy_span(DEAD_RING, fieldH);
    cx = padX[p] + fieldW / 2;
    cy = fieldY + fieldH / 2;
    for (i = 0; i < 16; i++) {
        pts[i].x = cx + rx * cosTable[i] / 1000;
        pts[i].y = cy + ry * sinTable[i] / 1000;
    }
    pen = CreatePen(PS_DOT, 0, RGB(0, 0, 0));
    if (!pen) {
        return;
    }
    oldPen = SelectObject(dc, pen);
    oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Polygon(dc, pts, 16);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
}

/* The range reached so far is a box of field positions, drawn as a dotted frame of
   four one-pixel edges. The scene holds the frame, cross-hair and ring without it
   (in base), and the trail is laid on top, so a grown box can restore its old edges
   from base and draw the new ones, with no repaint of the field. */
static RECT trailRect(int p)
{
    RECT r;

    /* One pixel in, so that a full sweep does not paint over the frame. */
    r.left = padX[p] + 1 + joy_to_px(trail[p].left, fieldW - 2);
    r.right = padX[p] + 2 + joy_to_px(trail[p].right, fieldW - 2);
    r.top = fieldY + 1 + joy_to_px(trail[p].top, fieldH - 2);
    r.bottom = fieldY + 2 + joy_to_px(trail[p].bottom, fieldH - 2);
    return r;
}

/* The four one-pixel edges of a box. */
static void edgesOf(RECT *r, RECT edge[4])
{
    int i;

    for (i = 0; i < 4; i++) {
        edge[i] = *r;
    }
    edge[0].bottom = r->top + 1;
    edge[1].top = r->bottom - 1;
    edge[2].right = r->left + 1;
    edge[3].left = r->right - 1;
}

/* Gray dots. The Tandy drivers for 2 and 4 colors have no gray and draw a gray brush in white. */
static HBRUSH dotBrush(void)
{
    static const unsigned short dots[8] = {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55};

    if (!dotBits)
        dotBits = CreateBitmap(8, 8, 1, 1, (LPSTR)dots);
    return dotBits ? CreatePatternBrush(dotBits) : NULL;
}

static void drawField(HDC dc, int p)
{
    RECT r;
    int cx, cy;

    r.left = padX[p];
    r.top = fieldY;
    r.right = padX[p] + fieldW;
    r.bottom = fieldY + fieldH;
    FrameRect(dc, &r, GetStockObject(BLACK_BRUSH));
    cx = padX[p] + fieldW / 2;
    cy = fieldY + fieldH / 2;
    r.left = padX[p] + 1;
    r.right = padX[p] + fieldW - 1;
    r.top = cy;
    r.bottom = cy + 1;
    FillRect(dc, &r, crossBrush);
    r.left = cx;
    r.right = cx + 1;
    r.top = fieldY + 1;
    r.bottom = fieldY + fieldH - 1;
    FillRect(dc, &r, crossBrush);
    if (calibrated) {
        drawRing(dc, p);
    }
}

/* Lays the trail edges of one pad on a DC and remembers the box that is shown. */
static void drawTrailEdges(HDC dc, int p, RECT *box)
{
    RECT edge[4];
    int i;

    edgesOf(box, edge);
    for (i = 0; i < 4; i++) {
        FillRect(dc, &edge[i], trailBrush);
    }
}

/* Everything that does not move: frames, labels and the trail. Built once per layout
   change into the scene picture, which paints are copied from. */
static void buildScene(void)
{
    RECT r, box;
    HDC dc = scene.dc;
    int p;

    r.left = 0;
    r.top = 0;
    r.right = clientW;
    r.bottom = clientH;
    FillRect(dc, &r, GetStockObject(WHITE_BRUSH));
    for (p = 0; p < 2; p++) {
        drawField(dc, p);
        TextOut(dc, padX[p], headY, p ? "Right" : "Left", p ? 5 : 4);
        TextOut(dc, colX[p], readY, "X", 1);
        TextOut(dc, colX[p], readY + rowH, "Y", 1);
        TextOut(dc, lampX(p, 0) + lampOn.width + labelGap, lampY, "1", 1);
        TextOut(dc, lampX(p, 1) + lampOn.width + labelGap, lampY + lampDown, "2", 1);
    }
    BitBlt(base.dc, 0, 0, clientW, clientH, dc, 0, 0, SRCCOPY);
    for (p = 0; p < 2; p++) {
        shownAny[p] = trail[p].any;
        if (trail[p].any) {
            box = trailRect(p);
            shownBox[p] = box;
            drawTrailEdges(dc, p, &box);
        }
    }
}

/* Copies the scene over one field, for a repaint or a change to the field. */
static void fieldInvalid(HWND w, int p)
{
    RECT r;

    r.left = padX[p];
    r.top = fieldY;
    r.right = padX[p] + fieldW;
    r.bottom = fieldY + fieldH;
    InvalidateRect(w, &r, FALSE);
}

/* Lamp 2 stands below lamp 1, or beside it in the 160 mode. */
static int lampX(int p, int b)
{
    return colX[p] + (b ? lampSlot : 0);
}

static void lampPlace(int i, int *x, int *y)
{
    *x = lampX(i / 2, i % 2);
    *y = lampY + (i % 2) * lampDown;
}

static void drawLamp(HDC dc, int i)
{
    int x, y;
    HDC src;

    lampPlace(i, &x, &y);
    src = lampShown[i] ? lampOn.dc : lampOff.dc;
    BitBlt(dc, x, y, lampOn.width, lampOn.height, src, 0, 0, SRCCOPY);
}

static int valueX(int p)
{
    return colX[p] + valOff;
}

static void drawReadout(HDC dc, int p, int axis)
{
    drawText(dc, valueX(p), readY + axis * rowH, units(stacked ? 56 : 34), shown[p][axis]);
}

static void drawNotice(HDC dc)
{
    drawText(dc, padX[0], noticeY, clientW - 2 * padX[0], notice);
}

/* Two full-width lines at the button row. The 160 mode is narrow, so its lines are shorter. */
static void drawPrompt(HDC dc)
{
    char *a, *b;

    if (wizard == 1) {
        a = stacked ? "Let go of sticks," : "Let go of the sticks,";
        b = stacked ? "then press Space." : "then press Space.";
    } else if (wizard == 2) {
        a = stacked ? "Move both sticks" : "Move both sticks around the edges,";
        b = stacked ? "round, then Space." : "then press Space.";
    } else {
        return;
    }
    drawText(dc, padX[0], promptY, clientW - padX[0], a);
    drawText(dc, padX[0], promptY + rowH, clientW - padX[0], b);
}

/* The message line during the wizard, for step 1 or step 2. */
static char *stepNote(int n)
{
    if (stacked) {
        return "Esc cancels";
    }
    return n == 1 ? "Step 1 of 2. Esc cancels." : "Step 2 of 2. Esc cancels.";
}

/* Draws every moving part on top of the scene. Used by paints; play uses the
   narrower updates below. */
static void drawAll(HDC dc)
{
    int p, k, i;

    for (p = 0; p < 2; p++) {
        BitBlt(dc, knobX[p], knobY[p], knob.width, knob.height, knob.dc, 0, 0, SRCCOPY);
        for (k = 0; k < 2; k++) {
            drawReadout(dc, p, k);
        }
    }
    for (i = 0; i < 4; i++) {
        drawLamp(dc, i);
    }
    drawNotice(dc);
    if (wizard) {
        drawPrompt(dc);
    }
}

/* ---------- knob and trail ---------- */

/* Forgets the range box of both pads; the next scene build leaves the trail out. */
static void clearTrail(void)
{
    joy_trail_reset(&trail[0]);
    joy_trail_reset(&trail[1]);
    trailDirty[0] = trailDirty[1] = 0;
}

/* Moves a knob: the old rectangle comes back from the scene (which holds the cross-hair
   and range box), then the knob is blitted at the new place. The knob's own white
   corners match the field, so two calls per move are enough. */
static void moveKnob(HDC screen, int p, int nx, int ny)
{
    BitBlt(screen, knobX[p], knobY[p], knob.width, knob.height,
           scene.dc, knobX[p], knobY[p], SRCCOPY);
    BitBlt(screen, nx, ny, knob.width, knob.height, knob.dc, 0, 0, SRCCOPY);
    knobX[p] = nx;
    knobY[p] = ny;
}

/* Copies one rectangle of the base picture (the field without the trail) to a DC. */
static void restoreFromBase(HDC dc, RECT *r)
{
    BitBlt(dc, r->left, r->top, r->right - r->left, r->bottom - r->top,
           base.dc, r->left, r->top, SRCCOPY);
}

/* Moves the trail box of one pad on screen. The old edges come back from base, the
   new edges are laid into the scene and copied to the screen, and the knob is put
   back on top, so only the edges themselves are touched. */
static void growTrail(HDC screen, int p)
{
    RECT box, edge[4], old[4];
    int i;

    box = trailRect(p);
    if (shownAny[p]) {
        edgesOf(&shownBox[p], old);
        for (i = 0; i < 4; i++) {
            restoreFromBase(scene.dc, &old[i]);
            restoreFromBase(screen, &old[i]);
        }
    }
    drawTrailEdges(scene.dc, p, &box);
    edgesOf(&box, edge);
    for (i = 0; i < 4; i++) {
        BitBlt(screen, edge[i].left, edge[i].top, edge[i].right - edge[i].left,
               edge[i].bottom - edge[i].top, scene.dc, edge[i].left, edge[i].top, SRCCOPY);
    }
    shownBox[p] = box;
    shownAny[p] = 1;
    moveKnob(screen, p, knobX[p], knobY[p]);
}

/* ---------- polling ---------- */

/* Writes a synthetic burst: a triangle sweep on every axis and a slow button pattern. */
static unsigned wave(unsigned s, unsigned span)
{
    unsigned v = s % (2u * span);

    return v < span ? v : 2u * span - v;
}

static void makeDemo(unsigned step)
{
    unsigned t[4], i, a, bits, ph = step % 340u;

    t[0] = wave(ph * 3u, 511u);
    t[1] = wave(ph * 3u + 170u, 511u);
    t[2] = wave(ph * 3u + 85u, 511u);
    t[3] = wave(ph * 3u + 255u, 511u);
    if (wizard == 1) {                      /* "Let go of the sticks" */
        t[0] = t[1] = t[2] = t[3] = 256u;
    }
    bits = 0xf0;
    if ((step / 40u) & 1u) {
        bits &= ~0x10u;
    }
    if ((step / 60u) & 1u) {
        bits &= ~0x20u;
    }
    if ((step / 50u) & 1u) {
        bits &= ~0x40u;
    }
    if ((step / 70u) & 1u) {
        bits &= ~0x80u;
    }
    for (i = 0; i < JOY_SAMPLES; i++) {
        raw[i] = (unsigned char)bits;
        for (a = 0; a < 4; a++) {
            if (i < t[a]) {
                raw[i] |= (unsigned char)(1u << a);
            }
        }
    }
}

static void poll(void)
{
    if (demo) {
        makeDemo(polls);
    } else {
        joy_capture(raw);
    }
    joy_decode(raw, JOY_SAMPLES, &sample);
    if (wizard == 2) {
        joy_track(&cal, &sample);
    }
    polls++;
}

/* Position of one field from the latest sample; timeouts sit in the middle. */
static void readPositions(void)
{
    int p, k, a;

    for (p = 0; p < 2; p++) {
        for (k = 0; k < 2; k++) {
            a = padAxis[p] + k;
            pos[p][k] = joy_pos(&cal, a, sample.axis[a]);
        }
    }
}

/* True for a three-digit count such as "042". */
static int isCount(char *s)
{
    return lstrlen(s) == 3 && s[0] >= '0' && s[0] <= '9' && s[1] >= '0' && s[1] <= '9'
           && s[2] >= '0' && s[2] <= '9';
}

/* Redraws a changed number as one opaque cell that is just wide enough for three digits.
   The word for a silent axis is drawn whole in the same place. */
static void updateValue(HDC dc, int p, int k, char *text)
{
    char *old = shown[p][k];
    int x, y;
    RECT r;

    lstrcpy(old, text);
    if (!isCount(text)) {
        drawReadout(dc, p, k);
        return;
    }
    x = valueX(p);
    y = readY + k * rowH;
    r.left = x;
    r.top = y;
    r.right = x + 3 * digitW;
    r.bottom = y + rowH;
    ExtTextOut(dc, x, y, ETO_OPAQUE, &r, text, 3, NULL);
}

/* Numbers are checked every few polls; only the digits that changed are drawn. */
static void updateReadouts(HDC dc)
{
    char text[12];
    int p, k, a;

    for (p = 0; p < 2; p++) {
        for (k = 0; k < 2; k++) {
            a = padAxis[p] + k;
            if (sample.timeout & (1u << a)) {
                lstrcpy(text, "none");
            } else {
                wsprintf(text, "%03u", sample.axis[a]);
            }
            if (lstrcmp(text, shown[p][k]) != 0) {
                updateValue(dc, p, k, text);
            }
        }
    }
}

static void updateLamps(HDC dc)
{
    int i, p, b, on;

    for (i = 0; i < 4; i++) {
        p = i / 2;
        b = i % 2;
        on = (sample.buttons >> (padLampShift[p] + b)) & 1;
        if (on != lampShown[i]) {
            lampShown[i] = on;
            drawLamp(dc, i);
        }
    }
}

static void tick(void)
{
    int p, nx, ny, turn;

    if (held || inactive || IsIconic(mainWindow)) {
        return;
    }
    poll();
    readPositions();
    turn = ticks & 1;
    for (p = 0; p < 2; p++) {
        nx = knobLeft(p, pos[p][0]);
        ny = knobTop(pos[p][1]);
        /* Each knob is moved on its own turn, so one tick costs about three blits. */
        if (p == turn && (nx != knobX[p] || ny != knobY[p])) {
            moveKnob(winDC, p, nx, ny);
        }
        /* A timed out stick reads as the middle, so it never widens the range box. */
        if (!(sample.timeout & (3u << padAxis[p]))) {
            if (joy_trail_add(&trail[p], pos[p][0], pos[p][1])) {
                trailDirty[p] = 1;
            }
        }
    }
    updateLamps(winDC);
    /* The range box and the numbers are drawn together, a few times a second, so a
       sweep that keeps reaching new extremes does not redraw the trail on every poll. */
    ticks++;
    if (ticks % TRAIL_EVERY == 0) {
        for (p = 0; p < 2; p++) {
            if (trailDirty[p]) {
                trailDirty[p] = 0;
                growTrail(winDC, p);
            }
        }
    }
    if (ticks % TEXT_EVERY == 0) {
        updateReadouts(winDC);
    }
}

/* ---------- messages shown on screen ---------- */

static void setNotice(char *s)
{
    lstrcpy(notice, s);
    drawNotice(winDC);
}

static void showButtons(int show)
{
    int cmd = show ? SW_SHOW : SW_HIDE;

    ShowWindow(pauseButton, cmd);
    ShowWindow(calibrateButton, cmd);
    ShowWindow(resetButton, cmd);
}

/* Clears the prompt rows from the scene and, when the buttons come back, the button row. */
static void clearPromptRows(void)
{
    BitBlt(winDC, 0, promptY, clientW, noticeY - promptY, scene.dc, 0, promptY, SRCCOPY);
}

static void restoreFieldReadouts(void)
{
    int p;

    for (p = 0; p < 2; p++) {
        fieldInvalid(mainWindow, p);
    }
}

/* ---------- calibration ---------- */

static void saveCalibration(void)
{
    char key[20], value[8];
    int a;

    if (demo) {
        return;
    }
    WritePrivateProfileString(INI_SECTION, "Units", "loop counts at this machine speed",
                              INI_FILE);
    for (a = 0; a < 4; a++) {
        wsprintf(value, "%u", cal.low[a]);
        wsprintf(key, "%s_LOW", (LPSTR)axisName(a));
        WritePrivateProfileString(INI_SECTION, key, value, INI_FILE);
        wsprintf(value, "%u", cal.center[a]);
        wsprintf(key, "%s_CENTER", (LPSTR)axisName(a));
        WritePrivateProfileString(INI_SECTION, key, value, INI_FILE);
        wsprintf(value, "%u", cal.high[a]);
        wsprintf(key, "%s_HIGH", (LPSTR)axisName(a));
        WritePrivateProfileString(INI_SECTION, key, value, INI_FILE);
    }
}

static void clearCalibration(void)
{
    if (!demo) {
        WritePrivateProfileString(INI_SECTION, NULL, NULL, INI_FILE);
    }
}

static int readCount(int a, char *what, unsigned *out)
{
    char key[20];
    int v;

    wsprintf(key, "%s_%s", (LPSTR)axisName(a), (LPSTR)what);
    v = GetPrivateProfileInt(INI_SECTION, key, -1, INI_FILE);
    if (v < 0 || v >= JOY_TIMEOUT) {
        return 0;
    }
    *out = (unsigned)v;
    return 1;
}

/* Restores a saved calibration only when every value is present and consistent. */
static void loadCalibration(void)
{
    JOY_CAL c;
    int a, ok = 1;

    if (demo) {
        return;
    }
    joy_reset(&c);
    for (a = 0; a < 4 && ok; a++) {
        ok = readCount(a, "LOW", &c.low[a]) && readCount(a, "CENTER", &c.center[a])
             && readCount(a, "HIGH", &c.high[a]);
    }
    if (!ok) {
        return;
    }
    c.seen = 15;
    c.centered = 15;
    if (joy_ready(&c)) {
        cal = c;
        calibrated = 1;
    }
}

/* Names the first axis that is not yet usable, for a plain prompt. */
static int firstBadAxis(void)
{
    int a;

    for (a = 0; a < 4; a++) {
        if (joy_normal(&cal, a, cal.center[a]) != 50) {
            return a;
        }
    }
    return -1;
}

static void resetRanges(void)
{
    int a;

    cal.seen = 0;
    for (a = 0; a < 4; a++) {
        cal.low[a] = JOY_TIMEOUT;
        cal.high[a] = 0;
    }
}

/* Draws the wizard prompt for the current stage. */
static void showPrompt(void)
{
    clearPromptRows();
    drawPrompt(winDC);
}

/* Names the first axis that has no timed center yet. */
static void setUntimedNotice(void)
{
    char text[32];
    int a;

    for (a = 0; a < 4; a++) {
        if (!(cal.centered & (1u << a))) {
            break;
        }
    }
    lstrcpy(text, "No ");
    lstrcat(text, axisWords(a < 4 ? a : 0));
    lstrcat(text, " reading");
    setNotice(text);
}

static void wizardStart(void)
{
    if (wizard) {
        return;
    }
    wizard = 1;
    calBefore = cal;
    showButtons(0);
    setNotice(stepNote(1));
    showPrompt();
}

static void wizardCancel(void)
{
    wizard = 0;
    cal = calBefore;
    showButtons(1);
    clearPromptRows();
    setNotice("Canceled");
}

/* Space: stage 1 takes the centers, stage 2 takes the ranges and saves them. */
static void wizardSpace(void)
{
    char text[32];
    int a;

    if (wizard == 1) {
        joy_center(&cal, &sample);
        if (cal.centered != 15) {
            setUntimedNotice();
            return;
        }
        resetRanges();
        wizard = 2;
        showPrompt();
        setNotice(stepNote(2));
        return;
    }
    if (!joy_ready(&cal)) {
        a = firstBadAxis();
        lstrcpy(text, "Move ");
        lstrcat(text, axisWords(a < 0 ? 0 : a));
        lstrcat(text, " more");
        setNotice(text);
        return;
    }
    wizard = 0;
    calibrated = 1;
    clearTrail();
    saveCalibration();
    showButtons(1);
    clearPromptRows();
    setNotice(demo ? "Demo: not saved" : "Saved to EXJOY.INI");
    buildScene();
    restoreFieldReadouts();
}

/* Forgets the calibration and the range box, after the user agrees. */
static void resetAll(void)
{
    int ok = 1;

    if (calibrated) {
        ok = box(instance, mainWindow, "Forget the saved calibration?\n"
                 "The fields go back to raw counts.", "Joysticks", BOX_YESNO) == IDYES;
    }
    if (!ok) {
        return;
    }
    if (calibrated) {
        joy_reset(&cal);
        calibrated = 0;
        clearCalibration();
        setNotice("Calibration cleared");
    } else {
        setNotice("Range reset");
    }
    clearTrail();
    buildScene();
    restoreFieldReadouts();
}

static void resetTrail(void)
{
    clearTrail();
    buildScene();
    restoreFieldReadouts();
    setNotice("Range reset");
}

static void togglePause(void)
{
    held = !held;
    SetWindowText(pauseButton, held ? "&Run" : "&Pause");
    setNotice(held ? "Paused. P runs." : demo ? "Demo: no port reads" : "Loop counts only");
}

/* ---------- setup ---------- */

static void layoutRows(HDC dc);

static void setScreenShape(void)
{
    HDC screen = GetDC(NULL);

    horz = GetDeviceCaps(screen, HORZRES);
    colors = GetDeviceCaps(screen, NUMCOLORS);
    if (horz >= 640) {
        horz = 640;
    } else if (horz >= 320) {
        horz = 320;
    } else {
        horz = 160;
    }
    if (colors != 2 && colors != 4) {
        colors = 16;
    }
    stacked = horz == 160;
    clientW = units(DESIGN_W);
    fieldW = units(84);
    padX[0] = units(6);
    padX[1] = units(154);
    layoutRows(screen);
    ReleaseDC(NULL, screen);
}

/* Places every row from the font height. Wide screens put each pad's readouts beside
   its field; the 160 mode puts them under it. */
static void layoutRows(HDC dc)
{
    TEXTMETRIC tm;

    GetTextMetrics(dc, &tm);
    rowH = tm.tmHeight + 1;
    /* 160 pixels are twice as wide as 320 pixels, so the column needs more room. */
    lampSlot = stacked ? units(44) : 0;
    lampDown = stacked ? 0 : rowH + 2;
    valOff = units(stacked ? 26 : 18);
    labelGap = stacked ? 4 : 3;
    headY = 2;
    fieldY = headY + rowH + 3;
    if (stacked) {
        fieldH = 70;
        colX[0] = padX[0];
        colX[1] = padX[1];
        lampY = fieldY + fieldH + 3;
        readY = lampY + rowH;
        btnY = readY + 2 * rowH + 4;
        promptY = btnY;
        noticeY = promptY + 2 * rowH + 2;
    } else {
        fieldH = 75;
        colX[0] = padX[0] + fieldW + units(10);
        colX[1] = padX[1] + fieldW + units(10);
        lampY = fieldY + 1;
        readY = fieldY + fieldH - 2 * rowH;
        btnY = fieldY + fieldH + 8;
        promptY = btnY;
        noticeY = promptY + 2 * rowH + 2;
    }
    clientH = noticeY + rowH + 4;
}

/* Knob top-left for a field position; one pixel inside the frame on every side. */
static int knobLeft(int p, int x)
{
    return padX[p] + 1 + joy_to_px(x, fieldW - knob.width - 2);
}

static int knobTop(int y)
{
    return fieldY + 1 + joy_to_px(y, fieldH - knob.height - 2);
}

static void centerKnobs(void)
{
    int p;

    for (p = 0; p < 2; p++) {
        knobX[p] = knobLeft(p, 50);
        knobY[p] = knobTop(50);
    }
}

/* Three push buttons, centered, each as wide as its caption plus a margin. */
static int makeButtons(HWND w)
{
    static const int ids[3] = {ID_PAUSE, ID_CALIBRATE, ID_RESET};
    const char *captions[3];
    HDC dc;
    int widths[3], i, x, total = 0, gap = 4;
    HWND made[3];

    /* On a 160-pixel screen text is twice as wide, so the middle caption is shorter. */
    captions[0] = "&Pause";
    captions[1] = horz == 160 ? "&Cal" : "&Calibrate";
    captions[2] = "&Reset";
    dc = GetDC(w);
    for (i = 0; i < 3; i++) {
        widths[i] = LOWORD(GetTextExtent(dc, captions[i], lstrlen(captions[i]))) + 8;
        total += widths[i];
    }
    ReleaseDC(w, dc);
    total += 2 * gap;
    x = (clientW - total) / 2;
    for (i = 0; i < 3; i++) {
        made[i] = CreateWindow("BUTTON", captions[i], WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                               x, btnY, widths[i], BTN_H, w, (HMENU)ids[i], instance, NULL);
        x += widths[i] + gap;
    }
    pauseButton = made[0];
    calibrateButton = made[1];
    resetButton = made[2];
    return pauseButton && calibrateButton && resetButton;
}

static void freeAll(void)
{
    if (mainWindow) {
        KillTimer(mainWindow, TIMER_ID);
    }
    if (winDC) {
        ReleaseDC(mainWindow, winDC);
    }
    winDC = NULL;
    if (trailBrush) {
        DeleteObject(trailBrush);
    }
    if (crossBrush) {
        DeleteObject(crossBrush);
    }
    if (dotBits) {
        DeleteObject(dotBits);
    }
    trailBrush = crossBrush = NULL;
    dotBits = NULL;
    pictureFree(&scene);
    pictureFree(&base);
    pictureFree(&knob);
    pictureFree(&lampOn);
    pictureFree(&lampOff);
    mainWindow = NULL;
}

static void addAboutItem(HWND w)
{
    HMENU sys = GetSystemMenu(w, FALSE);

    if (sys) {
        AppendMenu(sys, MF_SEPARATOR, 0, NULL);
        AppendMenu(sys, MF_STRING, IDM_ABOUT, "&About EXJOY");
    }
}

/* Builds all pictures and the first scene. Returns 0 after telling the user why not. */
static int createAll(HWND w)
{
    HDC screen = GetDC(NULL);
    int knobId, onId, offId, ok;

    winDC = GetDC(w);

    if (horz == 640) {
        knobId = BM_KNOB640;
        onId = BM_LAMP640N;
        offId = BM_LAMP640F;
    } else if (horz == 320) {
        knobId = BM_KNOB320;
        onId = BM_LAMP320N;
        offId = BM_LAMP320F;
    } else {
        knobId = BM_KNOB160;
        onId = BM_LAMP160N;
        offId = BM_LAMP160F;
    }
    /* Each pictureMake owns its bitmap even when it fails, so freeAll cleans up. */
    digitW = LOWORD(GetTextExtent(screen, "0", 1));
    ok = pictureMake(&scene, screen, CreateCompatibleBitmap(screen, clientW, clientH));
    ok = ok && pictureMake(&base, screen, CreateCompatibleBitmap(screen, clientW, clientH));
    if (colors == 16) {
        trailBrush = CreateSolidBrush(RGB(192, 192, 192));
        crossBrush = CreateSolidBrush(RGB(128, 128, 128));
    } else {
        trailBrush = dotBrush();
        crossBrush = dotBrush();
    }
    ok = ok && trailBrush != NULL && crossBrush != NULL;
    ok = ok && pictureMake(&knob, screen, loadPicture(knobId));
    ok = ok && pictureMake(&lampOn, screen, loadPicture(onId));
    ok = ok && pictureMake(&lampOff, screen, loadPicture(offId));
    ReleaseDC(NULL, screen);
    if (!ok) {
        MessageBox(w, "EXJOY is short\nof memory. Close\na few programs\nand try again.",
                   "EXJOY", MB_OK);
        return 0;
    }
    if (!makeButtons(w) || !SetTimer(w, TIMER_ID, TICK_MS, NULL)) {
        MessageBox(w, "EXJOY could not\nmake its buttons\nor timer. Close\na few programs\nand try again.", "EXJOY", MB_OK);
        return 0;
    }
    addAboutItem(w);
    loadCalibration();
    centerKnobs();
    lstrcpy(shown[0][0], "---");
    lstrcpy(shown[0][1], "---");
    lstrcpy(shown[1][0], "---");
    lstrcpy(shown[1][1], "---");
    lstrcpy(notice, demo ? "Demo: no port reads" : "Loop counts only");
    buildScene();
    return 1;
}

static void aboutBox(HWND w)
{
    box(instance, w, "EXJOY 2.0 for the Tandy 1000 EX\n\n"
        "Numbers are loop counts at this machine speed. "
        "A reading does not prove that a stick is plugged in.", "About", BOX_OK);
}

/* ---------- window ---------- */

LONG FAR PASCAL WndProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    PAINTSTRUCT ps;
    HDC dc;

    switch (m) {
    case WM_CREATE:
        mainWindow = w;
        if (!createAll(w)) {
            freeAll();
            return -1L;
        }
        return 0L;
    case WM_TIMER:
        if (wp == TIMER_ID) {
            tick();
        }
        return 0L;
    case WM_COMMAND:
        if (wp == ID_PAUSE) {
            togglePause();
        } else if (wp == ID_CALIBRATE) {
            wizardStart();
        } else if (wp == ID_RESET) {
            resetAll();
        }
        return 0L;
    case WM_ACTIVATE:
        inactive = (wp == 0);
        break;                          /* Windows gives the keyboard back to the window */
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == IDM_ABOUT) {
            aboutBox(w);
            return 0L;
        }
        break;
    case WM_ERASEBKGND:
        return 1L;
    case WM_PAINT:
        dc = BeginPaint(w, &ps);
        BitBlt(dc, ps.rcPaint.left, ps.rcPaint.top,
               ps.rcPaint.right - ps.rcPaint.left, ps.rcPaint.bottom - ps.rcPaint.top,
               scene.dc, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
        drawAll(dc);
        EndPaint(w, &ps);
        return 0L;
    case WM_CLOSE:
        DestroyWindow(w);
        return 0L;
    case WM_QUERYENDSESSION:
        return 1L;
    case WM_DESTROY:
        freeAll();
        PostQuitMessage(0);
        return 0L;
    }
    return DefWindowProc(w, m, wp, lp);
}

/* Returns 1 when the key was used here and must not reach the controls. */
static int handleKey(HWND w, WPARAM key)
{
    HWND next;

    if (wizard) {
        if (key == VK_SPACE) {
            wizardSpace();
            return 1;
        }
        if (key == VK_ESCAPE) {
            wizardCancel();
            return 1;
        }
    }
    if (key == VK_ESCAPE || key == 'Q') {
        PostMessage(w, WM_CLOSE, 0, 0L);
        return 1;
    }
    if (key == 'P') {
        togglePause();
        return 1;
    }
    if (key == 'C') {
        wizardStart();
        return 1;
    }
    if (key == 'R') {
        resetTrail();
        return 1;
    }
    if (key == VK_TAB) {
        next = GetNextDlgTabItem(w, GetFocus(), GetKeyState(VK_SHIFT) < 0);
        if (next) {
            SetFocus(next);
        }
        return 1;
    }
    return 0;
}

int PASCAL WinMain(HINSTANCE inst, HINSTANCE previous, LPSTR cmd, int show)
{
    WNDCLASS wc;
    HWND w;
    MSG msg;
    RECT r;
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;

    if (previous) {
        w = FindWindow("TandyEXJOY", NULL);
        if (w) {
            ShowWindow(w, SW_RESTORE);
            BringWindowToTop(w);
        }
        return 0;
    }
    if (GetWinFlags() & WF_PMODE) {
        MessageBox(NULL, "EXJOY needs real\nmode. Start with\nWIN /R and run\nEXJOY again.", "EXJOY", MB_OK);
        return 1;
    }
    instance = inst;
    demo = lstrcmpi(cmd, "/demo") == 0;
    setScreenShape();
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = WndProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = inst;
    wc.hIcon = LoadIcon(inst, "EXJOY");
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "TandyEXJOY";
    if (!RegisterClass(&wc)) {
        MessageBox(NULL, "EXJOY could not\nopen its window.\nClose a few\nprograms and\ntry again.", "EXJOY", MB_OK);
        return 2;
    }
    r.left = 0;
    r.top = 0;
    r.right = clientW;
    r.bottom = clientH;
    AdjustWindowRect(&r, style, FALSE);
    r.right -= r.left;
    r.bottom -= r.top;
    r.left = (GetSystemMetrics(SM_CXSCREEN) - r.right) / 2;
    if (r.left < 0) {
        r.left = 0;
    }
    w = CreateWindow("TandyEXJOY", "Joysticks", style, r.left, 0, r.right, r.bottom,
                     NULL, NULL, inst, NULL);
    if (!w) {
        return 3;
    }
    ShowWindow(w, show);
    UpdateWindow(w);
    while (GetMessage(&msg, NULL, 0, 0)) {
        if (msg.message == WM_KEYDOWN && handleKey(w, msg.wParam)) {
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
}
