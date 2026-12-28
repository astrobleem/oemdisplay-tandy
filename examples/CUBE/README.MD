# Rotating cube

A Windows 3.0 real-mode / 8088 screen saver with flat illumination,
ordered dithering and a twelve-edge wireframe. This is a local review
candidate; publication is separate. The active source now includes the Cube
rendering speedup; the historical standalone kit remains unchanged.

The renderer uses a 130-byte quarter-wave table, four Q8 rotation products
per frame and eight orthographic vertices. Symmetry shares coordinate and
lighting calculations. Windows GDI erases and copies only the union of the
old and new projected bounds. Dither and Wire use a monochrome memory bitmap;
Flat retains the compatible color bitmap. It requires no FPU,
EMS/XMS, raw video layout, driver replacement or full-screen shadow bitmap.
The largest sizing envelope is 224 by 128 pixels; the actual copy is smaller.
Input returns to the message loop between complete frames.

The compact settings panel fits 160 by 100. A candidate Tandy Start adds Cube
to its existing idle policy, preview, busy/ownership checks and shutdown.
Its saver selector also has a compact layout for the 100-line display.
The native DOS installer preserves the original shell/input pair, checks exact kit and
baseline identities, supports undo, and retains existing configuration.
The current accepted shell/runtime packets are preserved separately.

See [installation and controls](README.TXT) and [qualification](TESTS.MD).
Source, build commands and developer-only native controllers are in SOURCE.
The source ZIP layout and rebuild prerequisites are in [BUILDSRC.TXT](BUILDSRC.TXT).
No Windows media, installed guest tree, licensed SDK/toolchain or emulator
belongs in either runtime or source packet.

Native builds need an explicit coordinated slot, existing shared emulator
lease, external MSC6/DDK tools and DOSBox-X:

```text
python SOURCE/BUILD.PY --toolchain EXTERNAL-INPUTS --dosbox DOSBOX-X --lease SHARED-LEASE --out FRESH-BUILD
python ../TSHELL/BUILD.PY --toolchain EXTERNAL-INPUTS --dosbox DOSBOX-X --lease SHARED-LEASE --out FRESH-SHELL
python SOURCE/BUILDIN.PY --toolchain EXTERNAL-INPUTS --dosbox DOSBOX-X --lease SHARED-LEASE --out FRESH-INPUT
python SOURCE/BUILDSET.PY --watcom WATCOM --cube FRESH-BUILD/CUBE.EXE --shell FRESH-SHELL/TSHELL.EXE --idle FRESH-INPUT/TSINPUT.DLL --old-shell ACCEPTED-TSHELL.EXE --old-idle ACCEPTED-TSINPUT.DLL --out FRESH-INSTALLER
python SOURCE/RUNHOST.PY --out FRESH-HOST-CHECKS
```

The native controller CUBECTL is developer-only. Its default task exercises
settings, preview, the shell selector and real idle launch. Its `/Q` route
runs Cube's native render/input suite and then exits the private Windows
fixture so DOS can test undo/reinstall. Never install that controller or run
it in a Windows session with user work.

The installer baseline inputs are the first-party `TSHELL.EXE` and `TSINPUT.DLL`
from `distributions/WINXT` at commit
`54ede71df5b569c70fb18a3825caf75f88d0406f`. Their exact sizes, SHA-256 and
CRC-32 values are in `EVIDENCE/BUILD/INSTALL.JSN`. They are already public
project files; consumers use the complete Cube kit. Licensed MSC6/DDK inputs
remain external and are never included in either packet.

CI runs current host math/bounds/policy checks and independently replays the
preserved historical standalone packet with its strict native receipt gate. It does not run Windows,
replace a native receipt, or publish a release.

The separately staged full Windows XT Cube update can be built using the
qualified R4 output (including its native installer sources), a fresh Cube
build and Open Watcom with tools/FONTPACK/EXCUBE.PY. It changes only CUBE.EXE
and the matching Setup/repair executables, without changing R4 or the old
standalone kit.
