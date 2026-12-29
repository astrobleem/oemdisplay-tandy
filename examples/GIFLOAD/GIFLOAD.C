/* GIFLOAD: GIF to BMP picture tool for Windows 3.0 on a Tandy 1000 EX.
 *
 * Browse folders and pick a GIF. Its header is read at once, so the facts show
 * without decoding anything. Convert writes a BMP for the current screen (16, 4 or
 * 2 colors), optionally dithered, and the preview shows the result.
 *
 * Staying fast on an 8088: GDI calls are costly, so the preview paints only the
 * rows and columns that changed. The preview shows the whole picture, sampled to
 * fit the pane, and reveals it in timed strips of about 1280 pixels. Conversion
 * reports progress about ten times, not once per row. Pictures are stretched to
 * the pixel shape of the screen mode: half width at 160, double width at 640.
 */
#define WINVER 0x0300
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <direct.h>
#include <io.h>
#include "GIFCORE.H"

#define PATHLEN 128
#define STRIP_BYTES 6144
#define REVEAL_PIXELS 1280
#define REVEAL_MS 55    /* one clock tick. Windows 3.0 rounds up: 60 would be 110 */
#define BAR_SET (WM_USER + 1)
#define REVEAL_TIMER 1
#define WIDE_MIN 240

#define IDC_FOLDER 101
#define IDC_LIST 102
#define IDC_FACT1 103
#define IDC_FACT2 104
#define IDC_SAVELBL 105
#define IDC_OUT 106
#define IDC_DITHER 107
#define IDC_CONVERT 108
#define IDC_PREVIEW 109
#define IDC_PAINT 110
#define IDC_WALL 111
#define IDC_FULL 112
#define IDC_VIEW 113

typedef struct {
    BITMAPINFOHEADER hdr;
    RGBQUAD colors[16];
} PICINFO;

static HINSTANCE instance;
static HWND hMain, hFolder, hList, hFact1, hFact2, hSaveLbl, hOut, hDither, hConvert;
static HWND hPreview, hPaint, hWall, hFull, hView, hBar, hStatus, hFullWnd, hFocus;
static HBRUSH barBrush;
static int lineH, btnH, editH, statusH;
static int colormode = 16;
static int numNum = 1, numDen = 1;   /* device width = picture width * num / den */
static int wide = 1, showpreview, busy, dither, barpct;
static char folder[PATHLEN], gifpath[PATHLEN], bmppath[PATHLEN];
static int gifready, haspic, revealing;
static PICINFO pic;
static long picoffset;
static int picw, pich, picstride;
static int revealed;   /* preview rows shown so far, in sampled rows */
static unsigned char strip[STRIP_BYTES];
static unsigned char prow[160];   /* one picture row, read for sampling */

static void layout(void);

static int imin(int a, int b)
{
    return a < b ? a : b;
}

static int imax(int a, int b)
{
    return a > b ? a : b;
}

static int iclamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static unsigned long rdl(const unsigned char *p)
{
    return p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) |
           ((unsigned long)p[3] << 24);
}

/* Sets a control's text only when it changes, so unchanged controls are not repainted. */
static void settext(HWND w, const char *text)
{
    char cur[200];

    GetWindowText(w, cur, sizeof(cur));
    if (strcmp(cur, text)) {
        SetWindowText(w, text);
    }
}

static void setstatus(const char *text)
{
    char cur[200];

    GetWindowText(hStatus, cur, sizeof(cur));
    if (strcmp(cur, text)) {
        SetWindowText(hStatus, text);
        InvalidateRect(hStatus, NULL, FALSE);
    }
}

/* dst = dir + "\" + name, or 0 when the result would not fit. */
static int joinpath(char *dst, const char *dir, const char *name)
{
    int n = strlen(dir);

    if (n + strlen(name) + 2 > PATHLEN) {
        return 0;
    }
    strcpy(dst, dir);
    if (n && dir[n - 1] != '\\') {
        strcat(dst, "\\");
    }
    strcat(dst, name);
    return 1;
}

/* Removes the last path part. "C:\NAME" becomes "C:\", and "C:\A\B" becomes "C:\A". */
static void parentdir(char *path)
{
    char *p = strrchr(path, '\\');

    if (!p) {
        return;
    }
    if (p == path + 2) {
        p[1] = 0;
    } else {
        *p = 0;
    }
}

static void saveprefs(void)
{
    WritePrivateProfileString("GIFLOAD", "Folder", folder, "GIFLOAD.INI");
}

static void savedither(void)
{
    WritePrivateProfileString("GIFLOAD", "Dither", dither ? "1" : "0", "GIFLOAD.INI");
}

/* Output width in device pixels for the picture, from its pixel shape per mode. */
static int devwidth(void)
{
    return (picw * numNum + numDen - 1) / numDen;
}

/* First and one-past-last picture columns that cover device columns d0 and d1. */
static int srcfirst(int d)
{
    return d * numDen / numNum;
}

static int srcend(int d)
{
    return (d * numDen + numNum - 1) / numNum;
}

static void clearfacts(void)
{
    settext(hFact1, "");
    settext(hFact2, "");
}

static void selchanged(void);

/* Adds "[-x-]" for every drive, at the top of the list. GetDriveType knows them
 * without touching a disk, so an empty floppy drive stays quiet.
 */
static void adddrives(void)
{
    char name[8];
    int d, at = 0;

    for (d = 0; d < 26; d++) {
        if (GetDriveType(d) > 1) {
            sprintf(name, "[-%c-]", 'a' + d);
            SendMessage(hList, LB_INSERTSTRING, at++, (LPARAM)(LPSTR)name);
        }
    }
}

/* Every LB_DIR call re-sorts the whole list, which puts "[" entries after the
 * file names. Moves the bracketed entries to the top, keeping their order:
 * drives, then "[..]", then folders.
 */
static int bracketsontop(void)
{
    char text[16];
    int src, dst = 0, count = (int)SendMessage(hList, LB_GETCOUNT, 0, 0L);

    for (src = 0; src < count; src++) {
        if (SendMessage(hList, LB_GETTEXT, src, (LPARAM)(LPSTR)text) == LB_ERR) {
            continue;
        }
        if (text[0] != '[') {
            continue;
        }
        if (src != dst) {
            SendMessage(hList, LB_DELETESTRING, src, 0L);
            SendMessage(hList, LB_INSERTSTRING, dst, (LPARAM)(LPSTR)text);
        }
        dst++;
    }
    return dst;
}

