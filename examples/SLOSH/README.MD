# Slosh

A little fish tank you can shake. The duck does not mind.

![Slosh in 320x200 with 16 colors](SHOTS/320X16.PNG)

## Run

Run `SLOSH.EXE` from anywhere. It remembers where you leave it.

| Do this | And |
| --- | --- |
| Drag the title bar | The water feels every start, stop and turn |
| Click or stir the water | It splashes: down from above, up from below |
| Click the duck, or press D | It goes diving |
| Press Left or Right | The whole tank gets a push |
| Press Space | A pebble drops somewhere |

The tank rests while another window is in use or while it is an icon.

## What is clever

- **Real springs.** The water is 24 columns, each on a spring and pulling at its neighbors, in whole numbers only. A
  firm shake throws it 20 pixels high, and it settles in about four seconds.
- **One copy, up or down.** A picture in memory holds a strip of sky, crest and water. Copied a few rows higher
  or lower, it repairs any stretch of surface, whether the water rose or fell there.
- **The worst first.** The program knows the row where the water stands on the screen in every narrow cell. Each
  tick repairs the stretches that are furthest behind. In wild water they may be a row or two off, which makes them
  wide and the wave quick. Calm water is exact.
- **It learns your speed.** The first picture is timed, and a faster computer gets more repairs per tick.
- **No flicker.** Duck, fish and bubbles are tiles with a border of their own background: drawing the new
  place wipes the old one.

At rest it uses about a fifth of an EX's time by our estimate, in the wildest water nearly all of it, and as an icon none.

## Build and test

```text
python3 -B tools/EXLAB/BUILD.PY examples/SLOSH --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR
gcc -o testwat examples/SLOSH/TESTWAT.C && ./testwat
python3 -B examples/SLOSH/SHEET.PY
```

The second line checks the water on any computer. The third turns the drawings in SHEET*.ART into the
bitmaps and `SHEET.H`. [EXLAB](../../tools/EXLAB/README.MD) explains the tools and the estimate.

TESTS.MD, EVIDENCE and MANIFEST.JSON describe the first version, a plain tank without inhabitants.

**Status:** built with Microsoft C 6 and played in all five screen modes on real Windows 3.0 in an emulated Tandy
([what was tested](../NATIVE.MD)). Not yet run on a real Tandy.
