# Changes

Published Tandy EX/HX packages, newest first. Unless a line says **real
hardware**, its evidence comes from Windows 3.0 real mode in an emulator. The
other adapters' packages keep their own notes in their [install guides](DOWNLOADS.MD).

## windows-xt-2026-12-27-r4: WXTEXR4.ZIP (current)

- **Fresh installs from the original floppies.** `SETUP FRESH` no longer
  mistakes the disks' volume labels for missing files (commit 36bb2c1).
- **An undo.** The [EXR4 recipe](../tools/FONTPACK/EXR4.PY) saves the four
  Windows files that a first install replaces, and `C:\UNDOXT` restores them. It
  never replaces files it finds in `C:\XTSAVE`, and it removes `SOUND.DRV` if
  Windows had none before.
- **A long line in WIN.INI no longer strands an install.** `WXTEXRC.ZIP` stops on
  one after it has already switched `SYSTEM.INI` to Tandy Start, and a `run=` line
  of about 290 characters or more overruns a buffer there.
- `SETUP UPDATE` checks free space first and refuses a Windows folder it does
  not support. `DISPWIN` and `STARTXT` name the step that really failed.
- An on-disk `TROUBLE.TXT`, plus the [troubleshooting](TROUBLE.MD) and
  [uninstall](UNINSTALL.MD) pages.

The EXR4 installer passed the existing 14 install, undo and failure tests on
stand-in files. Genuine Windows 3.0 emulator qualification now also covers
original-media FRESH, STARTXT to the 320x200 sixteen-color desktop and clean
DOS return; UPDATE, STARTXT, UNDOXT, and restored stock Windows launch/exit.
All four saved settings files were restored byte-for-byte. No new physical
EX/HX R4 test is claimed. Its display drivers are the same bytes as r2.

### Other packages on main

- **CGA: a choice for the Amstrad PPC512.** `SETUP C:\WINDOWS PPC512` is the
  160x100 profile without blanking. **Real hardware:** a PPC512 owner reported
  that this driver stopped the flicker. IBM CGA users should keep `100`.
- **CGA: upgrades work.** The new installer accepts installations made by both
  earlier public `CGA.ZIP` files. The current one refuses the older of them.
- **CGA: two shorter titles** in Windows Setup, in `CGA.ZIP` and `SFCGA.ZIP`.
- **A license.** Project-authored code, fonts and tools are under the
  [MIT License](../LICENSE). It does not cover the display drivers or other parts
  with their own terms.

## windows-xt-2026-12-21-r2: WXTEXRC.ZIP (replaced by r4)

- The default 320x200 System font has its narrow capital M and W again.
- Drivers, apps and savers are unchanged from the package below.

## windows-xt-2026-12-21 (replaced by r2)

- Faster Notepad typing at 320x200 in sixteen colors. **Real hardware:** the
  owner saw this on a Tandy 1000 EX.
- Hardware panning keeps the picture lit during ordinary moves. **Real
  hardware:** smooth on the same EX.
- Faster pixel packing, text and mouse pointer in the 160x200 and 320x200
  modes, and a faster pointer in both 640x200 modes.
- Microsoft's `CGA.GR2` is no longer in the download. Setup reads it from your
  own Windows files.
- Withdrawn within the hour because it still held the old wide System font.

## November 2026: WXTF1107.ZIP

- Six optional **XT Tandy** application fonts and three compact **Helv** fonts.
- A narrower System font for the 640-wide, 160-wide and HPXY displays that keeps
  Windows' dialog spacing.

## November 2026: WXT61107.ZIP

- Five optimized fixed-resolution drivers in one package.
- Four screen savers: Cube, Starfield, Matrix and Ovals. Maze is retired.
- New installs start in fixed 320x200, sixteen colors, without panning.

## Earlier: WINXT.ZIP

- The first single-package installer: Tandy Start, HPXY panning, fonts, sound,
  Pinball and the DOS clipboard.

Older milestones are described in [release notes](RELEASES/RC7.MD) and the
[development status](STATUS.MD).
