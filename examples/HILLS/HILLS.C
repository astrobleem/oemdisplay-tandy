/*
 * HILLS: a small chooser for the wallpaper pictures beside this program.
 *
 * It lists the scenes that have a picture for the current screen mode and shows a
 * preview read straight from the BMP file: every second pixel of every second row,
 * so 80, 160 or 320 pixels wide and 100 rows. "Use this" sets [desktop] Wallpaper
 * in WIN.INI. The first "Use this" saves the old Wallpaper and TileWallpaper
 * values in HILLS.INI, so "Put back" restores exactly what was there, including
 * "nothing".
 *
 * It stays quick: no timers, no animation and no preview bitmap kept in memory.
 * The preview is painted in four strips, and only the preview and the status
 * line are drawn again when the choice changes. The window does not erase itself.
 */
#define WINVER 0x0300
#include <windows.h>
#include <string.h>
#include "HILLS.H"

#define SCENES       5
#define MODES        5
#define PREV_STEP    2          /* every second pixel and every second row */
#define PREV_ROWS    100        /* 200 picture rows, every second one */
#define STRIP_ROWS   25         /* four strips of 25 rows each */
#define WIN_PATH_MAX 120        /* longest picture path this program writes to WIN.INI */
#define ABSENT       "@absent@"

typedef struct {
    BITMAPINFOHEADER bih;
    RGBQUAD pal[16];
} HILLBI;

static char *gSceneName[SCENES] = {"Meadow", "Dusk", "Night", "Winter", "Coast"};
static char *gSceneCode[SCENES] = {"HILL", "DUSK", "NITE", "SNOW", "COAS"};
static char *gModeCode[MODES] = {"160", "320", "32C", "64C", "64M"};
static char *gModeText[MODES] = {
    "160x200, 16 colors", "320x200, 16 colors", "320x200, 4 colors",
    "640x200, 4 colors", "640x200, black and white"
};
/* The sixteen Tandy colors, in RGBQUAD order (blue, green, red, reserved). */
static RGBQUAD gPalette[16] = {
    {0, 0, 0, 0}, {170, 0, 0, 0}, {0, 170, 0, 0}, {170, 170, 0, 0},
    {0, 0, 170, 0}, {170, 0, 170, 0}, {0, 85, 170, 0}, {170, 170, 170, 0},
    {85, 85, 85, 0}, {255, 85, 85, 0}, {85, 255, 85, 0}, {255, 255, 85, 0},
    {85, 85, 255, 0}, {255, 85, 255, 0}, {85, 255, 255, 0}, {255, 255, 255, 0}
};

static HINSTANCE gInst;
static HWND gMain, gList, gUse, gPut, gClose, gPrevWnd;
static int gScreenW = 0;
static int gMode = -1;              /* index into gModeCode, or -1 */
static int gSel = -1;               /* scene index being previewed, or -1 */
static int gCount = 0;
static int gStart = 0;              /* list row to start on */
static HWND gFocus;                 /* control to return to */
static int gAvail[SCENES];          /* scene index for each list row */

/* Layout in client pixels, set once by ChooseLayout(). */
static int gCW, gCH;                /* client size of the chooser */
static int gListX, gListY, gListW, gListH;
static int gPrevX, gPrevW;          /* preview picture: left edge and width */
static RECT gModeRC, gStatRC;       /* mode line and status line boxes */
static int gBtnX[3], gBtnW[3], gBtnY, gBtnH;
static char *gUseText;

static char gDir[120];              /* program folder with a trailing backslash */
static char gStatus[160];
static int gPrevOK = 0;             /* header of the previewed BMP was read */
static long gPrevOff;               /* offset of the pixel data in the BMP */
static int gPrevBpp;                /* 1 or 4 bits per pixel in the BMP */
static int gPrevStride;             /* bytes per BMP row */
static int gPrevRow;                /* bytes per preview row, DWORD aligned */
static char gPrevPath[160];
static HILLBI gBI;
static unsigned char gHdr[64];

/* ----- small helpers ----- */

static long Le32(unsigned char *p)
{
    return (long)p[0] | ((long)p[1] << 8) | ((long)p[2] << 16) | ((long)p[3] << 24);
}