static int haslist(const char *name)
{
    char text[16];
    int i, count = (int)SendMessage(hList, LB_GETCOUNT, 0, 0L);

    for (i = 0; i < count; i++) {
        if (SendMessage(hList, LB_GETTEXT, i, (LPARAM)(LPSTR)text) != LB_ERR &&
            !strcmp(text, name)) {
            return 1;
        }
    }
    return 0;
}

/* Lists the drives, folders and GIF files of folder with the standard LB_DIR message. */
static void fillist(void)
{
    int first;

    SetWindowText(hFolder, folder);
    SendMessage(hList, WM_SETREDRAW, 0, 0L);
    SendMessage(hList, LB_RESETCONTENT, 0, 0L);
    /* The folder is made current so the list uses plain names, such as *.GIF. */
    _chdrive((folder[0] & ~32) - 'A' + 1);
    chdir(folder);
    SendMessage(hList, LB_DIR, DDL_EXCLUSIVE | DDL_DIRECTORY, (LPARAM)(LPSTR)"*.*");
    if (!haslist("[..]") && strlen(folder) > 3) {
        SendMessage(hList, LB_INSERTSTRING, 0, (LPARAM)(LPSTR)"[..]");
    }
    SendMessage(hList, LB_DIR, DDL_READWRITE, (LPARAM)(LPSTR)"*.GIF");
    adddrives();
    /* Select the first GIF, or the first entry when there is none. */
    first = bracketsontop();
    if (first >= (int)SendMessage(hList, LB_GETCOUNT, 0, 0L)) {
        first = 0;
    }
    SendMessage(hList, LB_SETCURSEL, first, 0L);
    SendMessage(hList, WM_SETREDRAW, 1, 0L);
    InvalidateRect(hList, NULL, TRUE);
    selchanged();
}

/* Drives that are not ready answer with an error instead of a message box. */
static int reachable(const char *path)
{
    unsigned old = SetErrorMode(1);
    int found = !access(path, 0);

    SetErrorMode(old);
    return found;
}

static void setfolder(const char *path)
{
    if (!reachable(path)) {
        setstatus("That folder cannot be opened. Pick another one.");
        return;
    }
    strcpy(folder, path);
    fillist();
    saveprefs();
}

/* Suggests a BMP name beside the GIF: PICTURE.BMP, then PICTURE1.BMP and so on. */
static void proposename(void)
{
    char dir[PATHLEN], stem[16], name[16], full[PATHLEN];
    char *dot;
    int n, digits;

    strcpy(stem, strrchr(gifpath, '\\') + 1);
    dot = strchr(stem, '.');
    if (dot) {
        *dot = 0;
    }
    stem[8] = 0;
    strcpy(dir, gifpath);
    parentdir(dir);
    for (n = 0; n < 100; n++) {
        if (n == 0) {
            sprintf(name, "%s.BMP", stem);
        } else {
            digits = n < 10 ? 1 : 2;
            sprintf(name, "%.*s%d.BMP", 8 - digits, stem, n);
        }
        if (joinpath(full, dir, name) && access(full, 0)) {
            settext(hOut, name);
            return;
        }
    }
    sprintf(name, "%s.BMP", stem);
    settext(hOut, name);
}

/* Reads the GIF header and shows its facts. Only the header is read here. */
static void showfile(void)
{
    GIFINFO info;
    char line[160];

    gifinfo(gifpath, &info);
    gifready = info.reason == NULL;
    if (info.width) {
        sprintf(line, "%u x %u, %u colors", info.width, info.height, info.colors);
        settext(hFact1, line);
        settext(hFact2, info.interlaced ? "Interlaced" : "Not interlaced");
    } else {
        clearfacts();
    }
    if (gifready) {
        setstatus("Can convert. Press Convert for the full check.");
    } else {
        sprintf(line, "Cannot convert: %s. Pick another GIF.", info.reason);
        setstatus(line);
    }
    proposename();
}

/* A folder or drive shows a hint; a GIF file shows its header facts. */
static void selchanged(void)
{
    char name[64];
    int sel = (int)SendMessage(hList, LB_GETCURSEL, 0, 0L);

    if (sel == LB_ERR || SendMessage(hList, LB_GETTEXT, sel, (LPARAM)(LPSTR)name) == LB_ERR) {
        gifready = 0;
        clearfacts();
        return;
    }
    if (name[0] == '[') {
        gifready = 0;
        clearfacts();
        setstatus(name[1] == '-' ? "Press Enter to open this drive."
                                 : "Press Enter to open this folder.");
        return;
    }
    if (!joinpath(gifpath, folder, name)) {
        setstatus("That name is too long for GIFLOAD.");
        return;
    }
    showfile();
}

/* Enter or a double click opens a folder or drive, or selects a GIF file. */
static void pickitem(void)
{
    char name[64], path[PATHLEN], sub[64];
    int sel = (int)SendMessage(hList, LB_GETCURSEL, 0, 0L);
    int len, ready;
    unsigned old;

    if (sel == LB_ERR || SendMessage(hList, LB_GETTEXT, sel, (LPARAM)(LPSTR)name) == LB_ERR) {
        return;
    }
    if (name[0] != '[') {
        selchanged();
        return;
    }
    if (!strcmp(name, "[..]")) {
        strcpy(path, folder);
        parentdir(path);
        setfolder(path);
    } else if (name[1] == '-') {
        /* A drive entry, such as "[-a-]", opens that drive's current folder. */
        old = SetErrorMode(1);
        ready = _getdcwd((name[2] & ~32) - 'A' + 1, path, sizeof(path)) != NULL;
        SetErrorMode(old);
        if (!ready) {
            setstatus("That drive is not ready. Pick another one.");
            return;
        }
        setfolder(path);
    } else {
        len = strlen(name);
        if (len < 3 || name[len - 1] != ']' || len - 2 >= (int)sizeof(sub)) {
            return;
        }
        strncpy(sub, name + 1, len - 2);
        sub[len - 2] = 0;
        if (!strcmp(sub, ".")) {
            return;
        }
        if (joinpath(path, folder, sub)) {
            setfolder(path);
        }
    }
}

