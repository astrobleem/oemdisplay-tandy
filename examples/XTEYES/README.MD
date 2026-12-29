# XTEyes

A pair of googly eyes that watches the pointer. It blinks, winks, crosses, gets sleepy and naps.

![Looking, crossed, winking, droopy, startled and asleep](SHOTS/MOODS.PNG)

## Run

Run `XTEYES.EXE` from anywhere. Put it in a corner and leave it there: when nothing moves it draws nothing, and
it remembers its place and color.

| Do this | And they |
| --- | --- |
| Move the pointer | Follow it. Move it fast and they are startled |
| Click an eye, or press L or R | Wink |
| Right-click, or press Space or B | Blink |
| Click between them, or press C | Cross |
| Press an arrow key | Look that way |
| Press I | Change color: blue, green, brown |
| Press N | Nap until the pointer moves |
| Leave them alone | Get droopy after a minute and fall asleep after two |

The colors, the nap and About are also in the system menu (Alt+Space).

## What is clever

- **One copy moves an iris.** The iris is a ready-made tile with a white border as wide as its largest step,
  so drawing it in the new place also wipes out the old one.
- **The eyes take turns.** A tick draws one eye at most. A lid coming down copies only the rows that change.
- **It never scratches the outline.** The eyes are ovals and the tile is a rectangle, so the art generator works out how far
  the iris can go. The test runs the program's own code over every place it can reach.
- **Round in every mode.** Pixels are wide in 160x200 and narrow in 640x200. The eyes are drawn from shapes in
  real units, once for each width.

## Build and test

```text
python3 -B tools/EXLAB/BUILD.PY examples/XTEYES/SOURCE --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR
python3 -B examples/XTEYES/TESTSRC/GEOMTEST.PY
python3 -B examples/XTEYES/TESTSRC/MKEYES.PY examples/XTEYES/SOURCE
```

The last line redraws the art and `XTGEOM.H`. [EXLAB](../../tools/EXLAB/README.MD) explains the tools.

This is version 2.0. TESTS.TXT, EVIDENCE and SHA256.TXT describe version 1.0, which is kept in
[ACCEPTED](../ACCEPTED/README.MD).

**Status:** built with Microsoft C 6 and played in all five screen modes on real Windows 3.0 in an emulated Tandy
([what was tested](../NATIVE.MD)). Not yet run on a real Tandy.

XTEyes is original code and art under the MIT license in LICENSE.TXT. It was inspired by the classic xeyes and by Michael
Duerr's [WinEyes](https://github.com/michaelduerrwhiteduck/WinEyes), and uses nothing from either.
WINEYES.TXT is the WinEyes notice.