static int ModeIndex(int w, int colors)
{
    if (w == 160 && colors == 16) return 0;
    if (w == 320 && colors == 16) return 1;
    if (w == 320 && colors == 4) return 2;
    if (w == 640 && colors == 4) return 3;
    if (w == 640 && colors == 2) return 4;
    return -1;
}

/* Where everything sits. The 160 screen stacks the list above the preview; the
 * 320 and 640 screens put the list at the left and the preview at the right. */
static void ChooseLayout(void)
{
    int bw, i;

    gPrevW = gScreenW / PREV_STEP;
    if (gScreenW <= 160) {
        gCW = 156;
        gCH = 180;
        gListX = 4;  gListY = 4;  gListW = 68; gListH = 74;
        gPrevX = 74;
        SetRect(&gModeRC, 4, 108, gCW - 4, 119);
        SetRect(&gStatRC, 4, 120, gCW - 4, 158);
        gBtnY = 160;  gBtnH = 18;
        gBtnX[0] = 4;   gBtnW[0] = 38;
        gBtnX[1] = 46;  gBtnW[1] = 62;
        gBtnX[2] = 112; gBtnW[2] = 40;
        gUseText = "Use";
    } else {
        gCW = (gScreenW <= 320) ? 292 : 440;
        gCH = 142;
        gListX = 4;  gListY = 4;  gListW = 96; gListH = 68;
        gPrevX = gCW - 4 - (gPrevW + 2);
        SetRect(&gModeRC, 4, 76, 100, 102);
        SetRect(&gStatRC, 4, 107, gCW - 4, 121);
        gBtnY = 123;  gBtnH = 18;
        bw = (gCW - 16) / 3;
        for (i = 0; i < 3; i++) {
            gBtnX[i] = 4 + i * (bw + 4);
            gBtnW[i] = bw;
        }
        gUseText = "Use this";
    }
}

static void SetStatus(char *text)
{
    /* Only the status box is painted again, never the whole window. */
    strcpy(gStatus, text);
    InvalidateRect(gMain, &gStatRC, FALSE);
}

static void PictureName(int scene, char *name)
{
    /* wsprintf reads %s as a far pointer, so every string is cast (small model). */
    wsprintf(name, "%s%s.BMP", (LPSTR)gSceneCode[scene], (LPSTR)gModeCode[gMode]);
}

static void PicturePath(int scene, char *path)
{
    char name[16];

    PictureName(scene, name);
    strcpy(path, gDir);
    strcat(path, name);
}

static int PictureExists(int scene)
{
    char path[160];
    HFILE hf;

    PicturePath(scene, path);
    hf = _lopen(path, OF_READ);
    if (hf == HFILE_ERROR) return 0;
    _lclose(hf);
    return 1;
}

/* ----- the folder, the list and the preview ----- */

static void FindFolder(void)
{
    char path[160];
    int n;

    GetModuleFileName(gInst, path, sizeof(path));
    n = strlen(path);
    while (n > 0 && path[n - 1] != '\\') n--;
    path[n] = 0;
    if (n >= sizeof(gDir)) {
        gDir[0] = 0;
    } else {
        strcpy(gDir, path);
    }
}

/* Lists the scenes that have a picture here, and starts on the one in use. */
static void FillList(void)
{
    char used[160], name[16];
    int i;

    GetProfileString("desktop", "Wallpaper", "", used, sizeof(used));
    AnsiUpper(used);
    SendMessage(gList, LB_RESETCONTENT, 0, 0L);
    gCount = 0;
    if (gMode < 0) return;
    for (i = 0; i < SCENES; i++) {
        if (PictureExists(i)) {
            SendMessage(gList, LB_ADDSTRING, 0, (LONG)(LPSTR)gSceneName[i]);
            PictureName(i, name);
            if (gCount == 0 || strstr(used, name)) gStart = gCount;
            gAvail[gCount] = i;
            gCount++;
        }
    }
}