static void enablepic(int on)
{
    EnableWindow(hPaint, on);
    EnableWindow(hWall, on);
    EnableWindow(hFull, on);
}

/* Full path of the typed name: beside the GIF unless it names a folder or drive. */
static int resolveout(char *full, const char *name)
{
    char dir[PATHLEN];

    if (strchr(name, '\\') || strchr(name, ':')) {
        return _fullpath(full, name, PATHLEN) != NULL && strrchr(full, '\\') != NULL;
    }
    strcpy(dir, gifpath);
    parentdir(dir);
    return joinpath(full, dir, name);
}

/* Progress for gifconvert. Paints pending repaints and drops any Escape, which
 * cancels the conversion. Other keys are not used while a picture converts.
 */
static int progresscb(int pct)
{
    MSG m;

    SendMessage(hBar, BAR_SET, pct, 0L);
    while (PeekMessage(&m, NULL, WM_PAINT, WM_PAINT, PM_REMOVE)) {
        DispatchMessage(&m);
    }
    if (PeekMessage(&m, NULL, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE) && m.wParam == VK_ESCAPE) {
        return 0;
    }
    return 1;
}

/* Reads the BMP that was just written: its size, bit depth and palette. */
static int loadpic(const char *path)
{
    FILE *f;
    unsigned char h[54];
    unsigned long off, w, hh, n;
    unsigned bpp;
    int ok = 0;

    f = fopen(path, "rb");
    if (!f) {
        return 0;
    }
    if (fread(h, 1, 54, f) == 54 && h[0] == 'B' && h[1] == 'M') {
        off = rdl(h + 10);
        w = rdl(h + 18);
        hh = rdl(h + 22);
        bpp = h[28] | (h[29] << 8);
        n = rdl(h + 46);
        if (!n && (bpp == 1 || bpp == 4)) {
            n = 1UL << bpp;
        }
        if (rdl(h + 14) == 40 && w >= 1 && w <= 320 && hh >= 1 && hh <= 200 &&
            (bpp == 1 || bpp == 4) && n <= 16 && n >= 2 &&
            !fseek(f, 54L, SEEK_SET) &&
            (unsigned long)fread(pic.colors, 4, (unsigned)n, f) == n) {
            memset(&pic.hdr, 0, sizeof(pic.hdr));
            pic.hdr.biSize = 40;
            pic.hdr.biWidth = (LONG)w;
            pic.hdr.biHeight = (LONG)hh;
            pic.hdr.biPlanes = 1;
            pic.hdr.biBitCount = (WORD)bpp;
            pic.hdr.biClrUsed = n;
            picw = (int)w;
            pich = (int)hh;
            picstride = (int)(((w * bpp + 31) / 32) * 4);
            picoffset = (long)off;
            ok = 1;
        }
    }
    fclose(f);
    return ok;
}

/* Reads rows first..first+n-1 counted from the top. The file stores the bottom
 * row first, so the chunk is laid out the way StretchDIBits expects it.
 */
static int readrows(FILE *f, int first, int n)
{
    long at = picoffset + (long)(pich - first - n) * picstride;
    unsigned bytes = (unsigned)picstride * (unsigned)n;

    if (fseek(f, at, SEEK_SET)) {
        return 0;
    }
    return fread(strip, 1, bytes, f) == bytes;
}

/* Paints the picture rows 0..rows-1, placed at (ox, oy), inside the clip rectangle.
 * Only pixels inside clip are read from the file and drawn.
 */
static void drawpic(HDC dc, int ox, int oy, const RECT *clip, int rows)
{
    int x0, x1, y0, y1, a, n, s0, s1, perchunk;
    FILE *f;

    pic.hdr.biWidth = picw;
    x0 = imax(clip->left, ox);
    x1 = imin(clip->right, ox + devwidth());
    y0 = imax(clip->top, oy);
    y1 = imin(clip->bottom, oy + rows);
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    f = fopen(bmppath, "rb");
    if (!f) {
        return;
    }
    s0 = srcfirst(x0 - ox);
    s1 = srcend(x1 - ox);
    perchunk = STRIP_BYTES / picstride;
    if (perchunk < 1) {
        perchunk = 1;
    }
    a = y0 - oy;
    while (a < y1 - oy) {
        n = imin(perchunk, (y1 - oy) - a);
        if (!readrows(f, a, n)) {
            break;
        }
        pic.hdr.biHeight = n;
        StretchDIBits(dc, x0, oy + a, x1 - x0, n, s0, 0, s1 - s0, n, (LPSTR)strip,
                      (LPBITMAPINFO)&pic, DIB_RGB_COLORS, SRCCOPY);
        a += n;
    }
    fclose(f);
}

/* Fills rc with white, except the part that the picture covers. The picture
 * is painted over that part anyway, so it need not be filled first. This saves
 * a full fill for every reveal step.
 */
static void fillrest(HDC dc, const RECT *rc, int px0, int py0, int px1, int py1)
{
    RECT r, cover;
    HBRUSH white = (HBRUSH)GetStockObject(WHITE_BRUSH);

    cover.left = imax(rc->left, px0);
    cover.top = imax(rc->top, py0);
    cover.right = imin(rc->right, px1);
    cover.bottom = imin(rc->bottom, py1);
    if (cover.left >= cover.right || cover.top >= cover.bottom) {
        FillRect(dc, rc, white);
        return;
    }
    if (rc->top < cover.top) {
        r = *rc;
        r.bottom = cover.top;
        FillRect(dc, &r, white);
    }
    if (cover.bottom < rc->bottom) {
        r = *rc;
        r.top = cover.bottom;
        FillRect(dc, &r, white);
    }
    if (rc->left < cover.left) {
        r = *rc;
        r.top = cover.top;
        r.bottom = cover.bottom;
        r.right = cover.left;
        FillRect(dc, &r, white);
    }
    if (cover.right < rc->right) {
        r = *rc;
        r.top = cover.top;
        r.bottom = cover.bottom;
        r.left = cover.right;
        FillRect(dc, &r, white);
    }
}

