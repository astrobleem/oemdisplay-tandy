# GIF to BMP

Turn a GIF into a picture Paintbrush can open, with a preview, and make it your wallpaper.

![A GIF of a duck, converted and previewed](SHOTS/320X16.PNG)

## Run

Copy `GIFLOAD.EXE` and `SAMPLE\DUCK.GIF` to a folder and run it. Pick a GIF, press **Convert**, and the picture
appears as it will look on your screen. The new file goes next to the GIF, and nothing is ever overwritten.

| Key | Does |
| --- | --- |
| Arrows, Home, End, a letter | Move in the list |
| Enter | Open a folder or drive |
| Backspace | Up one folder |
| Alt+C | Convert |
| Escape | Stop a conversion and remove the unfinished file, or close |
| Alt+S | Type another name for the new file |
| Alt+D | Dither: mix dots for smoother shades, best in 2 and 4 colors |
| Alt+F | Full size. Any key goes back |
| Alt+P | Open the new file in Paintbrush. This program closes, to leave Paintbrush the memory |
| Alt+W | Use it as wallpaper the next time Windows starts |

In the 160-wide mode the list and the picture take turns. Press **Preview** or **List** to switch.

**What it accepts:** one picture per file, up to 320x200, up to 256 colors and 256 KB, interlaced or not. Animations,
transparency and other extensions are refused with the reason. Files are written for the screen you are using: 16,
4 or 2 colors.

## What is clever

- **It never holds the picture in memory.** The decoder writes each row straight to its place in the BMP, and the
  preview reads back only the rows and dots it shows.
- **Picking a file is instant.** Size, colors and interlacing come from the first bytes of the file.
- **Bad files are safe.** The decoder checks every code. It has been fed 10,000 damaged files under memory checkers, and
  a failed conversion leaves nothing behind.
- **Empty floppy drives stay quiet.** Drives are listed without touching them.

## Build and test

```text
python3 -B tools/EXLAB/BUILD.PY examples/GIFLOAD --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR
gcc -DHOSTCLI -o gif examples/GIFLOAD/GIFCORE.C
python3 -B examples/GIFLOAD/TESTHOST.PY --exe ./gif --out NEW-DIR
```

The test compares every pixel with Pillow in every palette. `FUZHOST.C` explains the damaged-file run, and
`SAMPLE/DUCK.PY` paints the duck. [EXLAB](../../tools/EXLAB/README.MD) explains the tools.

EVIDENCE, EVIDENCE.JSON, SHA256.JSON and MILESTONE.ZIP belong to the first version, which is still in
[TANDYLAB](../TANDYLAB/README.MD). Its test tools for real Windows 3.0 are in MILESTONE.ZIP.

**Status:** built with Microsoft C 6 and played in all five screen modes on real Windows 3.0 in an emulated Tandy
([what was tested](../NATIVE.MD)). Not yet run on a real Tandy.

GIF is a CompuServe format, and "The Graphics Interchange Format(c) is the Copyright property of CompuServe
Incorporated. GIF(sm) is a Service Mark property of CompuServe Incorporated." The decoder was written from the published
description and contains no other program's code.
