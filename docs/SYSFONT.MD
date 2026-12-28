# Graphics System fonts

These drivers-only packages revise the Windows **System** face used by menus,
titles and controls. Each font resource preserves its own advances, metadata
and extended coverage; Fixed/Terminal faces are retained. The source CGA 320
default now selects separate six-row UI6 and compact controls, so that selection
changes UI metrics compared with the former large profile. The approved nine-pixel M/W and I/J/C/E/S
spacing remain intact. Existing low-resolution dialog clipping can remain.

> Current CGA package: [SFCGA.ZIP](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt/SFCGA.ZIP)
> was republished on 2026-11-20. Its CGA folder has the six-row UI6 320 default:
> `cga320` installs `CGA32C.DRV`, and the package includes `UI6SYS.FON`. See
> [the UI checkpoint](../tools/RESUI/README.MD) for measured limits.

| Hardware | Driver source with revised System fonts |
| --- | --- |
| Tandy EX/HX; five fixed modes and shared panning paths | [Corrected full Tandy EX/HX release (includes the driver-only folder)](https://github.com/astrobleem/oemdisplay-tandy/releases/tag/windows-xt-2026-12-27-r4) |
| IBM CGA RGBI; fixed, compact and panning choices | [SFCGA.ZIP](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt/SFCGA.ZIP) |
| IBM PCjr fixed/panning | [SFPCJR.ZIP](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt/SFPCJR.ZIP), corrected 12-row System font; original drivers unchanged. |
| Plantronics ColorPlus fixed/panning | Older package still uses the wide XTE M/W; replacement is not yet qualified. |
| Amstrad PC1512 | [SF1512.ZIP](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt/SF1512.ZIP) |
| Tandy SL/2 Video II (candidate runtime unverified) | [SFTGA2.ZIP](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt/SFTGA2.ZIP) |
| Olivetti PC1 / Yamaha B000h | [SFPC1.ZIP](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt/SFPC1.ZIP) |
| Yamaha B800h | [SFYAMA.ZIP](https://github.com/astrobleem/oemdisplay-tandy/releases/download/windows-xt/SFYAMA.ZIP) |

**Amstrad PC1512 (SF1512.ZIP):** the ZIP's `INSTALL.TXT` and `INSTALL.BAT` mention
a `P15SET` step, but no published ZIP contains `P15SET.EXE`, so skip that step.
The ZIP extracts a `PC1512` folder. Do this instead:

1. Extract `SF1512.ZIP`.
2. Copy the contents of its `PC1512` folder to `C:\P15EXP`.
3. Exit Windows to DOS, then run `C:\P15EXP\INSTALL`. It copies `CGA.GR2` and
   `PC1512.DRV` into your Windows `SYSTEM` folder and starts Windows Setup.
4. In Windows Setup choose Display, Other, `C:\P15EXP`, then
   Amstrad PC1512 640x200 16 colors.
5. Start Windows with `C:\P15EXP\P15WIN`.

## Optional System sizes

Choose a proportional System face by pixel height: [7](../tools/XTFONTS/EXTRAS/UI7SYS.FON),
[9](../tools/XTFONTS/EXTRAS/UI9SYS.FON), [10](../tools/XTFONTS/EXTRAS/UI10SYS.FON),
or [11](../tools/XTFONTS/EXTRAS/UI11SYS.FON). The existing fonts and package defaults
are unchanged. All four booted and rendered in Windows 3.0 real mode at 160x200 and
320x200 in emulation; some dialogs may not fit with larger fonts.

With Windows closed, back up SYSTEM.INI, copy the chosen file beside it, and set
`fonts.fon` under `[boot]` to that filename. Leave the Fixed and OEM font lines
unchanged. Start Windows with the usual adapter launcher and memory reservation.
Restore the prior `fonts.fon` value to undo the change.

## Drivers-only packages

Use an existing Windows 3.0 installation. Exit Windows, extract the matching
folder to the location required by its existing launcher: Tandy under
`C:\SFONTS\WINXT` (preserving any installed `C:\WINXT`), PCjr at `C:\JRPAN`,
ColorPlus at `C:\CPPAN`, and Video II at `C:\T2EXP`. Other driver source folders
can use their normal hardware-guide location. Run the packet's normal memory
guard where required, then run
Windows `SETUP` from DOS. Choose **Display → Other**, enter that extracted folder,
select your existing matching hardware/profile and **Complete Changes**. Give
the same folder again for the driver disk; give original Windows media for OS
disk requests. For Tandy EX/HX, start from the extracted driver folder with
`CD \SFONTS\WINXT` then `DISPWIN C: \WINDOWS` (use your actual paths).
This existing driver entry performs the required reservation and grabber/panning
preparation. The legacy full-install `STARTXT`/`FIXXT` route manages its original
font set, so use `DISPWIN` for this driver-only installation. Other hardware uses
its matching driver launcher/guard; respect every reservation failure. See the
included `SYSFONT.TXT` and existing hardware instructions. No Python or new
installer is needed. Existing full-install archives remain available.

The released packages retain their original profile selections: XTE for
Tandy 320x200x16 and PCjr/ColorPlus; XTC for the other broad graphics paths;
CG1/CG2 for compact CGA. The OEM producer now selects by
physical viewport: CG1 at 160 pixels, separate hand-tuned six-row UI6 at
320 pixels, and corrected XTC at 640 pixels. Low viewports select existing
4x6 Fixed/Terminal companions so Windows 3.0 dialogs also scale appropriately;
the font bytes and deliberate monospace behavior are preserved. Graphics
OEM chrome changes while rendering segments, fixups, aspect, palettes and
memory guards remain exact. HPXY retains its already compact accepted driver
identity for its normal guarded launcher. The ordinary CGA 320 and 320C
paths agree, while 320L explicitly retains the legacy large option.
See [the current measured limits](../tools/RESUI/README.MD), including
remaining 160-pixel application-dialog overflow. TEXT80/TXT40 stay unchanged
by Chad's explicit acceptance; their redesign is out of scope.

Native emulator checks covered font widths/pixels, menus/dialogs, cold starts,
ordinary Setup switching and shared panning paths. Video II's font selection and
package staging were checked, but its candidate runtime has **not** been tested
on a matching SL/2 fixture. PC1 checks establish logical Windows rendering, not
physical scanout. Physical hardware remains untested, and fonts do not fix or
diagnose PPC512 flicker. The no-blanking PPC512 driver is in the full [CGA package](CGA.MD#amstrad-ppc512), not here.

TEXT80/TXT40 remain an open requirement. Their selected System face still
has eight-pixel fixed advances, and the current cell presenters cannot render
arbitrary proportional glyph pixels exactly. This checkpoint does not change
their defaults, implement an exact pixel fallback, or mark them complete or
exempt. Deliberate monospace application/Terminal faces are a separate role.