/* Preview size: every k-th device column and row is shown, so the whole picture
 * fits the pane. k is 1 when the picture already fits, so small pictures are exact.
 */
static void pvgeom(int cw, int ch, int *k, int *pw, int *ph)
{
    int dw = devwidth();
    int kx = (dw + imax(cw, 1) - 1) / imax(cw, 1);
    int ky = (pich + imax(ch, 1) - 1) / imax(ch, 1);

    *k = imax(1, imax(kx, ky));
    *pw = imax(1, (dw + *k - 1) / *k);
    *ph = imax(1, (pich + *k - 1) / *k);
}

/* Reads picture row top, counted from the top, into prow. */
static int readrow(FILE *f, int top)
{
    long at = picoffset + (long)(pich - 1 - top) * picstride;

    return !fseek(f, at, SEEK_SET) && fread(prow, 1, picstride, f) == (size_t)picstride;
}

/* Packs one sample per device column: device columns first..first+count-1 each take
 * the picture pixel at device column * k from prow. Only 4 and 1 bit pictures occur.
 */
static void samplerow(unsigned char *dst, int first, int count, int k, int bpp)
{
    int i, c, v;

    for (i = 0; i < count; i++) {
        c = srcfirst((first + i) * k);
        if (c >= picw) {
            c = picw - 1;
        }
        if (bpp == 4) {
            v = (c & 1) ? (prow[c >> 1] & 15) : (prow[c >> 1] >> 4);
            dst[i >> 1] |= (unsigned char)((i & 1) ? v : v << 4);
        } else if ((prow[c >> 3] >> (7 - (c & 7))) & 1) {
            dst[i >> 3] |= (unsigned char)(0x80 >> (i & 7));
        }
    }
}

/* Paints sampled rows 0..rows-1 of the preview at (ox, oy), inside the clip rectangle.
 * Rows are read one at a time and packed into the strip, so the whole picture never
 * has to fit in memory.
 */
static void drawsampled(HDC dc, int ox, int oy, const RECT *clip, int k, int pw, int rows)
{
    int x0, x1, y0, y1, a, n, t, j, cols, stride, perchunk, ok;
    int bpp = pic.hdr.biBitCount;
    FILE *f;

    x0 = imax(clip->left, ox);
    x1 = imin(clip->right, ox + pw);
    y0 = imax(clip->top, oy);
    y1 = imin(clip->bottom, oy + rows);
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    f = fopen(bmppath, "rb");
    if (!f) {
        return;
    }
    cols = x1 - x0;
    stride = ((cols * bpp + 31) / 32) * 4;
    perchunk = imax(1, STRIP_BYTES / stride);
    pic.hdr.biWidth = cols;
    ok = 1;
    a = y0 - oy;
    while (ok && a < y1 - oy) {
        n = imin(perchunk, (y1 - oy) - a);
        for (t = 0; t < n && ok; t++) {
            /* A bottom-up DIB starts with its lowest row. */
            j = a + n - 1 - t;
            memset(strip + t * stride, 0, stride);
            ok = readrow(f, j * k);
            if (ok) {
                samplerow(strip + t * stride, x0 - ox, cols, k, bpp);
            }
        }
        if (ok) {
            pic.hdr.biHeight = n;
            SetDIBitsToDevice(dc, x0, oy + a, cols, n, 0, 0, 0, n, (LPSTR)strip,
                              (LPBITMAPINFO)&pic, DIB_RGB_COLORS);
        }
        a += n;
    }
    fclose(f);
}

static void paintnohint(HDC dc)
{
    static const char first[] = "Convert a GIF to see";
    static const char second[] = "the picture here.";

    SetBkMode(dc, TRANSPARENT);
    TextOut(dc, 6, 6, first, strlen(first));
    TextOut(dc, 6, 6 + lineH, second, strlen(second));
}

static void revealstep(void)
{
    RECT rc;
    int cw, ch, k, pw, ph, ox, oy, from, step;

    if (!haspic) {
        return;
    }
    GetClientRect(hPreview, &rc);
    cw = rc.right;
    ch = rc.bottom;
    pvgeom(cw, ch, &k, &pw, &ph);
    step = REVEAL_PIXELS / pw;
    if (step < 1) {
        step = 1;
    }
    from = revealed;
    revealed = imin(ph, revealed + step);
    if (revealed >= ph) {
        revealing = 0;
        KillTimer(hPreview, REVEAL_TIMER);
    }
    ox = (cw - pw) / 2;
    oy = (ch - ph) / 2;
    rc.left = 0;
    rc.right = cw;
    rc.top = imax(0, oy + from);
    rc.bottom = imin(ch, oy + revealed);
    if (rc.top < rc.bottom) {
        InvalidateRect(hPreview, &rc, FALSE);
        UpdateWindow(hPreview);
    }
}

/* Starts or stops the reveal timer. It stops while minimized or inactive. */
static void setreveal(int on)
{
    if (on && revealing) {
        SetTimer(hPreview, REVEAL_TIMER, REVEAL_MS, NULL);
    } else {
        KillTimer(hPreview, REVEAL_TIMER);
    }
}

static void showfull(void)
{
    if (!haspic || hFullWnd) {
        return;
    }
    hFullWnd = CreateWindow("GifFull", "", WS_POPUP | WS_VISIBLE, 0, 0,
                            GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
                            hMain, NULL, instance, NULL);
    if (hFullWnd) {
        SetFocus(hFullWnd);
    } else {
        setstatus("Full size could not open. There may not be enough memory.");
    }
}

