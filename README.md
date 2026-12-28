# Windows XT

**A colorful little Windows desktop for an 8088 Tandy.**

Windows XT brings color graphics, a compact Start-menu desktop, games and
utilities to Windows 3.0 real mode on the original Tandy 1000 EX/HX.

**[Watch the Windows XT overview video](https://youtu.be/A1i9R6zSxHY)**

| Startup | Desktop | Shutdown |
| --- | --- | --- |
| <img src="docs/PROMO/XTWAVE.GIF" alt="Windows XT animated startup" width="260"> | <img src="examples/HILLS/HILL320.PNG" alt="Tandy Start with optional green hill wallpaper" width="260"> | <img src="docs/PROMO/XTEXIT.PNG" alt="Windows XT moon-and-stars shutdown screen" width="260"> |

[Get started](#get-started) · [Other machines](#other-machines) ·
[All downloads](docs/DOWNLOADS.MD) · [Screenshots](docs/SHOWCASE.MD) ·
[Live display previews](docs/LIVE-DISPLAY.MD) ·
[Fix a problem](docs/TROUBLE.MD) · [Go back](docs/UNINSTALL.MD) · [Changes](docs/CHANGES.MD)

## New on the Tandy desktop

| 320×200 desktop | Smaller Run and Exit dialogs | 160×200 live |
| --- | --- | --- |
| [<img src="docs/SHOTS/LIVEWIDTH/desktop-320.png" alt="Windows XT with a compact proportional Start bar, Calculator and Clock" width="260">](docs/SHOTS/LIVEWIDTH/desktop-320.png) | [<img src="docs/SHOTS/LIVEWIDTH/run-320.png" alt="Compact Run dialog with inset command field and smaller buttons" width="260">](docs/SHOTS/LIVEWIDTH/run-320.png) | [<img src="docs/SHOTS/LIVEWIDTH/resolution-160.png" alt="Tandy Width at 160×200 with Calculator still open" width="260">](docs/SHOTS/LIVEWIDTH/resolution-160.png) |

- **Live 16-color switching (preview).** The Tandy width panel under
  **Start → Settings → Display** switches **320×200 ↔ 160×200** without
  closing Windows. A separate preview can also enter and leave the
  **640×256** panning desktop live, through a **320×200** viewport.
  See [what was demonstrated on all eight adapters](docs/LIVE-DISPLAY.MD).
- **Smaller controls that fit the font.** The Start bar and menus fit the active
  font. Run gives typed text room inside its border, and the
  [Exit confirmation](docs/SHOTS/LIVEWIDTH/exit-320.png) takes up less space.
  The button audit also tightened up Screen Saver, Starfield options, Date/Time,
  Browse and shared notices.
- **Less drawing per keystroke.** The driver copies clipped regions for eligible
  lines, pixels, blits and text fills instead of updating the whole screen.
  In the matched emulator test, the same Notepad typing run at 320×200 fell
  from about **3.0 s to 0.6 s**, with identical pixels.

The [driver source](src/tandysw/README.md) also includes cursor improvements
for both fixed 640×200 modes, checked against the shipped drivers in
Windows 3.0 emulation and included in the current download.

These are [Windows 3.0 emulator captures](docs/SHOWCASE.MD#compact-tandy-desktop-and-live-width).
The live previews are separate from the installer download below. A live
switch to 160×200 with Notepad open has frozen on a real Tandy; use the
released profiles for a normal installation.

## Get started

**[Download WXTEXR4.ZIP](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt-2026-12-27-r4/WXTEXR4.ZIP)**

The default fixed 320x200 sixteen-color mode uses the corrected 12-pixel
proportional System font. Capital M and W both advance nine pixels. The
waving-flag boot screen is unchanged.

This pack is for an **original Tandy 1000 EX/HX with 640 KB RAM and Windows
3.0 in real mode**. It does not include DOS or Windows. The drivers and apps
are ready to install.

Extract the ZIP with folders intact, for example into `C:\INSTALL`. Keep
`SETUP.EXE`, `README.TXT` and the expanded `WINXT` folder together. Back up
an existing Windows installation before changing its drivers.

### Display drivers only

Choose this if you want the Tandy graphics modes while keeping your current
desktop, keyboard, mouse and sound setup. You need **installed Windows 3.0
real mode, its Windows Setup files, and DOS 3.20 or later**. Read the
[illustrated installation guide](docs/DRIVERS.MD) before updating existing drivers.

1. Exit Windows. From the extracted `WINXT` folder, run `DISPLAY`.
2. In Windows Setup choose **Display > Other**, enter that folder's full path
   (for example `C:\INSTALL\WINXT`) and select **Tandy EX/HX 320x200 16 colors
   (no panning)** for a full-screen, sixteen-color desktop. Choose **Complete
   Changes** and supply the same folder if Setup asks for the driver disk.
3. For every Windows session, run `DISPWIN` from that same folder.

Windows in another directory is supported by this route, for example
`DISPLAY D: \WIN30` and `DISPWIN D: \WIN30`.

### Full Windows XT desktop

Choose this for Tandy Start, bundled apps, screen savers, fonts and startup
artwork. You need **DOS 3.3 or later**, supported **English Windows 3.0**
files and a writable C: drive. Start with the [full installation guide](docs/DESKTOP.MD).

Full Setup replaces Windows' keyboard, mouse and sound drivers. Its mouse
support is currently **COM1 serial only**. Choose display drivers only to
keep your current input setup.

- **Existing Windows in C:\WINDOWS:** select the Tandy display using the
  steps above, then run `SETUP UPDATE C:\WINDOWS` from the folder containing
  `SETUP.EXE`. UPDATE keeps your selected display, so choose sixteen colors
  first if you want them.
- **No Windows installation yet:** follow the [fresh-install instructions](docs/DESKTOP.MD#if-windows-is-not-installed-yet)
  using your original Windows disks. R4 completed a genuine fresh installation
  and normal startup/exit in Tandy emulation; physical EX/HX R4 is not yet tested.
- After installation, use **`C:\STARTXT`** for every session.

Use the launcher for your installation choice. If it reports an error,
[look up the message](docs/TROUBLE.MD) rather than starting Windows directly.
You can also [go back to your previous Windows setup](docs/UNINSTALL.MD); the steps
depend on whether you installed R4 with UPDATE or kept your own backup. R4 UPDATE
saves the original settings in `C:\XTSAVE`; run `C:\UNDOXT` from DOS to restore them.

### Choose your screen layout

Select a mode through **Display > Other** in Windows Setup. These emulator
previews show Calculator in each fixed mode; click an image for the full view.

| Resolution | Colors | Preview |
| --- | --- | --- |
| 160x200 | 16 | [<img src="docs/SHOTS/CURRENT/M16016.PNG" alt="Calculator in 160x200 sixteen-color mode, with cramped controls" width="240">](docs/SHOTS/CURRENT/M16016.PNG) |
| 320x200 | 4 | [<img src="docs/SHOTS/CURRENT/M3204.PNG" alt="Calculator in 320x200 four-color mode" width="240">](docs/SHOTS/CURRENT/M3204.PNG) |
| **320x200** | **16, recommended** | [<img src="docs/SHOTS/CURRENT/M32016.PNG" alt="Calculator in the recommended 320x200 sixteen-color mode" width="240">](docs/SHOTS/CURRENT/M32016.PNG) |
| 640x200 | 4 | [<img src="docs/SHOTS/CURRENT/M6404.PNG" alt="Calculator in 640x200 red, green, black and white" width="240">](docs/SHOTS/CURRENT/M6404.PNG) |
| 640x200 | Monochrome | [<img src="docs/SHOTS/CURRENT/M6402.PNG" alt="Calculator in 640x200 monochrome" width="240">](docs/SHOTS/CURRENT/M6402.PNG) |

The 160-pixel mode is cramped for standard Windows apps; many dialogs do not fit.

For more room than fits on screen, choose **Tandy EX/HX HPXY 640x256 hardware
pan** in that same list. This gives you a 640x256 desktop viewed through a
320x200 window; you scroll the view to reach the rest.
[Panning controls](#panning-controls) are described below.

## What's included

| Before: Windows 3.0, four colors | Windows XT: sixteen colors |
| --- | --- |
| <img src="docs/PROMO/BF2030.PNG" alt="Four-color Windows from the earlier Tandy video" width="390"> | <img src="docs/PROMO/PBRUSH16.PNG" alt="Windows XT Paintbrush with a colorful hill and sixteen-color palette" width="390"> |

- **Tandy Start:** existing Program Manager groups, My Computer, Run/Browse,
  a clock and screen-saver settings.
- **Faster drawing:** Calculator redraws in about a second in the default
  display mode in our [emulator test](https://github.com/astrobleem/oemdisplay-tandy/pull/218).
- **Keyboard and mouse shortcuts:** open Start with the Hold key on
  supported Tandy systems, and use a compatible serial mouse's wheel to
  scroll supported Windows controls. These features come with the full
  desktop. [Keyboard and mouse guide](docs/USERMAN.MD#keyboard-mouse-and-joystick).
- **DOS clipboard:** Shift+Print copies DOS text or graphics into Windows.
  [Supported modes and palette limits](docs/GRABBER.MD).
- **Long-name browsing:** see existing long filenames in Run/Browse on
  supported DOS 6.22 disks. Other programs still use their DOS short names.
  [Requirements](docs/USERMAN.MD#browse-existing-long-filenames).
- **Pinball, four screen savers, original bitmap fonts, startup and shutdown
  artwork**.

## Panning controls

**PAN** lets you move around a desktop larger than your screen. It is
included in the Windows XT, CGA, PCjr and ColorPlus downloads. The separate
**[PAN.ZIP](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt/PAN.ZIP)**
updates an existing supported display installation.

- **Tandy HPXY:** a 640x256 desktop through a 320x200, sixteen-color view,
  with a choice of Software or Hardware scrolling.
- **PCjr and ColorPlus:** a 640x400 software desktop through a 320x200,
  sixteen-color view, panning on both axes. Fixed 320x200 is also available.
- **CGA 160x100:** a 320x200 desktop through a 160x100 view.
- **Supported fixed displays:** an optional larger workspace that moves
  windows in and out of view.

In Windows, run **`PAN /SETTINGS`** to get started. While panning is running,
**Ctrl+Alt+S** opens settings, **Ctrl+Alt+arrows** move, **Ctrl+Alt+Home**
returns home and **Ctrl+Alt+End** brings the active window into view.
`PAN OFF` disables panning; `PAN` enables it again. These commands control
the selected profile; they do not live-switch a released driver between fixed
and extended desktops.
[Installation, controls and memory requirements](docs/PANNING.MD).

## Optional fonts

**[Open the XT Pixels font viewer and editor](https://astrobleem.github.io/mygithubpage/windows-xt/fonts/?v=5)** to select System faces and optional application fonts.

The viewer currently retains the earlier System drawings. See the current System fonts in native before/after previews: [5 rows](docs/FONTS/SYSTEM/CG1.PNG), [6 rows](docs/FONTS/SYSTEM/CG2.PNG), [8 rows](docs/FONTS/SYSTEM/XTC.PNG), [12 rows](docs/FONTS/SYSTEM/XTE.PNG). Original is left; revised is right. Open an image at full size to inspect the pixels.

The fonts needed by each display mode are installed automatically.

[Graphics System-font driver packages](docs/SYSFONT.MD) improve menus and titles through ordinary Windows Setup, preserving existing widths and dialog metrics. These are separate from the optional application fonts below.

For applications, the pack includes six optional **XT Tandy** fonts and three
compact **Helv** fonts. Add the ones you want through **Control Panel > Fonts
> Add**, from `C:\WINXT\FONTS` after full Setup or the extracted
`WINXT\FONTS` folder with drivers only. Leave Helv unselected if you want to
keep your existing Helv choices. [Font guide](docs/FONTS/README.MD).

## Screen savers

Choose **Cube, Starfield, Matrix or Ovals** in **System > Screen saver**.
Adjust the idle delay there, too. [Cube](docs/CUBE.MD) offers Flat, Dither
and Wire styles. Ovals cycles through five animated scenes.

| Cube | Starfield |
| --- | --- |
| <img src="docs/SHOTS/CURRENT/CUBE.PNG" alt="Current Cube screen saver in 320x200 sixteen-color mode" width="320"> | <img src="docs/SHOTS/CURRENT/STARS.PNG" alt="Current Starfield screen saver in 320x200 mode" width="320"> |

| Matrix | Ovals |
| --- | --- |
| <img src="docs/SHOTS/CURRENT/MATRIX.PNG" alt="Current Matrix screen saver with green character rain" width="320"> | <img src="docs/SHOTS/CURRENT/OVALS.PNG" alt="Current Ovals screen saver with colorful intertwined ribbons" width="320"> |

## Games and sound

Pinball comes with the desktop, and the next package has its successor,
[Wonderland Royal Pinball](examples/PINBALL/README.MD). Add
[Cookie Clicker](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt/COOKSET.ZIP),
[converted Minesweeper](tools/CURRENT/GUIDES/MINESET.TXT) or the
[TANDYLAB app collection](examples/TANDYLAB/README.MD) separately.
The [green hill wallpaper](examples/HILLS/README.MD) shown above is optional, and four more scenes come with it.

**[All example programs, with pictures](examples/README.MD)**

The separate [Tandy sound companion](https://github.com/astrobleem/oemsound-tandy)
provides **Tandy Winamp**, PSG music and **Tandy Beats Lab/Fiddle** tools.
[App and sound downloads](docs/DOWNLOADS.MD).

## Other machines

Choose the download for your adapter:

- **IBM CGA RGBI:** fixed/panning 160x100 in sixteen colors, standard or compact
  320x200 four-color and 640x200 monochrome. The kit also supports fresh Windows
  Setup with its 640x200 driver. [CGA installation](docs/CGA.MD).
- **IBM PCjr and Plantronics ColorPlus:** fixed or two-axis software-panning
  desktops. [Install guide](docs/SOFTPAN/RELEASE.MD).
- **Tandy SL/2 Video II:** 640x200 in sixteen colors.
  [Installation](docs/tga2/INSTALL.TXT).
- **Amstrad PC1512, Olivetti PC1, standalone Yamaha and text-mode profiles:**
  [hardware choices and limits](docs/PLATFORM.MD).

[All hardware downloads](docs/DOWNLOADS.MD) ·
[Live mode and panning preview matrix](docs/LIVE-DISPLAY.MD).

## Tandy display performance

The [fixed 320×200×16, 160×200×16, and 320×200×4 driver builds](src/tandysw/README.md#fixed-32020016-driver-performance)
pack pixels faster, composite more of the mouse pointer at once, and
reduce video writes for common character and background updates. The
[HPXY build](tools/HPDIB/README.MD#build-the-performance-updated-hpxy-driver)
retains the shipped Output/text hotfix and speeds up pixel packing,
pointer drawing, and panning-strip writes. The default HPXY build also keeps
the display lit during ordinary Hardware pans. Software presentation is still
available, and does not use this hardware path.
The rebuilt drivers passed Windows 3.0 real-mode checks in DOSBox-X against
their shipped counterparts. All three fixed modes exercised text, background
redraw, and pointer movement. At 640×256, HPXY matched the shipped
driver through an 8-pixel horizontal pan, a 4-line vertical pan, a further
32-pixel horizontal pan, and a return to the home viewport. All runs returned
to DOS.

On a physical Tandy 1000 EX running Windows 3.0 in real mode, Notepad typing
was faster with the fixed 320×200×16 build. The default HPXY build scrolled
smoothly through the test sequence with Hardware presentation
enabled: 12 hardware shifts completed with no software repaint after setup.
Larger jumps and retrace-failure recovery still use guarded blanked repaints.
The 640×200 four-color and monochrome builds also speed up the pointer, but
keep their original drawing and text paths. Both passed separate DOSBox-X
Windows 3.0 cursor and repaint tests. Physical results cover only the two tested
paths on the EX, not the HX or all panning cases. The current installer includes
these improvements.

## Compatibility and source

Windows XT is experimental and supports **Windows 3.0 real mode, not Windows
3.1**. Testing has mainly used emulators; check your hardware's guide for
known limits, and see the [reports from real hardware](docs/PLATFORM.MD#reports-from-real-hardware).
Running it on a real machine? Please [send a hardware report](https://github.com/astrobleem/oemdisplay-tandy/issues/new?template=hardware-report.yml). Some standard Windows dialogs do not fit on narrow displays.
[Current downloads](docs/DOWNLOADS.MD).

**License:** the project's own code, fonts and tools are under the
[MIT License](LICENSE). The display drivers adapt Microsoft DDK code and are not
covered, and neither are other parts that carry their own license or notice.
The six Tandy display drivers and the DOS installer
[rebuild byte for byte](tools/REPRO/README.MD) from this source.
[Build guide](BUILDING.MD) ·
[Source code](https://github.com/astrobleem/oemdisplay-tandy).
