# Matrix

Green digital rain, as a demo or as the Windows XT screen saver.

![Matrix at 320x200 with 16 colors](SHOTS/320X16.PNG)

## How to run

- `MATRIX.EXE` runs the animation on its own. Any key, mouse button or real mouse movement closes it.
- `MATRIX.EXE /S` is the screen saver. The shell (TSHELL) decides when it starts; the rules for starting and waking are in [README.TXT](README.TXT) and have not changed.

## Controls

| Input | Demo | `/S` saver |
| --- | --- | --- |
| Any key | Closes | Wakes; held keys are drained before the screen returns |
| Escape | Closes | Wakes |
| Mouse button | Closes | Wakes; a held button is drained |
| Mouse movement | Closes, from 3 pixels on | Wakes |
| Window deactivated or task switch | Closes | Closes without taking focus back |

## What is clever

- **A drawing budget.** The earlier version repainted the whole screen for every step, about two and a half
  seconds on an 8088 by our estimate. This one draws at most five characters per 55 ms tick, four in 16 colors: about
  44 ms of work.
- **Long trails for free.** A stream changes four characters per step however long it is: the white head, the
  one behind it, the middle that dims and the end that goes dark.
- **One copy per character.** All signs are drawn once, in four shades, into one bitmap. A changed character is
  one 8x8 copy from it.
- **No freeze at the start.** The screen goes black in thin strips from the top while the first streams begin.
- **Watch long enough** and WINDOWS XT, TANDY or 8088 appears in one column for a few seconds.

## How to build

    python3 -B tools/EXLAB/BUILD.PY examples/MATRIX/SOURCE --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out FRESH-DIR

See `tools/EXLAB/README.MD` for the toolchain paths. The host checks run with `python3 examples/MATRIX/SOURCE/RUNHOST.PY`.

**Status:** built with Microsoft C 6 and played in all five screen modes on real Windows 3.0 in an emulated Tandy
([what was tested](../NATIVE.MD)). Not yet run on a real Tandy.
