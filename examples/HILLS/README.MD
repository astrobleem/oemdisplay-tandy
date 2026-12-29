# Wallpapers

Five scenes for the desktop, drawn for every Tandy screen mode, and a small program to pick one.

![The chooser in 320x200 with 16 colors](SHOTS/320X16.PNG)

## Run

Copy `HILLS.EXE` and the `.BMP` files for your screen to one folder and run it. Pick a scene and press **Use this**. The
picture appears the next time Windows starts. **Put back** restores the wallpaper you had before, or none.

| Screen | Copy these | Each takes |
| --- | --- | --- |
| 160x200, 16 colors | `*160.BMP` | 16 KB |
| 320x200, 16 colors | `*320.BMP` | 32 KB |
| 320x200, 4 colors | `*32C.BMP` | 32 KB |
| 640x200, 4 colors | `*64C.BMP` | 64 KB |
| 640x200, black and white | `*64M.BMP` | 16 KB |

Windows 3.0 keeps the wallpaper in memory, so on a 640 KB machine a smaller one leaves more room for programs. After
changing the screen mode, run the chooser again and pick the matching picture.

The arrow keys move through the scenes, Enter uses one, Tab reaches the buttons and Escape closes.

![Every scene in every mode](SCENES.PNG)

## What is clever

- **Drawn five times, not shrunk.** The scenes are described in real-world units and painted for each
  mode's own pixels and colors, so the moon is round everywhere.
- **The preview is read from the file.** It takes every second dot of every second row, 25 rows at a time, and keeps no
  picture in memory.
- **It changes two lines of WIN.INI and remembers both.** The old values wait in HILLS.INI, including
  the case where there were none.

## Build

```text
python3 -B tools/EXLAB/BUILD.PY examples/HILLS --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR
python3 -B examples/HILLS/BUILDART.PY
```

The second line repaints every picture and needs only Pillow. `HILL160.BMP` and `HILL320.BMP` are the original
Meadow, byte for byte; TESTS.TXT and SHA256.TXT describe that first pair, and `HILL160.PNG` and `HILL320.PNG` show them on
the real desktop. [EXLAB](../../tools/EXLAB/README.MD) explains the tools.

**Status:** the chooser is built with Microsoft C 6 and was used in all five screen modes on real Windows 3.0 in an emulated
Tandy ([what was tested](../NATIVE.MD)). Not yet run on a real Tandy.
