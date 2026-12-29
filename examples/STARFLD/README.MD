# Starfield

A flight through space, as the Windows XT screen saver or as a full-screen demo.

![Starfield in 320x200 with 16 colors](SHOTS/320X16.PNG)

## Run

Choose it in **System > Screen saver**, or run `STARFLD.EXE`. Any key, a mouse button or moving the mouse ends it.

| Command | Meaning |
| --- | --- |
| `STARFLD` | Demo |
| `STARFLD /S` | Screen saver, as the shell starts it |
| `/V1` `/V2` `/V3` | Slow, normal, fast |
| `/N16` `/N32` `/N64` | Number of stars |

The shell's settings are in `TSHELL.INI`, under `[Starfield]`: `Speed` (1 to 3) and `Stars` (16, 32 or 64). Missing or
wrong values mean speed 2 and 32 stars. As a screen saver it waits for held keys to be released before
Windows gets the keyboard back, and it restores the mouse pointer. It installs nothing and has no password lock.

## What is clever

- **Depth from almost nothing.** Far stars are one dim pixel. They turn light gray, then white, then grow, and
  the closest rush past with a short trail. One in five has a color.
- **Two stars per tick, about five drawing calls.** The near ones get most of the turns, so the front of the
  picture moves smoothly while far stars wait.
- **No division for the view.** Two small tables turn distance into screen position.
- **You are steering.** The point you fly toward wanders slowly around the middle of the screen.
- **Wait a minute.** Now and then a small planet with a ring drifts by.

## Build and test

```text
python3 -B tools/EXLAB/BUILD.PY examples/STARFLD/SOURCE --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR
python3 -B examples/STARFLD/SOURCE/RUNHOST.PY
```

The second line checks the star math on any computer, with 16-bit numbers like the real program's.
[EXLAB](../../tools/EXLAB/README.MD) explains the tools. TESTS.MD describes the earlier version.

**Status:** built with Microsoft C 6 and played in all five screen modes on real Windows 3.0 in an emulated Tandy
([what was tested](../NATIVE.MD)). Not yet run on a real Tandy.