/* Read the header only; the pixels are read again for each paint. */
static int LoadPreview(int scene)
{
    HFILE hf;
    long w, h;
    BITMAPINFOHEADER FAR *bih;

    gPrevOK = 0;
    PicturePath(scene, gPrevPath);
    hf = _lopen(gPrevPath, OF_READ);
    if (hf == HFILE_ERROR) return 0;
    if (_lread(hf, (LPSTR)gHdr, 54) != 54) {
        _lclose(hf);
        return 0;
    }
    _lclose(hf);
    gPrevOff = Le32(gHdr + 10);
    w = Le32(gHdr + 18);
    h = Le32(gHdr + 22);
    gPrevBpp = gHdr[28] | (gHdr[29] << 8);
    if (w != gScreenW || h != 200 || (gPrevBpp != 1 && gPrevBpp != 4)) return 0;
    gPrevStride = (int)(((w * gPrevBpp + 31) / 32) * 4);
    gPrevRow = ((gPrevW + 1) / 2 + 3) & ~3;
    bih = (BITMAPINFOHEADER FAR *)&gBI.bih;
    bih->biSize = sizeof(BITMAPINFOHEADER);
    bih->biWidth = gPrevW;
    bih->biHeight = STRIP_ROWS;
    bih->biPlanes = 1;
    bih->biBitCount = 4;
    bih->biCompression = BI_RGB;
    bih->biSizeImage = (DWORD)gPrevRow * STRIP_ROWS;
    bih->biClrUsed = 16;
    bih->biClrImportant = 16;
    gPrevOK = 1;
    return 1;
}

/* Two dots of the preview from one row of the file: picture pixels 4b and 4b + 2. */
static void PackRow(unsigned char *dst, unsigned char *row, int pairs)
{
    int b, v;

    if (gPrevBpp == 4) {
        for (b = 0; b < pairs; b++, row += 2) *dst++ = (row[0] & 0xF0) | (row[1] >> 4);
        return;
    }
    for (b = 0; b < pairs; b++) {
        v = (b & 1) ? row[b >> 1] : row[b >> 1] >> 4;
        *dst++ = (unsigned char)(((v & 8) ? 0xF0 : 0) | ((v & 2) ? 0x0F : 0));
    }
}

/* Paint straight to the screen in strips of sampled rows. Each strip is read from the
 * file, packed into one small buffer and drawn at once. BMP rows run bottom to top, in
 * the file and in the strip. */
static void PaintPreview(HDC hdc)
{
    static unsigned char strip[STRIP_ROWS * 160], row[320];
    HFILE hf;
    int top, r;

    if (!gPrevOK) return;
    hf = _lopen(gPrevPath, OF_READ);
    if (hf == HFILE_ERROR) return;
    for (top = 0; top < PREV_ROWS; top += STRIP_ROWS) {
        for (r = 0; r < STRIP_ROWS; r++) {
            _llseek(hf, gPrevOff + (199L - (top + r) * PREV_STEP) * gPrevStride, 0);
            if (_lread(hf, (LPSTR)row, gPrevStride) != gPrevStride) break;
            PackRow(strip + (STRIP_ROWS - 1 - r) * gPrevRow, row, gPrevW / 2);
        }
        SetDIBitsToDevice(hdc, 0, top, gPrevW, STRIP_ROWS, 0, 0, 0, STRIP_ROWS,
                          (LPSTR)strip, (BITMAPINFO FAR *)&gBI, DIB_RGB_COLORS);
    }
    _lclose(hf);
}

/* ----- the choice: show it, use it, put it back ----- */

static void ShowScene(void)
{
    int r;

    if (gSel < 0) {
        EnableWindow(gUse, FALSE);
        return;
    }
    r = LoadPreview(gSel);
    InvalidateRect(gPrevWnd, NULL, FALSE);
    if (r != 1) {
        SetStatus("Could not read that picture. Choose another.");
        EnableWindow(gUse, FALSE);
        return;
    }
    /* Choosing a scene only shows its preview; an old message is cleared once. */
    if (gStatus[0]) SetStatus("");
    EnableWindow(gUse, strlen(gDir) + 12 <= WIN_PATH_MAX);
}

static void SaveOldSetting(char *key, char *flag)
{
    char value[160];

    GetProfileString("desktop", key, ABSENT, value, sizeof(value));
    if (strcmp(value, ABSENT) == 0) {
        WritePrivateProfileString("Backup", flag, "0", "HILLS.INI");
    } else {
        WritePrivateProfileString("Backup", flag, "1", "HILLS.INI");
        WritePrivateProfileString("Backup", key, value, "HILLS.INI");
    }
}

