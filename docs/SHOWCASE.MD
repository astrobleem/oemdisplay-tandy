# Windows XT demos and capture notes

The front page shows what Windows XT looks like. This page keeps the detailed
capture provenance, measured comparisons and package distinctions together.
The pictures below are emulator captures; separately described physical
acceptance is not a claim that a screenshot came from hardware.

For downloads and installation use the [front page](../README.md#get-started).
Use [current downloads](DOWNLOADS.MD) for Windows XT and Minesweeper.
Historical records remain in the [rc.7 notes](RELEASES/RC7.MD) and
[rc.6 qualification](QUAL/RC6.MD).

## The moving pictures on the front page

[DESKTOP.GIF](PROMO/DESKTOP.GIF) and [SAVERS.GIF](PROMO/SAVERS.GIF), December 29, 2026: Windows 3.0 real mode in DOSBox-X,
Tandy 320x200x16 driver, 60,000 cycles per millisecond, which is much faster than an EX. The desktop is one session with
Tandy Start, the Dusk wallpaper, Slosh and XTEyes together, enlarged twice. The other windows were recorded one at
a time and placed around it. All of them run at the speed at which they were recorded, ten pictures a second. Only the title was
added. The programs are the files in [examples](../examples/README.MD); Ovals and Cube are the ones in WXTEXR4.ZIP.

## Compact Tandy desktop and live width

Windows 3.0 real mode in DOSBox-X, using the Tandy 16-color driver and the
updated Tandy Start shell. The images are captures of the running Windows
desktop, not mockups. Open an image at full size to read the controls.

| Screen | What changed |
| --- | --- |
| [<img src="SHOTS/LIVEWIDTH/desktop-320.png" alt="Compact Start bar under Calculator and Clock in 320×200" width="320">](SHOTS/LIVEWIDTH/desktop-320.png) | **320×200:** The Start bar and clock fit the active font. |
| [<img src="SHOTS/LIVEWIDTH/run-320.png" alt="Run dialog with a smaller Browse button and an inset edit field" width="320">](SHOTS/LIVEWIDTH/run-320.png) | **Run:** A separate border around the text box and smaller Run, Browse and Cancel buttons. |
| [<img src="SHOTS/LIVEWIDTH/exit-320.png" alt="Compact Exit Windows dialog with Exit and Cancel" width="320">](SHOTS/LIVEWIDTH/exit-320.png) | **Exit:** A small confirmation box with Cancel selected by default. |
| [<img src="SHOTS/LIVEWIDTH/display-320.png" alt="Tandy Start Settings Display menu showing Resolution and Panning" width="320">](SHOTS/LIVEWIDTH/display-320.png) | **Display:** Resolution and panning have their own submenu under Settings. |
| [<img src="SHOTS/LIVEWIDTH/resolution-160.png" alt="Calculator remains open at 160×200 after a live resolution switch" width="320">](SHOTS/LIVEWIDTH/resolution-160.png) | **160×200:** The session switched live with Calculator still open. |

The [live-width source](../experiments/LIVEWIDTH/README.md) includes the clipped
drawing paths and documents the remaining hardware freeze. The current installer
download does not include these changes.

## Live display previews across eight adapters

The [live display matrix](LIVE-DISPLAY.MD) lists the exact mode pairs,
viewport sizes and controls demonstrated without closing Windows on Tandy
EX/HX, Tandy SL/2, IBM CGA, IBM PCjr, Amstrad PC1512, ColorPlus, Olivetti
PC1 and standalone Yamaha. These demonstrations are separate from the
public [Windows XT overview video](https://youtu.be/A1i9R6zSxHY)
and current install packages.

[![Two ColorPlus emulator captures: the same yellow tile moves up and left as the viewport pans](SHOTS/LIVE-DISPLAY/ColorPlus-pan-overlap.png)](SHOTS/LIVE-DISPLAY/ColorPlus-pan-overlap.png)

*Plantronics ColorPlus in 86Box, Windows 3.0 real mode. Top: origin (0,0).
Bottom: origin (160,100). The yellow tile is the same part of a 640×400 logical
desktop, viewed through a 320×200 screen; the cyan tile comes into view.
These are two unscaled frames from the same preview session, not simulated
scrolling or a physical-hardware capture.*

## Startup, desktop and colors

The front page's startup, moon-and-stars shutdown and before/after color
comparison, and the hill desktop below, retain the original visual tour. The four-color picture comes
from [the owner's earlier video](https://www.youtube.com/watch?v=yNisFBDLXos&t=1230s).
It and the sixteen-color Paintbrush picture compare appearance in different
modes, not performance. See the [original showcase/capture notes](PROMO/SHOWCASE.MD)
and [color comparison record](PROMO/SHOWCASE.MD#earlier-windows-30-video).

<img src="../examples/HILLS/HILL320.PNG" alt="Actual Windows 3.0 desktop with Tandy Start in the 320x200x16 Tandy mode" width="640">

*DOSBox-X guest capture · Windows 3.0 real mode · Tandy 320×200×16 logical mode, displayed doubled. The hill wallpaper is optional and separate from RC6. [Capture provenance](PROMO/SHOWCASE.MD) · [capture commit 43cf098](https://github.com/astrobleem/oemdisplay-tandy/commit/43cf0984f1d3da389231c55cdd82d8757074836a).*

## A desktop taller than its screen

<img src="pan/DEMO.GIF" alt="Existing 86Box captures showing Windows XT's vertical software-panning experiment" width="640">

*86Box 6.0 · Tandy 1000 HX, 8088 at 7.16 MHz · Windows 3.0 real mode · 320×200×16 viewport over a 320×400 logical desktop. Existing captured frames; the [33/33 session record](pan/FIT/XPWIN.JSN) is preserved at [test commit 6d48868](https://github.com/astrobleem/oemdisplay-tandy/commit/6d48868aa62fa5b7cf5d6ed8946dd7984582ace7).*

The XTPAN prototype makes lower windows and buttons reachable without changing the 320×200 display. Keyboard pans, edge dwell, cursor rendering and mouse hit-testing were checked; one 275-row dialog's bottom button was clicked after panning. This is software viewport panning, not CRTC hardware scrolling, and it is not in RC6. A Tandy 1000 EX owner reports XTPAN works on real hardware, but no scripted physical test of this software-panning prototype is recorded. The separate HPXY hardware-pan results below do not qualify XTPAN. See the [full investigation](PAN.MD).

A converted Minesweeper demonstration shows one board extending below the 200-row viewport. The app conversion is specific to this application. [Download the converted app and About shim](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt/MINESET.ZIP); the packet includes installation instructions, notices and exact prior test scope.

<img src="pan/MINE/REVEAL.PNG" alt="Revealed Minesweeper board in Windows 3.0 real mode on the emulated Tandy 1000 HX" width="640">

*Cropped emulator capture · 86Box native headless · emulated Tandy 1000 HX, 8088 at 7.159090 MHz, 640 KB · Windows 3.0 real mode · 320×200×16 viewport over 640×256 logical space. The MNSN2 emulator run passed four snapshots with zero viewport/display mismatches. It used the then-private combined HPXY XR1 PR151 + E1 runtime. The linked component commit does not identify the complete capture build; the historical rc.8 package has its own release pins and installation records. No combined-runtime hardware qualification is claimed. [Capture/test provenance](pan/MINE/CAPTURE.MD) · [public PR151 component commit fc7b09b](https://github.com/astrobleem/oemdisplay-tandy/commit/fc7b09bdbe7e37dc9d562bdb746cf435b0628ba0).*

<img src="pan/MINE/PAN16040.PNG" alt="Minesweeper viewport after a large jump to origin 160,40 in Windows 3.0 real mode" width="640">

*Cropped emulator capture · same 86Box/Tandy 1000 HX setup · viewport origin (160,40). This large jump used a planned full viewport copy with hardware enabled and CRTC start 840; it is not an incremental staged pan or a retrace fault. The combined runtime remains physically untested. See the [separate HPXY R1 hardware acceptance](#panning-on-real-tandy-hardware) and [capture record](pan/MINE/CAPTURE.MD).*

## Panning on real Tandy hardware

Panning keeps a 320×200 display while bringing the rest of a larger Windows desktop into view. HPXY R1 has been tested and accepted on the owner's real Tandy 1000 EX: Windows 3.0 real mode, stock-CGA profile, 7.16 MHz 8088, 640 KB. The scoped run recorded 54 pans, including 53 hardware operations, no ERROR records, return to software presentation at (0,0), and Windows exit code 0. That acceptance applies to this HPXY R1 configuration; it does not qualify other machines, display profiles or Windows 3.1. The historical [rc.8 installer](RELEASES/RC8.MD) combined the XR1 panning driver/helper and wheel system, with separate emulator installation records. It made no new hardware claim. For the current pack and its clean-install limitations, use the [desktop installation guide](DESKTOP.MD). RC6 remains unchanged and does not include panning.

| HPAN R3 | HPXY R1 |
| --- | --- |
| <img src="../downloads/experimental/hpan-hpxy/HPAN-R3-86Box-FRAME314.png" alt="Original 86Box capture: emulated Tandy 1000 HX, Windows 3 real mode, 320×200×16 viewport over 640×200" width="360"> | <img src="../downloads/experimental/hpan-hpxy/HPXY-R1-86Box-FRAME514.png" alt="Original 86Box capture: emulated Tandy 1000 HX, Windows 3.0 real mode, 320×200×16 viewport over 640×256" width="360"> |
| 86Box · Tandy 1000 HX · Windows 3 real mode · 320×200×16 display over 640×200 logical space. [Download HPAN R3 ZIP](https://raw.githubusercontent.com/astrobleem/oemdisplay-tandy/7c119ac1ee5428fa1a3a3c37e49d340c0f363150/downloads/experimental/hpan-hpxy/HPAN-R3-PHYSICAL-ACCEPTANCE.zip). Its separate physical record is a short 0→104→0 run; it is not the accepted HPXY R1 hardware result. | 86Box · Tandy 1000 HX · Windows 3.0 real mode · 320×200×16 display over 640×256 logical space. [Download HPXY R1 ZIP](https://raw.githubusercontent.com/astrobleem/oemdisplay-tandy/7c119ac1ee5428fa1a3a3c37e49d340c0f363150/downloads/experimental/hpan-hpxy/HPXY-R1-EXPERIMENTAL.zip). The bundled frame is emulator evidence; the physical EX acceptance above is separate. |

The ZIPs are repository downloads, not GitHub Release assets or installers. The [package guide, installation and rollback instructions](../downloads/experimental/hpan-hpxy/README.md) lists each binary hash and its original emulator evidence. The E1 + PR #151 combined runtime's qualification remains separate from this physical HPXY R1 acceptance. The historical rc.8 package supplied the completed combined runtime; the older rc.7 component/overlay downloads remain unchanged.


## Same Calculator, less waiting

The current download repaints Calculator in about **one second** in the default
320x200 sixteen-color mode. The [current emulator measurements](https://github.com/astrobleem/oemdisplay-tandy/pull/218)
use DOSBox-X; they are not physical-hardware timings.

The images and comparison below record an earlier 86Box optimization, not
the current result. Measurements from these different emulator setups should
not be combined into one speedup ratio.

### Earlier Calculator comparison

<img src="rrect/TIMELINE.PNG" alt="Actual 86Box comparison frames from unchanged and bounded-copy Calculator repaint runs" width="640">

*86Box 6.0 · Tandy 1000 HX, 8088 at 7.16 MHz · Windows 3.0 real mode · TR5 320×200×16. This is a fixed-time screenshot sequence: the unchanged driver still lacks the Back key at 95 seconds; the candidate is complete at 14.7 seconds.*

In that earlier matched timing run, one Calculator repaint fell from **92.5 to 10.4 seconds**; all 13 compared frames were byte-identical. The bounded-copy change merged in [PR #151](https://github.com/astrobleem/oemdisplay-tandy/pull/151) at [commit fc7b09b](https://github.com/astrobleem/oemdisplay-tandy/commit/fc7b09bdbe7e37dc9d562bdb746cf435b0628ba0). It is emulator-only, tested only in 320×200×16, and is not in the RC6 download. The compact Start is already in RC6. The renderer optimization and panning later shipped together in rc.8. Their combined runtime and E1 edge cadence remain physically untested. The rc.7 downloads retain their original component-only scope. See the [full test record](RRECT.MD) and [evidence commit](https://github.com/astrobleem/oemdisplay-tandy/commit/3ece9ee38ecce27c726aa9c73c815632b28589c9).

## Readable text and compact controls

<img src="FONTS/SHOTS/WIN320.PNG" alt="Genuine native-size Windows 3.0 Tandy 320x200 text and menu capture" width="480">

*Genuine Windows 3.0 Tandy-emulator capture · native 320×200×16 · unscaled. The capture record does not name a specific emulator model; see [screenshot provenance](FONTS/SHOTS/README.TXT) and [capture commit b07a4ca](https://github.com/astrobleem/oemdisplay-tandy/commit/b07a4cad7b0e646e71402ff420d958093c2bc768).*

RC6 supplies original XT Pixels System, Fixed and OEM fonts with the inspected Windows metrics intact. At 320 pixels, text and common controls remain readable alongside Tandy Start; at 160 pixels some menus wrap and wide dialogs still clip. See the [font qualification](FONTS/README.MD) and [font evidence](QUAL/FONTSR10.JSON). The taller-desktop experiment above is separate work for windows that do not fit.

## Apps, input and sound

The vertical-pan test keeps cursor shape and click targets aligned as the view moves; its keyboard shortcuts and edge-dwell controls are listed in [PAN.MD](PAN.MD). Small Windows apps provide more examples: [Tandy Maze](../examples/MAZE/README.MD), [Tandinator](../examples/TANDINAT/README.MD), [Pinball](../examples/PINBALL/README.MD), [Starfield](../experiments/VISPART2/README.MD) and [Matrix](../experiments/VISPART1/README.MD).

Owner-reported input highlights include mouse-wheel scrolling in Program
Manager, File Manager and Notepad on a real Tandy 1000 EX, plus Hold opening
Tandy Start. The [Windows XT desktop bundle](DESKTOP.MD) includes WHEEL.DRV,
WXTWHL and their configuration. Its wheel qualification is emulator-only;
the owner's hardware report remains separate. Windows 3.1 is unsupported.
The optional [WHEEL.EXE DOS diagnostic](../tools/WHEEL/WHEEL.EXE) and its
[instructions](../tools/WHEEL/README.TXT) check mouse/serial data. The
compatible [TNDYK3 keyboard candidate](../src/tandyk3/README.md) is separate.

<img src="https://raw.githubusercontent.com/astrobleem/oemsound-tandy/824ae10e1d79d1bd2d09f4a37447f58dd9cc9476/docs/SHOTS/WAMPUI3.PNG" alt="Tandy Winamp UX3 showing a seven-entry scrolling playlist in a Windows 3.0 emulator capture" width="480">

*Unmodified emulator capture · emulated Tandy 1000 HX, 8088 at 4.772728 MHz, 640 KB, stock CGA · Windows 3.0 real mode. The published capture record does not name the emulator product. [Capture provenance and image hash](https://github.com/astrobleem/oemsound-tandy/blob/824ae10e1d79d1bd2d09f4a37447f58dd9cc9476/docs/SHOTS/WINAMP3.MD) · [tested UI record](https://github.com/astrobleem/oemsound-tandy/blob/824ae10e1d79d1bd2d09f4a37447f58dd9cc9476/experimental/WINAMP30/VALIDATION-UI.MD) · [source commit 824ae10](https://github.com/astrobleem/oemsound-tandy/commit/824ae10e1d79d1bd2d09f4a37447f58dd9cc9476). The app's separate physical acceptance is on a real Tandy 1000 EX, 7.16 MHz 8088; see the [scoped acceptance record](https://github.com/astrobleem/oemsound-tandy/blob/824ae10e1d79d1bd2d09f4a37447f58dd9cc9476/experimental/WINAMP30/EVIDENCE/PHYSICAL.JSON).*

**[Download Tandy Winamp](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt/TWXT2.ZIP)** · [Install guide](https://github.com/astrobleem/oemsound-tandy/blob/main/experimental/WINAMP30/INSTALL.TXT)

Tandy Winamp UX3 browses and adds music, manages a scrollable 32-entry playlist, and plays MIDI, supported VGM/VGZ and PSG-adapted MOD. On the real EX, the user accepted Browse/Add, Remove and scrolling past four songs; music also continued while they used Program Manager. Its separate HX emulator suite passed 396 native UI checks and 88 audio/event regression checks. This app update is separate from the Windows XT RC6 package.

For PSG music, Fiddle/Beats authoring and PIT speaker tools, use the
[sound downloads guide](https://github.com/astrobleem/oemsound-tandy/blob/main/docs/DOWNLOADS.MD).
[libwintandy](https://github.com/astrobleem/libwintandy/tree/24ff4f932c0d4d4e2a18a3c49b0ea0a8ff90e71f) publishes shared 8086 Windows 3.0 helpers and a source-inclusive [VGM/VGZ and bounded MOD format-preview package](https://github.com/astrobleem/libwintandy/blob/24ff4f932c0d4d4e2a18a3c49b0ea0a8ff90e71f/examples/FORMATS30/LibWinTandy-Win30-Formats-Gzip-Fix-Preview-20261017.zip). This is an opt-in preview, not a stable release or general-purpose emulator: VGM/VGZ accepts a defined Tandy SN76496 command subset, while MOD becomes a square-wave PSG arrangement without sampled timbres. See the [format limits and test record](https://github.com/astrobleem/libwintandy/blob/24ff4f932c0d4d4e2a18a3c49b0ea0a8ff90e71f/examples/FORMATS30/README.md).


## Screen savers

| Cube | Starfield |
| --- | --- |
| <img src="SHOTS/CURRENT/CUBE.PNG" alt="Current Cube screen saver in 320x200 sixteen-color mode" width="320"> | <img src="SHOTS/CURRENT/STARS.PNG" alt="Current Starfield screen saver in 320x200 mode" width="320"> |

| Matrix | Ovals |
| --- | --- |
| <img src="SHOTS/CURRENT/MATRIX.PNG" alt="Current Matrix screen saver with green character rain" width="320"> | <img src="SHOTS/CURRENT/OVALS.PNG" alt="Current Ovals screen saver with colorful intertwined ribbons" width="320"> |

All four are included with the [Windows XT desktop](DESKTOP.MD). Choose one
under **System > Screen saver**. These captures use the current download in
320x200 sixteen-color mode.

[Back to Windows XT](../README.md) · [Other machine packages and captures](PLATFORM.MD)
