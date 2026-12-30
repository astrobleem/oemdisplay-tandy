<p align="center">
  <img src="docs/PROMO/DESKTOP.GIF" width="992" alt="Windows XT, moving: a sunset desktop with a sloshing fish tank, eyes that follow the pointer and the Start menu, surrounded by pinball, a maze, a picnic with flies, a cookie bakery and a screen saver">
</p>

<h1 align="center">Windows XT</h1>

<p align="center">
  <strong>A colorful desktop, games and display drivers for Windows 3.0 on a Tandy 1000 EX or HX.</strong><br>
  8088. 640 KB. Real mode. Sixteen colors.
</p>

<p align="center">
  <strong><a href="https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt-2026-12-27-r4/WXTEXR4.ZIP">Download WXTEXR4.ZIP</a></strong> ·
  <a href="#get-started">Get started</a> ·
  <a href="#play-something">Games and toys</a> ·
  <a href="#other-machines">Other machines</a> ·
  <a href="https://youtu.be/A1i9R6zSxHY">Video</a>
</p>

Those are real Windows 3.0 programs, and the big desktop runs its fish tank and its eyes at the same time.
Each window is an unedited recording at its own speed, made one at a time in an emulated Tandy that is much faster
than an EX. The games and toys around it are [separate downloads](#play-something).

| Good morning | Before: four colors | After: sixteen | Good night |
| --- | --- | --- | --- |
| <img src="docs/PROMO/XTWAVE.GIF" alt="Animated Windows XT startup" width="200"> | <img src="docs/PROMO/BF2030.PNG" alt="Windows 3.0 in four colors" width="200"> | <img src="docs/PROMO/PBRUSH16.PNG" alt="Paintbrush in sixteen colors under Windows XT" width="200"> | <img src="docs/PROMO/XTEXIT.PNG" alt="Moon and stars shutdown screen" width="200"> |

## What you get

- **Real Tandy color.** Six display drivers, up to 320x200 in sixteen colors, or a 640x256 desktop that scrolls
- **A Start button.** Your Program Manager groups, a file browser, Run, a clock and settings, in one thin bar
- **Four screen savers**, Pinball, compact fonts, and startup and shutdown pictures
- **The Hold key opens Start**, and the wheel of a compatible serial mouse scrolls
  ([keyboard and mouse guide](docs/USERMAN.MD#keyboard-mouse-and-joystick))
- **Shift+Print copies DOS text and graphics** into Windows ([supported modes](docs/GRABBER.MD))
- **An undo.** `C:\UNDOXT` puts back the Windows settings that `SETUP UPDATE` replaced

You bring DOS and Windows 3.0.

## Play something

Most of these are new or were rebuilt in December 2026. Each one fits every Tandy screen mode from 160x200 to 640x200, except Tandinator, which
needs 320x200. Copy a program to the Tandy and start it with **Run**.

| | | |
| --- | --- | --- |
| <a href="examples/PINBALL/README.MD"><img src="examples/PINBALL/SHOTS/320X16.PNG" alt="Wonderland Royal Pinball" width="250"></a><br>**[Wonderland Royal Pinball](examples/PINBALL/README.MD)**<br>The Queen of Hearts, Alice and a rabbit hole between the flippers.<br>[PINBALL.EXE](https://raw.githubusercontent.com/astrobleem/oemdisplay-tandy/main/examples/PINBALL/PINBALL.EXE) | <a href="examples/MAZE/README.MD"><img src="examples/MAZE/SHOTS/320X16.PNG" alt="Maze" width="250"></a><br>**[Maze](examples/MAZE/README.MD)**<br>Brick walls at night, and daylight behind the door. The moon is in the north.<br>[MAZE.EXE](https://raw.githubusercontent.com/astrobleem/oemdisplay-tandy/main/examples/MAZE/MAZE.EXE) | <a href="examples/SWAT/README.MD"><img src="examples/SWAT/SHOTS/320X16.PNG" alt="Fly Swat" width="250"></a><br>**[Fly Swat](examples/SWAT/README.MD)**<br>Four kinds of guests at your picnic. Leave the bee alone!<br>[SWAT.EXE](https://raw.githubusercontent.com/astrobleem/oemdisplay-tandy/main/examples/SWAT/SWAT.EXE) |
| <a href="examples/COOKIE2/README.MD"><img src="examples/COOKIE2/SHOTS/320X16.PNG" alt="Cookie 2" width="250"></a><br>**[Cookie 2](examples/COOKIE2/README.MD)**<br>One cookie, then a bakery, then a factory. Watch for the golden one.<br>[COOKIE2.EXE](https://raw.githubusercontent.com/astrobleem/oemdisplay-tandy/main/examples/COOKIE2/COOKIE2.EXE) | <a href="examples/TANDINAT/README.MD"><img src="examples/TANDINAT/SHOTS/320x200x16.PNG" alt="Tandinator" width="250"></a><br>**[Tandinator](examples/TANDINAT/README.MD)**<br>Think of somebody. It asks, and guesses who.<br>[TANDI02.ZIP](https://raw.githubusercontent.com/astrobleem/oemdisplay-tandy/main/examples/TANDINAT/TANDI02.ZIP) | <a href="examples/SLOSH/README.MD"><img src="examples/SLOSH/SHOTS/320X16.PNG" alt="Slosh" width="250"></a><br>**[Slosh](examples/SLOSH/README.MD)**<br>A fish tank with a duck. Drag the window and the water knows.<br>[SLOSH.EXE](https://raw.githubusercontent.com/astrobleem/oemdisplay-tandy/main/examples/SLOSH/SLOSH.EXE) |

### Toys and tools

| | | |
| --- | --- | --- |
| <a href="examples/XTEYES/README.MD"><img src="examples/XTEYES/SHOTS/320X16.PNG" alt="XTEyes" width="250"></a><br>**[XTEyes](examples/XTEYES/README.MD)**<br>They follow the pointer, wink, get bored and fall asleep.<br>[XTEYES.EXE](https://raw.githubusercontent.com/astrobleem/oemdisplay-tandy/main/examples/XTEYES/XTEYES.EXE) | <a href="examples/GIFLOAD/README.MD"><img src="examples/GIFLOAD/SHOTS/320X16.PNG" alt="GIF to BMP" width="250"></a><br>**[GIF to BMP](examples/GIFLOAD/README.MD)**<br>See a GIF, open it in Paintbrush, make it your wallpaper.<br>[GIFLOAD.EXE](https://raw.githubusercontent.com/astrobleem/oemdisplay-tandy/main/examples/GIFLOAD/GIFLOAD.EXE) | <a href="examples/TABOUT/README.MD"><img src="examples/TABOUT/SHOTS/320X16.PNG" alt="About This XT" width="250"></a><br>**[About This XT](examples/TABOUT/README.MD)**<br>What machine is this, and how fast does it draw?<br>[TABOUT.EXE](https://raw.githubusercontent.com/astrobleem/oemdisplay-tandy/main/examples/TABOUT/TABOUT.EXE) |
| <a href="examples/HILLS/README.MD"><img src="examples/HILLS/SHOTS/320X16.PNG" alt="Wallpapers" width="250"></a><br>**[Wallpapers](examples/HILLS/README.MD)**<br>Five scenes, painted again for every screen mode.<br>[Which files to copy](examples/HILLS/README.MD#run) | <a href="examples/EXJOY/README.MD"><img src="examples/EXJOY/SHOTS/320X16.PNG" alt="Joysticks" width="250"></a><br>**[Joysticks](examples/EXJOY/README.MD)**<br>Both sticks and all buttons, live, with calibration.<br>[EXJOY.EXE](https://raw.githubusercontent.com/astrobleem/oemdisplay-tandy/main/examples/EXJOY/EXJOY.EXE) | <a href="examples/README.MD"><img src="examples/XTEYES/SHOTS/MOODS.PNG" alt="Six moods of XTEyes" width="250"></a><br>**[See them all](examples/README.MD)**<br>Every program with its story, its source and how it stays quick on an 8088. |

**Put them in the Start menu.** With the full desktop installed, copy `XTEYES.EXE` or `GIFLOAD.EXE` into `C:\WINXT`.
Start then lists it under **Programs > Windows XT**.

These programs aren't in WXTEXR4.ZIP yet: it has an earlier Pinball and About. All but Tandinator were played in
all five modes on Windows 3.0 in an emulated Tandy ([what was tested](examples/NATIVE.MD)). Most have not run on a real one. If you try
one, [tell us how it went](https://github.com/astrobleem/oemdisplay-tandy/issues/new?template=hardware-report.yml).

## Look away for a minute

<p align="center">
  <img src="docs/PROMO/SAVERS.GIF" width="648" alt="Matrix, Starfield, Ovals and Cube, moving">
</p>

**Matrix, Starfield, Ovals** and **Cube** are part of the desktop. Pick one in **System > Screen saver**. The
[Matrix](examples/MATRIX/README.MD) and [Starfield](examples/STARFLD/README.MD) in this picture are newer than the ones
in WXTEXR4.ZIP; [Maze](examples/MAZE/README.MD) can be a screen saver too.

## Make some noise

<a href="https://github.com/astrobleem/oemsound-tandy"><img src="https://raw.githubusercontent.com/astrobleem/oemsound-tandy/main/docs/SHOTS/STUDIO/STUDIO.GIF" width="640" alt="Tandy Sound Studio, moving: Beats Lab, Winamp, MiniMIDI, Effects Lab, Mini Piano and JoyMIDI"></a>

The **[Tandy Sound Studio](https://github.com/astrobleem/oemsound-tandy)** is the other half: Winamp, a beat maker, an
effects lab, a piano and more, for the same screens and the Tandy's own sound chip.

## Get started

**[Download WXTEXR4.ZIP](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt-2026-12-27-r4/WXTEXR4.ZIP)**, extract it with its folders, for
example to `C:\INSTALL`, and keep `SETUP.EXE`, `README.TXT` and `WINXT` together. Back up your Windows folder first.

It is for an **original Tandy 1000 EX or HX with 640 KB and Windows 3.0 in real mode**.

### The full desktop

You need **DOS 3.3 or later**, **English Windows 3.0** and a writable C: drive.
Full Setup replaces Windows' keyboard, mouse and sound drivers, and its mouse support is **COM1 serial only**.

- **Windows is already in C:\WINDOWS:** choose the Tandy display as described below, then run this in the folder with
  `SETUP.EXE`:

  ```dos
  SETUP UPDATE C:\WINDOWS
  ```

- **No Windows yet:** follow the [fresh install](docs/DESKTOP.MD#if-windows-is-not-installed-yet) with your original disks.

From then on, start every session with **`C:\STARTXT`**. [Full installation guide](docs/DESKTOP.MD)

### Only the display drivers

This keeps your own desktop, keyboard, mouse and sound. You need **DOS 3.20 or later** and an installed Windows 3.0.

1. Leave Windows. In the extracted `WINXT` folder, run `DISPLAY`.
2. In Windows Setup choose **Display > Other**, enter the full path of that folder, and select
   **Tandy EX/HX 320x200 16 colors (no panning)**. Choose **Complete Changes**, and give the same folder if Setup asks
   for the driver disk.
3. Start every Windows session with `DISPWIN` from that folder.

Windows somewhere else? `DISPLAY D: \WIN30` and `DISPWIN D: \WIN30`. [Illustrated guide](docs/DRIVERS.MD)

**Something wrong?** [Look up the message](docs/TROUBLE.MD) · [Go back to how it was](docs/UNINSTALL.MD)

### Choose your screen

Pick a mode under **Display > Other** in Windows Setup. Calculator shows how much room you get:

| 160x200, 16 colors | 320x200, 4 colors | 320x200, 16 colors | 640x200, 4 colors | 640x200, 2 colors |
| --- | --- | --- | --- | --- |
| [<img src="docs/SHOTS/CURRENT/M16016.PNG" alt="Calculator at 160x200" width="150">](docs/SHOTS/CURRENT/M16016.PNG) | [<img src="docs/SHOTS/CURRENT/M3204.PNG" alt="Calculator at 320x200" width="150">](docs/SHOTS/CURRENT/M3204.PNG) | [<img src="docs/SHOTS/CURRENT/M32016.PNG" alt="Calculator at 320x200" width="150">](docs/SHOTS/CURRENT/M32016.PNG) | [<img src="docs/SHOTS/CURRENT/M6404.PNG" alt="Calculator at 640x200" width="150">](docs/SHOTS/CURRENT/M6404.PNG) | [<img src="docs/SHOTS/CURRENT/M6402.PNG" alt="Calculator at 640x200" width="150">](docs/SHOTS/CURRENT/M6402.PNG) |

**320x200 with 16 colors is the one to start with.** At 160x200 many dialogs of ordinary Windows programs don't fit. For more room than the screen has, choose
**Tandy EX/HX HPXY 640x256 hardware pan** in the same list.

## Panning controls

**PAN** moves a small screen over a larger desktop. It comes with the Windows XT, CGA, PCjr and ColorPlus downloads;
[PAN.ZIP](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt/PAN.ZIP) adds it to an existing display installation.

| Machine | Desktop | Seen through |
| --- | --- | --- |
| Tandy EX/HX, HPXY driver | 640x256 | 320x200, 16 colors |
| PCjr and ColorPlus | 640x400 | 320x200, 16 colors |
| IBM CGA | 320x200 | 160x100, 16 colors |

Run **`PAN /SETTINGS`** once. Then **Ctrl+Alt+arrows** move, **Ctrl+Alt+Home** goes home, **Ctrl+Alt+End** finds the active
window and **Ctrl+Alt+S** opens the settings. `PAN OFF` and `PAN` switch it off and on. On displays with a fixed size, PAN
can move the windows instead. [Panning guide](docs/PANNING.MD)

## Other machines

| Machine | What you get | |
| --- | --- | --- |
| IBM CGA with an RGBI monitor | 160x100 in 16 colors, 320x200 in 4, 640x200 mono | [Guide](docs/CGA.MD) |
| IBM PCjr, Plantronics ColorPlus | 320x200 in 16 colors, fixed or panning | [Guide](docs/SOFTPAN/RELEASE.MD) |
| Tandy SL/2 with Video II | 640x200 in 16 colors | [Guide](docs/tga2/INSTALL.TXT) |
| Amstrad PC1512, Olivetti PC1, Yamaha, text mode | See the hardware list | [Guide](docs/PLATFORM.MD) |

[All downloads](docs/DOWNLOADS.MD)

## Tandy display performance

**On a real Tandy 1000 EX**, typing in Notepad got faster with the December 320x200 sixteen-color driver, and the
640x256 desktop scrolled smoothly with hardware panning: 12 moves, no repainting. Large jumps still blank the
screen for a moment. The HX and the other modes have no such report yet.

The drivers pack pixels faster, draw more of the mouse pointer at once and write less to the screen. The rebuilt
drivers drew the same pixels as the shipped ones in Windows 3.0 on an emulated Tandy.
[How the drivers do it](src/tandysw/README.md#fixed-32020016-driver-performance) ·
[HPXY](tools/HPDIB/README.MD#build-the-performance-updated-hpxy-driver)

## In the lab

- **Change the resolution without leaving Windows.** 320x200 to 160x200 and back, or into the panning desktop, works in
  [previews on eight adapters](docs/LIVE-DISPLAY.MD). On a real EX, switching with Notepad open has frozen, so it isn't in the
  download
- **Fonts.** Six optional Tandy fonts and three compact Helv fonts are in the package ([guide](docs/FONTS/README.MD)). Look at
  them and draw your own in the [XT Pixels editor](https://astrobleem.github.io/mygithubpage/windows-xt/fonts/?v=5); other
  adapters have [their own System fonts](docs/SYSFONT.MD)
- **Earlier apps:** [Minesweeper](tools/CURRENT/GUIDES/MINESET.TXT), the
  [first Cookie Clicker](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt/COOKSET.ZIP) and the
  [TANDYLAB collection](examples/TANDYLAB/README.MD)

## Good to know

Windows XT is experimental. It is for **Windows 3.0 in real mode, not Windows 3.1**, and most testing happened in
emulators. See the [reports from real hardware](docs/PLATFORM.MD#reports-from-real-hardware) and
[send yours](https://github.com/astrobleem/oemdisplay-tandy/issues/new?template=hardware-report.yml).

[User manual](docs/USERMAN.MD) · [Changes](docs/CHANGES.MD) · [More screenshots](docs/SHOWCASE.MD) ·
[Build guide](BUILDING.MD) · [Rebuild the drivers byte for byte](tools/REPRO/README.MD)

**License:** the project's own code, fonts and tools are under the [MIT License](LICENSE). The display drivers adapt
Microsoft DDK code and are not covered, and neither are other parts that carry their own license or notice.