static void DoUse(void)
{
    char path[160];

    if (gSel < 0) return;
    if (strlen(gDir) + 12 > WIN_PATH_MAX) {
        SetStatus("WIN.INI path too long. Use a shorter folder.");
        EnableWindow(gUse, FALSE);
        return;
    }
    if (GetPrivateProfileInt("Backup", "Saved", 0, "HILLS.INI") == 0) {
        SaveOldSetting("Wallpaper", "WallSet");
        SaveOldSetting("TileWallpaper", "TileSet");
        WritePrivateProfileString("Backup", "Saved", "1", "HILLS.INI");
    }
    PicturePath(gSel, path);
    WriteProfileString("desktop", "Wallpaper", path);
    WriteProfileString("desktop", "TileWallpaper", "0");
    SetStatus("Saved. It shows at the next start.");
}

static void RestoreOne(char *key, char *flag)
{
    char value[160], set[8];

    GetPrivateProfileString("Backup", flag, "0", set, sizeof(set), "HILLS.INI");
    if (set[0] == '1') {
        GetPrivateProfileString("Backup", key, "", value, sizeof(value), "HILLS.INI");
        WriteProfileString("desktop", key, value);
    } else {
        WriteProfileString("desktop", key, NULL);     /* absent before: remove it */
    }
}

static void DoPut(void)
{
    if (GetPrivateProfileInt("Backup", "Saved", 0, "HILLS.INI") == 0) {
        SetStatus("Nothing to put back.");
        return;
    }
    RestoreOne("Wallpaper", "WallSet");
    RestoreOne("TileWallpaper", "TileSet");
    WritePrivateProfileString("Backup", NULL, NULL, "HILLS.INI");
    SetStatus("Restored. It applies at the next start.");
}

/* ----- windows ----- */

static void MakeChildren(HWND hwnd)
{
    gList = CreateWindow("LISTBOX", NULL,
                         WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP |
                         WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                         gListX, gListY, gListW, gListH, hwnd, (HMENU)IDC_LIST, gInst, NULL);
    gPrevWnd = CreateWindow("HillsPreview", NULL, WS_CHILD | WS_VISIBLE | WS_BORDER,
                            gPrevX, 4, gPrevW + 2, PREV_ROWS + 2, hwnd, NULL, gInst, NULL);
    gUse = CreateWindow("BUTTON", gUseText,
                        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                        gBtnX[0], gBtnY, gBtnW[0], gBtnH, hwnd, (HMENU)IDC_USE, gInst, NULL);
    gPut = CreateWindow("BUTTON", "Put back",
                        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                        gBtnX[1], gBtnY, gBtnW[1], gBtnH, hwnd, (HMENU)IDC_PUT, gInst, NULL);
    gClose = CreateWindow("BUTTON", "Close",
                          WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                          gBtnX[2], gBtnY, gBtnW[2], gBtnH, hwnd, (HMENU)IDC_CLOSE, gInst, NULL);
}

static void PaintMain(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC hdc;
    char *modeText;

    hdc = BeginPaint(hwnd, &ps);
    /* The window does not erase itself: its background is painted here, only
     * inside the part that needs it. */
    FillRect(hdc, &ps.rcPaint, GetStockObject(WHITE_BRUSH));
    SetBkMode(hdc, TRANSPARENT);
    modeText = (gMode >= 0) ? gModeText[gMode] : "Unknown screen mode";
    DrawText(hdc, modeText, -1, &gModeRC, DT_WORDBREAK | DT_NOPREFIX | DT_LEFT);
    DrawText(hdc, gStatus, -1, &gStatRC, DT_WORDBREAK | DT_NOPREFIX | DT_LEFT);
    EndPaint(hwnd, &ps);
}