static void convert(void)
{
    char name[PATHLEN], out[PATHLEN], text[160], *shown;
    int ok;

    if (busy) {
        return;
    }
    if (!gifready) {
        setstatus("Pick a GIF file first. Only GIF files up to 320 by 200 convert.");
        return;
    }
    GetWindowText(hOut, name, sizeof(name));
    if (!name[0] || !resolveout(out, name)) {
        setstatus("Type a name for the new BMP file.");
        return;
    }
    if (reachable(out)) {
        setstatus("That file already exists. Type another name; nothing was overwritten.");
        return;
    }
    busy = 1;
    SendMessage(hBar, BAR_SET, 0, 0L);
    setstatus("Converting. Escape cancels.");
    UpdateWindow(hStatus);
    gifdither(dither);
    gifprogress(progresscb);
    ok = gifconvert(gifpath, out, colormode);
    gifprogress(NULL);
    busy = 0;
    if (!ok) {
        SendMessage(hBar, BAR_SET, 0, 0L);
        if (!strcmp(giferror(), "Cancelled")) {
            setstatus("Cancelled. The partial BMP was removed.");
        } else {
            sprintf(text, "Not converted: %s. Pick another GIF or check the disk.", giferror());
            setstatus(text);
        }
        return;
    }
    strcpy(bmppath, out);
    if (!loadpic(bmppath)) {
        haspic = 0;
        setstatus("Converted, but the BMP could not be read back.");
        return;
    }
    haspic = 1;
    shown = strrchr(out, '\\') + 1;
    revealed = 0;
    revealing = 1;
    /* No full erase: the reveal paints white outside the picture as it goes. */
    InvalidateRect(hPreview, NULL, FALSE);
    setreveal(1);
    enablepic(1);
    sprintf(text, "Saved %s. Full size (F) shows the whole picture.", shown);
    setstatus(text);
    if (!wide && !showpreview) {
        showpreview = 1;
        layout();
    }
}

/* Opens the last BMP in Paintbrush. Only the program's own folder path is used,
 * so the directory is set for the launch and then restored.
 */
static int openbmp(void)
{
    char dir[PATHLEN], file[16], prior[PATHLEN], cmd[PATHLEN + 16], *p;
    int olddrive, drive, result, restored;

    if (!haspic) {
        return 0;
    }
    if (strchr(bmppath, ' ') || strchr(bmppath, '"')) {
        setstatus("Paintbrush needs a path with no spaces. Use a folder without spaces.");
        return 0;
    }
    strcpy(dir, bmppath);
    p = strrchr(dir, '\\');
    if (!p || bmppath[1] != ':' || strlen(p + 1) >= sizeof(file)) {
        setstatus("Use a full DOS path.");
        return 0;
    }
    strcpy(file, p + 1);
    if (p == dir + 2) {
        p[1] = 0;
    } else {
        *p = 0;
    }
    olddrive = _getdrive();
    drive = (dir[0] & ~32) - 'A' + 1;
    if (!_getdcwd(drive, prior, sizeof(prior))) {
        setstatus("Cannot read the drive folder.");
        return 0;
    }
    if (_chdrive(drive) || chdir(dir)) {
        _chdrive(olddrive);
        setstatus("Cannot enter the BMP folder.");
        return 0;
    }
    GetWindowsDirectory(cmd, sizeof(cmd) - 16);
    lstrcat(cmd, "\\PBRUSH.EXE ");
    lstrcat(cmd, file);
    result = WinExec(cmd, SW_SHOWNORMAL);
    restored = chdir(prior) == 0;
    restored = restored && _chdrive(olddrive) == 0;
    if (!restored) {
        setstatus("Could not restore the folder after Paintbrush started.");
        return 0;
    }
    if (result < 32) {
        setstatus("Paintbrush could not start. Check that PBRUSH.EXE is in the Windows folder.");
        return 0;
    }
    return 1;
}

static void setwallpaper(void)
{
    if (!haspic) {
        return;
    }
    WriteProfileString("desktop", "Wallpaper", bmppath);
    WriteProfileString("desktop", "TileWallpaper", "0");
    setstatus("Wallpaper set. It appears the next time Windows starts.");
}

