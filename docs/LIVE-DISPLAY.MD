# Live resolution switching and panning

Windows XT previews can change the display while Windows 3.0 is running. A
**resolution switch** changes the active screen mode. A **viewport** instead
shows part of a larger desktop; panning moves that view without moving the
windows relative to the desktop. The optional fixed-screen **window workspace**
in [PAN](PANNING.MD) moves windows and does not create a larger framebuffer.

**For installation, use [current downloads](DOWNLOADS.MD).** The table below
describes separately tested previews, not a feature list for the ZIPs. The
current Tandy, CGA, PCjr and ColorPlus packages already offer panning on their
supported profiles; that does not give them live entry into or exit from those
profiles. Some previews use a Start menu or F5; others use an isolated test
control with one known open window. There is no universal hotkey or installer
for the previews.

## What was demonstrated

All examples below ran in Windows 3.0 real mode in emulation. Each live test
kept the same application window open and returned to the starting display
configuration. Listed widths describe the guest modes, not the size of a
scaled recording.

| Display | Live mode pair | Panning desktop → visible viewport | Preview controls |
| --- | --- | --- | --- |
| [Tandy 1000 EX/HX](DRIVERS.MD) | 320×200 ↔ 160×200, both 16 colors | 640×256 → 320×200, 16 colors; both axes | F5 in the width panel; Start menu for panning entry/return, driver to move the view. |
| [Tandy SL/2 Video II](TGA2.MD) | 640×200 ↔ 320×200, both 16 colors | 640×200 → 320×200, 16 colors; horizontal | F5 in the width panel; Start menu and panning panel, with a separate test control for an intermediate position. |
| [IBM CGA RGBI](CGA.MD) | 640×200 ↔ 320×200, two displayed inks in this pair | 320×200 → 160×100, 16 colors; both axes | Isolated test controls; the 16-color viewport uses the RGBI text raster, not a native 160×200 mode. |
| [IBM PCjr](PCJR.MD) | 160×200 ↔ 320×200, both 16 colors | 640×400 → 320×200, 16 colors; both axes | F5 in the width panel; isolated panning control with a protected video page. |
| [Amstrad PC1512](PC1512.MD) | 640×200 at 16 colors ↔ 320×200 at 4 | 640×200 → 320×200, 4 displayed colors while cropped; horizontal | F5 in the width panel; separate driver control for panning. |
| [Plantronics ColorPlus](PCP.MD) | 320×200 at 16 colors ↔ 640×200 at 4 | 640×400 → 320×200, 16 colors; both axes | Isolated test controls. |
| [Olivetti PC1, B000h](../experiments/YAMAHA/README.MD) | 160×200 at 16 colors ↔ 320×200 at 4 | 320×240 → 160×200, 16 colors; both axes | F5 in the width panel; isolated panning control, custom PC1 emulator model. |
| [Standalone Yamaha, B800h](../experiments/YAMAHA/README.MD) | 160×200 at 16 colors ↔ 320×200 at 4 | 320×400 → 160×200, 16 colors; both axes | Isolated test controls, separate B800h emulator profile. |

Limits of the current emulator previews:

- **SL/2 Video II:** In one Windows session, panning can return home and be
  turned off before a 640×200 → 320×200 → 640×200 live width switch. The same
  Notepad window stays open, and panning can be turned back on afterward.
  This does not switch width while panning is active. The matching
  viewport-only `PANBUILD.PY` build retains the 640x200 logical desktop
  while cropping to either 320-pixel half; it does not contain the
  separate logical-width `WINVIEW.EXE`. Install the existing guarded
  Video II support fonts, expanded grabber and startup assets and use
  `T2WIN`; retain the exact 48K DOS reservation. Do not combine a
  panning-active state with a logical-width change.
- **ColorPlus:** The native live-width preview and the software panner are
  separate builds. The width preview refuses to switch while a modal dialog
  is open.
- **Standalone Yamaha:** In the emulator, all four inks can scan out across
  the wide mode. In the current test harness, stock Windows needs an explicit
  desktop repaint to fill the newly exposed right half. This is not a released
  driver fix.

The demonstration is not a physical-hardware qualification. The older
[Tandy HPXY panning test on a real EX](SHOWCASE.MD#panning-on-real-tandy-hardware)
verified moving an already selected panning viewport, not switching into or out
of it. In the live-width preview, switching to 160×200 with Notepad open has
also frozen on a real Tandy. Do not treat the two results as one test.

See the [screenshots and demonstrations](SHOWCASE.MD#live-display-previews-across-eight-adapters)
and the [Tandy live-width source guide](../experiments/LIVEWIDTH/README.md).

## Build the previews from source

- Tandy EX/HX: [live width source](../experiments/LIVEWIDTH/README.md).
  The later full-panning demo has no matching source build in this tree.
- [IBM CGA live width and RGBI panning](../experiments/CGALIVE/README.md)
- [Amstrad PC1512 live width and horizontal panning](../experiments/LIVEWIDTH/pc1512/README.md)
- [Plantronics ColorPlus mode switching and software viewport](../experiments/COLORPLUS/README.md)
- Tandy SL/2 Video II: [live horizontal panning builder](../experiments/LIVEWIDTH/sl2/PANBUILD.PY)
  and [guarded F5 width panel builder](../experiments/LIVEWIDTH/sl2/ordinary/BUILD.PY)

- IBM PCjr: [guarded live width build](../experiments/LIVEWIDTH/README.md) using `--pcjr` and
  [owned-shell live panning builder](../experiments/LIVEWIDTH/pcjr/PANBUILD.PY).
- [Olivetti PC1 B000h renderer and owned panning source](../experiments/PC1B000/README.md).
  The private B000 mapping model and optional ordinary preview panel are
  included as developer source. The separate `pan-owned` geometry build
  is restricted to the verified sole Windows task, not the ordinary
  F5 panel or multi-task shell.
- Standalone Yamaha B800h: [viewport and native-mode source](../experiments/LIVEWIDTH/yamaha)
  (separate from Olivetti PC1 B000h).

These are source builds for disposable test setups, not replacements for
the current download packages. SL/2 builders take `--tools`, `--dosbox`,
`--out` (new directory), and `--lease` (existing writable lock file).
Bring your own period toolchain and legal Windows 3.0 test media.