long FAR PASCAL PreviewProc(HWND hwnd, unsigned msg, WORD wParam, LONG lParam)
{
    PAINTSTRUCT ps;
    HDC hdc;

    switch (msg) {
    case WM_ERASEBKGND:
        return 1L;
    case WM_PAINT:
        hdc = BeginPaint(hwnd, &ps);
        PaintPreview(hdc);
        EndPaint(hwnd, &ps);
        return 0L;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

long FAR PASCAL WndProc(HWND hwnd, unsigned msg, WORD wParam, LONG lParam)
{
    int idx;

    switch (msg) {
    case WM_CREATE:
        gMain = hwnd;
        MakeChildren(hwnd);
        FillList();
        if (gCount > 0) {
            SendMessage(gList, LB_SETCURSEL, gStart, 0L);
            gSel = gAvail[gStart];
            ShowScene();
            SetStatus(gUseText[3] ? "Choose a scene, then Use this." : "Choose a scene, then Use.");
        } else {
            gSel = -1;
            if (gMode < 0) {
                SetStatus("No pictures for this mode. See README.MD.");
            } else {
                SetStatus("No pictures here. Change mode and restart.");
            }
            EnableWindow(gUse, FALSE);
        }
        return 0L;
    /* A dialog box looks after the keyboard by itself; a plain window has to pass it
     * to its controls, and back to the same one after another program was in front. */
    case WM_ACTIVATE:
        if (!wParam && IsChild(hwnd, GetFocus())) gFocus = GetFocus();
        break;
    case WM_SETFOCUS:
        SetFocus(gFocus ? gFocus : gList);
        return 0L;
    case WM_NEXTDLGCTL: {
        HWND next = LOWORD(lParam) ? (HWND)wParam : GetNextDlgTabItem(hwnd, GetFocus(), wParam);
        if (next) SetFocus(next);
        return 0L;
    }
    case WM_COMMAND:
        if (wParam == IDC_LIST && HIWORD(lParam) == LBN_SELCHANGE) {
            idx = (int)SendMessage(gList, LB_GETCURSEL, 0, 0L);
            gSel = (idx >= 0 && idx < gCount) ? gAvail[idx] : -1;
            ShowScene();
        } else if (wParam == IDC_USE) {
            DoUse();
        } else if (wParam == IDC_PUT) {
            DoPut();
        } else if (wParam == IDC_CLOSE || wParam == IDCANCEL) {
            DestroyWindow(hwnd);
        }
        return 0L;
    case WM_ERASEBKGND:
        return 1L;
    case WM_PAINT:
        PaintMain(hwnd);
        return 0L;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0L;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

int PASCAL WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{
    WNDCLASS wc;
    MSG msg;
    HDC hdc;
    HWND hwnd;
    RECT rc;
    int colors, i;
    /* WS_OVERLAPPED is zero in Windows 3.0, so the caption is named here. */
    DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;

    gInst = inst;
    gScreenW = GetSystemMetrics(SM_CXSCREEN);
    hdc = GetDC(NULL);
    colors = GetDeviceCaps(hdc, NUMCOLORS);
    ReleaseDC(NULL, hdc);
    gMode = ModeIndex(gScreenW, colors);
    ChooseLayout();
    for (i = 0; i < 16; i++) gBI.pal[i] = gPalette[i];
    FindFolder();

    if (!prev) {
        wc.style = 0;
        wc.lpfnWndProc = WndProc;
        wc.cbClsExtra = 0;
        wc.cbWndExtra = 0;
        wc.hInstance = inst;
        wc.hIcon = LoadIcon(inst, "HILLS");
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszMenuName = NULL;
        wc.lpszClassName = "HillsMain";
        if (!RegisterClass(&wc)) return 0;
        wc.lpfnWndProc = PreviewProc;
        wc.hIcon = NULL;
        wc.hbrBackground = NULL;
        wc.lpszClassName = "HillsPreview";
        if (!RegisterClass(&wc)) return 0;
    }

    rc.left = 0;
    rc.top = 0;
    rc.right = gCW;
    rc.bottom = gCH;
    AdjustWindowRect(&rc, style, FALSE);
    hwnd = CreateWindow("HillsMain", "Wallpaper", style, CW_USEDEFAULT, 0,
                        rc.right - rc.left, rc.bottom - rc.top, NULL, NULL, inst, NULL);
    if (!hwnd) return 0;
    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    while (GetMessage(&msg, NULL, 0, 0)) {
        /* Enter means "Use this" from the list or from that button. The dialog
         * manager's default-button path does not work for this plain window. */
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN &&
            (GetFocus() == gUse || GetFocus() == gList)) {
            if (IsWindowEnabled(gUse)) DoUse();
            continue;
        }
        if (!IsDialogMessage(gMain, &msg)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
    return msg.wParam;
}