/* Places every control for the client size and the current view. */
static void layout(void)
{
    RECT rc;
    int cw, ch, m = 4, g = 4, bw, lw, lblw, ew, x, top, factY, listY, sh;
    int stY, barY, btnY, saveY, areaBottom, previewY, showbrowse, showprev;

    if (!hList) {
        return;
    }
    GetClientRect(hMain, &rc);
    cw = rc.right;
    ch = rc.bottom;
    if (cw < 40 || ch < 40) {
        return;
    }
    wide = cw >= WIDE_MIN;
    showbrowse = wide || !showpreview;
    showprev = wide || showpreview;
    /* The narrow screen wraps status messages onto a third line. */
    sh = wide ? statusH : statusH + lineH;
    lblw = wide ? 56 : 50;
    SetWindowText(hSaveLbl, wide ? "&Save as:" : "&Save:");

    /* Bottom band: status text, then the slim progress bar, then button rows. */
    stY = ch - m - sh;
    barY = stY - g - 3;
    btnY = barY - g - btnH;
    saveY = btnY - g - btnH;
    areaBottom = saveY - g;
    top = m;
    MoveWindow(hStatus, m, stY, cw - 2 * m, sh, TRUE);
    MoveWindow(hBar, m, barY, cw - 2 * m, 3, TRUE);

    if (wide) {
        lw = (cw - 3 * m) / 2;
        factY = areaBottom - 2 * lineH;
        listY = top + lineH + 2;
        MoveWindow(hFolder, m, top, lw, lineH, TRUE);
        MoveWindow(hList, m, listY, lw, factY - 2 - listY, TRUE);
        MoveWindow(hFact1, m, factY, lw, lineH, TRUE);
        MoveWindow(hFact2, m, factY + lineH, lw, lineH, TRUE);
        previewY = top;
        x = m + lw + g;
        MoveWindow(hPreview, x, previewY, cw - x - m, areaBottom - previewY, TRUE);
        bw = 80;
        MoveWindow(hPaint, m, btnY, bw, btnH, TRUE);
        MoveWindow(hWall, m + bw + g, btnY, bw, btnH, TRUE);
        MoveWindow(hFull, m + 2 * (bw + g), btnY, bw, btnH, TRUE);
        ew = cw - 2 * m - lblw - 64 - 72 - 4 * g;
        MoveWindow(hSaveLbl, m, saveY + (btnH - lineH) / 2, lblw, lineH, TRUE);
        MoveWindow(hOut, m + lblw + g, saveY + (btnH - editH) / 2, ew, editH, TRUE);
        MoveWindow(hDither, m + lblw + g + ew + g, saveY, 64, btnH, TRUE);
        MoveWindow(hConvert, cw - m - 72, saveY, 72, btnH, TRUE);
    } else {
        /* One view at a time. The top row carries the folder and the view switch. */
        MoveWindow(hView, cw - m - 64, top, 64, btnH, TRUE);
        SetWindowText(hView, showpreview ? "Lis&t" : "Pre&view");
        MoveWindow(hFolder, m, top + (btnH - lineH) / 2, cw - 3 * m - 64, lineH, TRUE);
        listY = top + btnH + g;
        factY = areaBottom - 2 * lineH;
        MoveWindow(hList, m, listY, cw - 2 * m, factY - 2 - listY, TRUE);
        MoveWindow(hFact1, m, factY, cw - 2 * m, lineH, TRUE);
        MoveWindow(hFact2, m, factY + lineH, cw - 2 * m, lineH, TRUE);
        previewY = top + btnH + g;
        MoveWindow(hPreview, m, previewY, cw - 2 * m, areaBottom - previewY, TRUE);
        if (showpreview) {
            /* Full size sits in the top row; each button of the picture gets a row. */
            MoveWindow(hFull, m, top, 84, btnH, TRUE);
            MoveWindow(hPaint, m, saveY, cw - 2 * m, btnH, TRUE);
            MoveWindow(hWall, m, btnY, cw - 2 * m, btnH, TRUE);
        } else {
            MoveWindow(hDither, m, btnY, 64, btnH, TRUE);
            MoveWindow(hConvert, cw - m - 72, btnY, 72, btnH, TRUE);
            ew = cw - 2 * m - lblw - g;
            MoveWindow(hSaveLbl, m, saveY + (btnH - lineH) / 2, lblw, lineH, TRUE);
            MoveWindow(hOut, m + lblw + g, saveY + (btnH - editH) / 2, ew, editH, TRUE);
        }
    }
    ShowWindow(hFolder, showbrowse ? SW_SHOW : SW_HIDE);
    ShowWindow(hList, showbrowse ? SW_SHOW : SW_HIDE);
    ShowWindow(hFact1, showbrowse ? SW_SHOW : SW_HIDE);
    ShowWindow(hFact2, showbrowse ? SW_SHOW : SW_HIDE);
    ShowWindow(hPreview, showprev ? SW_SHOW : SW_HIDE);
    ShowWindow(hPaint, showprev ? SW_SHOW : SW_HIDE);
    ShowWindow(hWall, showprev ? SW_SHOW : SW_HIDE);
    ShowWindow(hFull, showprev ? SW_SHOW : SW_HIDE);
    ShowWindow(hView, wide ? SW_HIDE : SW_SHOW);
    ShowWindow(hSaveLbl, showbrowse ? SW_SHOW : SW_HIDE);
    ShowWindow(hOut, showbrowse ? SW_SHOW : SW_HIDE);
    ShowWindow(hDither, showbrowse ? SW_SHOW : SW_HIDE);
    ShowWindow(hConvert, showbrowse ? SW_SHOW : SW_HIDE);
}

/* The preview paints only the picture rows that are revealed and visible. */
long FAR PASCAL PreviewProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        RECT rc;
        int k, pw, ph, ox, oy;

        BeginPaint(w, &ps);
        GetClientRect(w, &rc);
        if (haspic) {
            pvgeom(rc.right, rc.bottom, &k, &pw, &ph);
            ox = (rc.right - pw) / 2;
            oy = (rc.bottom - ph) / 2;
            fillrest(ps.hdc, &ps.rcPaint, ox, oy, ox + pw, oy + revealed);
            drawsampled(ps.hdc, ox, oy, &ps.rcPaint, k, pw, revealed);
        } else {
            FillRect(ps.hdc, &ps.rcPaint, (HBRUSH)GetStockObject(WHITE_BRUSH));
            paintnohint(ps.hdc);
        }
        EndPaint(w, &ps);
        return 0;
    }
    case WM_TIMER:
        if (wp == REVEAL_TIMER) {
            revealstep();
        }
        return 0;
    case WM_SIZE:
        InvalidateRect(w, NULL, TRUE);
        return 0;
    case WM_LBUTTONDOWN:
        SetFocus(w);
        return 0;
    }
    return DefWindowProc(w, m, wp, lp);
}

/* Full size: the picture at its true device size, centred, until a key or click. */
long FAR PASCAL FullProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        RECT rc;
        int ox, oy;

        BeginPaint(w, &ps);
        GetClientRect(w, &rc);
        ox = (rc.right - devwidth()) / 2;
        oy = (rc.bottom - pich) / 2;
        fillrest(ps.hdc, &ps.rcPaint, ox, oy, ox + devwidth(), oy + pich);
        drawpic(ps.hdc, ox, oy, &ps.rcPaint, pich);
        EndPaint(w, &ps);
        return 0;
    }
    case WM_KEYDOWN:
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
        DestroyWindow(w);
        return 0;
    case WM_DESTROY:
        hFullWnd = NULL;
        SetFocus(hMain);
        return 0;
    }
    return DefWindowProc(w, m, wp, lp);
}

/* Slim progress bar: an outline with a navy fill, painted only when it changes. */
long FAR PASCAL GifBarProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case BAR_SET: {
        RECT rc, inr, grown;
        int old = barpct;
        long inw;

        barpct = iclamp((int)wp, 0, 100);
        if (barpct == old) {
            return 0;
        }
        GetClientRect(w, &rc);
        inr = rc;
        InflateRect(&inr, -1, -1);
        inw = inr.right - inr.left;
        if (barpct > old) {
            /* Paint from one pixel before the old edge to one after the new one,
             * using the same rounding as the fill below, so no pixel is missed.
             */
            grown = rc;
            grown.left = imax(rc.left, (int)(inr.left + inw * old / 100) - 1);
            grown.right = imin(rc.right, (int)(inr.left + inw * barpct / 100) + 1);
            InvalidateRect(w, &grown, FALSE);
        } else {
            InvalidateRect(w, NULL, FALSE);
        }
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        RECT rc, in, fill, clip;
        int fw;

        BeginPaint(w, &ps);
        GetClientRect(w, &rc);
        FrameRect(ps.hdc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
        in = rc;
        InflateRect(&in, -1, -1);
        fw = (int)((long)(in.right - in.left) * barpct / 100);
        fill = in;
        fill.right = in.left + fw;
        if (IntersectRect(&clip, &in, &ps.rcPaint)) {
            FillRect(ps.hdc, &clip, (HBRUSH)GetStockObject(WHITE_BRUSH));
        }
        if (IntersectRect(&clip, &fill, &ps.rcPaint)) {
            FillRect(ps.hdc, &clip, barBrush);
        }
        EndPaint(w, &ps);
        return 0;
    }
    }
    return DefWindowProc(w, m, wp, lp);
}

