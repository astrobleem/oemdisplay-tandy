# Choose your display driver

Use [current downloads](DOWNLOADS.MD) for one current packet per hardware or
display profile. These drivers target Windows 3.0 real mode.

[Panning settings](PANNING.MD) describes each display's available viewport or
window workspace and its Home recovery control. The [live display matrix](LIVE-DISPLAY.MD)
lists separately demonstrated emulator previews, not features of every download.

| Hardware or profile | Driver and install guide | Required distinction |
| --- | --- | --- |
| Tandy 1000 EX/HX, panning desktop | [Windows XT](DRIVERS.MD) | 640 KB; DISPLAY and DISPWIN reserve video memory automatically. |
| Tandy EX/HX, fixed-resolution desktop | [Fixed profiles](FIXED.MD) | Included in the current Windows XT pack; use its guarded launcher. |
| Tandy 1000 SL/2 Video II | [Video II](tga2/INSTALL.TXT) | Not EX/HX. INSTALL and T2WIN reserve video memory automatically. |
| IBM CGA RGBI | [CGA graphics](CGA.MD) | 160x100x16, 320x200x4 or 640x200 mono; emulator-qualified, physical hardware unqualified. |
| IBM PCjr | [PCjr software panning](SOFTPAN/RELEASE.MD) | 640x400 desktop through a 320x200 view; fixed 320x200 choice included. Its 32 KB page must already be reserved; JRGUARD checks Setup and every JRSTART launch. |
| Amstrad PC1512 | [PC1512](PC1512.MD) | Built-in PC1512 video, not PC1640. |
| Plantronics ColorPlus | [ColorPlus software panning](SOFTPAN/RELEASE.MD) | 640x400 desktop through a 320x200 view; fixed 320x200 choice included. Dedicated ColorPlus card memory; ordinary CGA is different. |
| Olivetti PC1 / Yamaha B000h | [PC1](../experiments/YAMAHA/README.MD) | PC1YAMA.DRV; not the standalone B800h profile. |
| Standalone Yamaha B800h | [Yamaha](../experiments/YAMAHA/README.MD) | YAM160.DRV; not the PC1 B000h profile. |
| CGA-compatible color text | [TEXT80 / C25](../downloads/experimental/TEXT80/README.MD) | Existing Windows installation; VGA 80x50 requires VGA. |

CGA-compatible adapters, including Graphics Gremlin's CGA output, can also
use Windows 3.0's stock CGA driver. A VGA connector does not add VGA modes.

## Limits

PC1512's cursor-state case remains unresolved. Physical ColorPlus clones and
related Video II models are unqualified. PC1/B000h and standalone Yamaha/B800h have native Setup and software/API
startup checks. Those checks do not qualify physical PC1 output; the older
B800 scanout evidence remains separate. At 160 pixels, dialogs
can clip. TEXT80 graphics are block approximations and scrolling is slow.

The install guides retain the model-specific prerequisites. [Screenshots
and recorded test scope](SHOWCASE.MD) are available separately.

## Reports from real hardware

This section lists only reports from this repository and its issues. An emulator result is not a hardware report. Each row links to the full record.

| Machine | Adapter and driver | What worked | What did not | Source |
| --- | --- | --- | --- | --- |
| Tandy 1000 EX, DOS 6.22 | Fixed 320x200 16-color driver (`TANDY88.DRV`) and HPXY panning driver (`HPXY.DRV`) | Notepad typing was faster with the December fixed driver. HPXY hardware panning ran smoothly: 12 hardware shifts with no software repaint after setup. The owner reports mouse-wheel scrolling in Program Manager, File Manager and Notepad. | Live switching to 160x200 with Notepad open froze (a preview, not the download). 640x200 four-color and joystick input are unconfirmed. Large pan jumps still blank the screen briefly. | [README](../README.md#tandy-display-performance); [STATUS](STATUS.MD#physical-hardware-reports-and-remaining-limits); [SHOWCASE](SHOWCASE.MD#panning-on-real-tandy-hardware) |
| Amstrad PPC512 with PicoMEM 2, MS-DOS 6.22, Windows 3.0 real mode | CGA package `CGA.ZIP`, on an external monitor through an MCE2HDMI converter, and on the built-in LCD | 640x200 monochrome: startup, text, window redraw, mouse and return to DOS worked on the external monitor. | 320x200 four colors: color shows, but some menu and title text is hard to read and looks uneven. 160x100 sixteen colors: substantial flicker on the external monitor, with problems in text and graphics. The built-in LCD has poor contrast. A non-blanking driver stopped the flicker in a follow-up test. It is now the `PPC512` choice in `CGA.ZIP`; the text was still hard to read. Compact profiles and PAN were not tested. | [Issue 222](https://github.com/astrobleem/oemdisplay-tandy/issues/222) |
| Tandy 1000 HX | Early Tandy driver package | No successful setup is recorded. | Windows Setup could not select the driver. It stopped while trying to copy a file named `O`. The issue is closed as completed, and the owner asked the reporter to download the new version. | [Issue 58](https://github.com/astrobleem/oemdisplay-tandy/issues/58) |

Every other adapter and machine has no physical report in this repository yet. That includes Video II, PC1512, ColorPlus, PCjr, Olivetti PC1, Yamaha, TEXT80, and CGA on hardware other than the PPC512. The emulator tests in each guide are not hardware reports. To report a run on real hardware, use the [hardware report form](https://github.com/astrobleem/oemdisplay-tandy/issues/new?template=hardware-report.yml).
