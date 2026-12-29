# EXLAB: build and preview the example programs

Developer tools for `examples/`. Nothing here is needed on a Tandy.

| Tool | What it does |
| --- | --- |
| `BUILD.PY` | Runs an example's own BUILD.BAT with Microsoft C 6 in DOSBox-X, then binds its icon and pictures and marks it for Windows 3.0 |
| `MKICON.PY` | Turns a text drawing into an icon with 32x32 and 32x16 images in sixteen and two colors |
| `MKBMP.PY` | Turns a text drawing into a sixteen-color bitmap |
| `RIG.PY` | Prepares Wine with this project's fonts, window sizes, palettes and bitmap format |
| `RUN.PY` | Runs a program in one or all five Tandy modes, sends it keys and mouse, takes pictures and counts its drawing |

## Build

```text
python3 -B tools/EXLAB/BUILD.PY examples/COOKIE --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR
```

`TOOLS` holds the licensed period tools: `BIN`, `INCLUDE`, `LIB` and `DDK/286/INC`.
`OW19` is Open Watcom 1.9, used only for its resource compiler, `wrc`. With the
Microsoft SDK, `RC NAME.RC NAME.EXE` does the same job in DOS.
BUILD.PY takes the project's shared emulator lock and waits for it.

Unchanged Cookie source built this way gives the earlier COOKIE.EXE byte for byte.

## Preview

```text
python3 -B tools/EXLAB/RIG.PY --watcom OW19 --rig RIG
python3 -B tools/EXLAB/RUN.PY examples/COOKIE/COOKIE.EXE --rig RIG --out NEW-DIR --mode all -- shot:start key:space mark:click
```

Linux only: Wine 9.0 with wine32, Xvfb, xdotool, ImageMagick, Pillow, numpy, and root
for a private bind mount.

The program under test is copied and its GDI and USER imports are pointed at two
small libraries in `SHIM`. They report the chosen mode (size, 2, 4 or 16 colors, pixel
shape, four-plane bitmaps), snap colors to the palette, count drawing calls and
pixels inside the clip box, and pass everything on to Wine.

**The time estimate** charges 8 ms per drawing call, on the screen or in a memory bitmap, and
per pixel 40, 12 or 5 microseconds on the screen in 16, 4 or 2 colors and 25 in memory. The 8,
40 and 5 come from the notes for the earlier [Maze](../../examples/MAZE/README.MD), and 12 is interpolated. The 25 is
fitted to the 696 memory fills timed in [VISPART2](../../experiments/VISPART2/TESTS.MD), scaled from its
1500 emulator cycles to about 360. Use it to compare two versions of a program, not as a speed claim.

`--rom FILE` gives a program that reads the BIOS ROM a made-up 64 KB picture, so
[About This XT](../../examples/TABOUT/README.MD) can be shown as any machine.

**What a preview cannot show:** real-mode memory movement, real drivers, real speed,
sound, and hardware access. Window frames and buttons are Wine's, not Windows 3.0's.
A program that looks right here still needs real Windows 3.0 and a real machine.