/* Status text that wraps onto two lines. */
long FAR PASCAL GifStatProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        RECT rc;
        char text[160];

        BeginPaint(w, &ps);
        GetClientRect(w, &rc);
        FillRect(ps.hdc, &ps.rcPaint, (HBRUSH)GetStockObject(WHITE_BRUSH));
        GetWindowText(w, text, sizeof(text));
        SetBkMode(ps.hdc, TRANSPARENT);
        DrawText(ps.hdc, text, -1, &rc, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
        EndPaint(w, &ps);
        return 0;
    }
    }
    return DefWindowProc(w, m, wp, lp);
}

static void createcontrols(HWND w, HINSTANCE inst)
{
    hFolder = CreateWindow("STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT,
                           0, 0, 0, 0, w, (HMENU)IDC_FOLDER, inst, NULL);
    hList = CreateWindow("LISTBOX", "",
                         WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | WS_TABSTOP |
                         LBS_NOTIFY | LBS_HASSTRINGS,
                         0, 0, 0, 0, w, (HMENU)IDC_LIST, inst, NULL);
    hFact1 = CreateWindow("STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT,
                          0, 0, 0, 0, w, (HMENU)IDC_FACT1, inst, NULL);
    hFact2 = CreateWindow("STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT,
                          0, 0, 0, 0, w, (HMENU)IDC_FACT2, inst, NULL);
    hSaveLbl = CreateWindow("STATIC", "&Save as:", WS_CHILD | WS_VISIBLE | SS_LEFT,
                            0, 0, 0, 0, w, (HMENU)IDC_SAVELBL, inst, NULL);
    hOut = CreateWindow("EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP |
                        ES_AUTOHSCROLL, 0, 0, 0, 0, w, (HMENU)IDC_OUT, inst, NULL);
    SendMessage(hOut, EM_LIMITTEXT, PATHLEN - 1, 0L);
    hDither = CreateWindow("BUTTON", "&Dither", WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                           BS_AUTOCHECKBOX, 0, 0, 0, 0, w, (HMENU)IDC_DITHER, inst, NULL);
    hConvert = CreateWindow("BUTTON", "&Convert", WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                            BS_DEFPUSHBUTTON, 0, 0, 0, 0, w, (HMENU)IDC_CONVERT, inst, NULL);
    hPreview = CreateWindow("GifPreview", "", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP,
                            0, 0, 0, 0, w, (HMENU)IDC_PREVIEW, inst, NULL);
    hPaint = CreateWindow("BUTTON", "&Paintbrush", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                          0, 0, 0, 0, w, (HMENU)IDC_PAINT, inst, NULL);
    hWall = CreateWindow("BUTTON", "&Wallpaper", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                         0, 0, 0, 0, w, (HMENU)IDC_WALL, inst, NULL);
    hFull = CreateWindow("BUTTON", "&Full size", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                         0, 0, 0, 0, w, (HMENU)IDC_FULL, inst, NULL);
    hView = CreateWindow("BUTTON", "Pre&view", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                         0, 0, 0, 0, w, (HMENU)IDC_VIEW, inst, NULL);
    hBar = CreateWindow("GifBar", "", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, w, NULL, inst, NULL);
    hStatus = CreateWindow("GifStat", "", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, w, NULL, inst,
                           NULL);
}

static void readprefs(void)
{
    char *dot;
    char exe[PATHLEN], fallback[PATHLEN];

    /* Default folder: the folder GIFLOAD runs from, where samples are put. */
    if (GetModuleFileName(instance, exe, sizeof(exe)) && (dot = strrchr(exe, '\\')) != NULL) {
        *dot = 0;
        strcpy(fallback, exe);
    } else {
        strcpy(fallback, "C:\\");
    }
    GetPrivateProfileString("GIFLOAD", "Folder", fallback, folder, sizeof(folder),
                            "GIFLOAD.INI");
    dither = GetPrivateProfileInt("GIFLOAD", "Dither", 0, "GIFLOAD.INI");
    if (access(folder, 0)) {
        strcpy(folder, "C:\\");
    }
}

static void setupmode(HWND w)
{
    HDC dc = GetDC(w);
    int colors = GetDeviceCaps(dc, NUMCOLORS);
    int width = GetDeviceCaps(dc, HORZRES);
    TEXTMETRIC tm;

    GetTextMetrics(dc, &tm);
    ReleaseDC(w, dc);
    lineH = tm.tmHeight + tm.tmExternalLeading;
    btnH = lineH + 9;
    editH = lineH + 6;
    statusH = 2 * lineH + 2;
    colormode = colors == 2 ? 2 : colors == 4 ? (width >= 640 ? 5 : 4) : 16;
    if (width <= 160) {
        numNum = 1;
        numDen = 2;
    } else if (width >= 640) {
        numNum = 2;
        numDen = 1;
    } else {
        numNum = numDen = 1;
    }
}

long FAR PASCAL WndProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_CREATE:
        setupmode(w);
        createcontrols(w, instance);
        readprefs();
        SendMessage(hDither, BM_SETCHECK, dither, 0L);
        setstatus("Pick a GIF. Enter opens folders; Escape closes.");
        fillist();
        return 0;
    case WM_SIZE:
        setreveal(wp != SIZEICONIC);
        layout();
        return 0;
    case WM_ACTIVATE:
        /* Leaving: remember which control had the keyboard. Windows gives it to the
         * main window on return, and WM_SETFOCUS passes it on.
         */
        if (wp == WA_INACTIVE && GetFocus() && IsChild(w, GetFocus())) {
            hFocus = GetFocus();
        }
        setreveal(wp != WA_INACTIVE);
        break;
    case WM_SETFOCUS:
        SetFocus(hFocus && IsWindowVisible(hFocus) ? hFocus : showpreview ? hPreview : hList);
        return 0;
    case WM_NEXTDLGCTL: {
        /* Tab and Alt+letter. A dialog box does this itself; a plain window must. */
        HWND next = LOWORD(lp) ? (HWND)wp : GetNextDlgTabItem(w, GetFocus(), wp);

        if (next) {
            SetFocus(next);
            if (next == hOut) {
                SendMessage(hOut, EM_SETSEL, 0, MAKELONG(0, 32767));
            }
        }
        return 0;
    }
    case WM_CTLCOLOR:
        if (HIWORD(lp) == CTLCOLOR_STATIC || (HWND)LOWORD(lp) == hDither) {
            SetBkColor((HDC)wp, RGB(255, 255, 255));
            SetTextColor((HDC)wp, RGB(0, 0, 0));
            return (long)(HBRUSH)GetStockObject(WHITE_BRUSH);
        }
        break;
    case WM_COMMAND:
        if (busy) {
            return 0;
        }
        switch (wp) {
        case IDC_LIST:
            if (HIWORD(lp) == LBN_SELCHANGE) {
                selchanged();
            } else if (HIWORD(lp) == LBN_DBLCLK) {
                pickitem();
            }
            break;
        case IDC_DITHER:
            dither = SendMessage(hDither, BM_GETCHECK, 0, 0L) == 1;
            savedither();
            break;
        case IDC_CONVERT:
            convert();
            break;
        case IDC_PAINT:
            if (openbmp()) {
                DestroyWindow(w);
            }
            break;
        case IDC_WALL:
            setwallpaper();
            break;
        case IDC_FULL:
            showfull();
            break;
        case IDC_VIEW:
            showpreview = !showpreview;
            layout();
            SetFocus(showpreview ? hPreview : hList);
            break;
        }
        return 0;
    case WM_CLOSE:
        if (busy) {
            return 0;
        }
        if (hFullWnd) {
            DestroyWindow(hFullWnd);
        }
        break;
    case WM_DESTROY:
        setreveal(0);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(w, m, wp, lp);
}

static int registerall(HINSTANCE inst)
{
    WNDCLASS wc;

    wc.style = 0;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = inst;
    wc.hIcon = LoadIcon(inst, "GIFLOAD");
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
    wc.lpszMenuName = NULL;
    wc.lpfnWndProc = WndProc;
    wc.lpszClassName = "GifImport";
    if (!RegisterClass(&wc)) {
        return 0;
    }
    wc.hIcon = NULL;
    wc.lpfnWndProc = PreviewProc;
    wc.lpszClassName = "GifPreview";
    if (!RegisterClass(&wc)) {
        return 0;
    }
    wc.lpfnWndProc = FullProc;
    wc.lpszClassName = "GifFull";
    if (!RegisterClass(&wc)) {
        return 0;
    }
    wc.lpfnWndProc = GifBarProc;
    wc.lpszClassName = "GifBar";
    if (!RegisterClass(&wc)) {
        return 0;
    }
    wc.lpfnWndProc = GifStatProc;
    wc.lpszClassName = "GifStat";
    return RegisterClass(&wc) != 0;
}

/* Keys for a plain window. Runs before IsDialogMessage, which would otherwise use
 * the arrow keys to move between controls and never pass them to the preview.
 */
static int handlekey(MSG *msg)
{
    HWND f;
    char path[PATHLEN];
    WPARAM k = msg->wParam;

    if (msg->message != WM_KEYDOWN) {
        return 0;
    }
    if (k == VK_ESCAPE) {
        if (hFullWnd || busy) {
            return 0;
        }
        SendMessage(hMain, WM_CLOSE, 0, 0L);
        return 1;
    }
    f = GetFocus();
    if (f == hPreview) {
        if (k == 'F') {
            showfull();
            return 1;
        }
        return 0;
    }
    if (!f || busy) {
        return 0;
    }
    if (k == VK_BACK && f == hList) {
        strcpy(path, folder);
        parentdir(path);
        setfolder(path);
        return 1;
    }
    if (k != VK_RETURN) {
        return 0;
    }
    if (f == hList) {
        pickitem();
        return 1;
    }
    if (f == hOut) {
        convert();
        return 1;
    }
    /* Enter presses the focused push button; check boxes keep Space. */
    if (f == hConvert || f == hPaint || f == hWall || f == hFull || f == hView) {
        SendMessage(hMain, WM_COMMAND, GetDlgCtrlID(f), (LPARAM)f);
        return 1;
    }
    return 0;
}

int PASCAL WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{
    MSG msg;
    int width, height;

    SetErrorMode(1);            /* an empty drive is an error for us, not a box from Windows */
    instance = inst;
    if (!prev && !registerall(inst)) {
        return 1;
    }
    barBrush = CreateSolidBrush(RGB(0, 0, 128));
    if (!barBrush) {
        return 2;
    }
    width = GetSystemMetrics(SM_CXSCREEN) < 600 ? GetSystemMetrics(SM_CXSCREEN) : 520;
    height = GetSystemMetrics(SM_CYSCREEN);
    hMain = CreateWindow("GifImport", "GIF to BMP",
                         WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_THICKFRAME |
                         WS_CLIPCHILDREN,
                         0, 0, width, height, NULL, NULL, inst, NULL);
    if (!hMain) {
        DeleteObject(barBrush);
        return 2;
    }
    ShowWindow(hMain, show);
    UpdateWindow(hMain);
    SetFocus(hList);
    while (GetMessage(&msg, NULL, 0, 0)) {
        if (handlekey(&msg)) {
            continue;
        }
        if (!IsDialogMessage(hMain, &msg)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
    DeleteObject(barBrush);
    return (int)msg.wParam;
}
