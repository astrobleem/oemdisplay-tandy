# Maze

A walk through a brick maze at night, one square at a time. Somewhere in the outer wall there is a door, and behind it
the sun is shining.

![Maze in 320x200 with 16 colors: the way out](SHOTS/320X16.PNG)

## Run

Run `MAZE.EXE`. Every level is a new random maze; they grow from 4x4 to 15x15 rooms.

| Key | Does |
| --- | --- |
| Up, Down | A step forward or back |
| Left, Right | A quarter turn |
| M | Map on or off |
| N | Another maze of the same size |
| 1 | Back to level 1 |
| D | The computer walks. Any key takes over |
| P | Pause. It also pauses when you go to another window |
| S | Sound on or off, on a Tandy |
| Enter | Next level, once you are out |
| Escape | Close |

Par is the shortest way out; match it for a "Perfect!". The map fills in as you look around: white is where you have been,
gray is what you have seen. Chalk marks on the floor help too. In 16 colors every level has its own bricks, and every
direction its own stars: **the moon is in the north**.

`MAZE.INI` keeps the highest level you reached, where the next game starts, and your best result on every level. The
160-wide screen has no room for the map.

`MAZE.EXE /S` is a screen saver that walks by itself; TSHELL uses it. Any key or a mouse move ends it.

## What is clever

- **One picture per step.** The view is painted in a piece of ordinary memory that has the layout of the driver's own
  bitmaps. Bytes are cheap there. Windows then has to draw a single picture.
- **Straight lines instead of texture.** A course of bricks runs to the vanishing point, so it is just a line. The
  mortar costs two pixels per column and needs no multiplication on the way.
- **The map draws runs.** A corridor that comes into view is one fill, not one for every square.
- **It never lags behind.** Keys that arrive during a drawing are all obeyed, and only the last position is drawn.
- **It looks before it paints.** The program asks the driver how it stores each color. If the answer is one it does not
  know, it draws with plain Windows calls instead (`MAZE /G` shows that).

## Speed

Forty moves of the built-in walk (`MAZE /T`) take 157 screen calls now and took 265 before, with about as many
pixels, by the count of our preview tool. The bricks add about 38 small fills in memory to each view. All in all a step
should take as long as in the earlier build, which was measured in an emulator at about 0.6 seconds in 16 colors and 0.35 to
0.4 in the 640-wide modes
([EVIDENCE/XTBENCH.TXT](EVIDENCE/XTBENCH.TXT)).

## Build and test

```text
python3 -B tools/EXLAB/BUILD.PY examples/MAZE --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR
python3 -B examples/MAZE/TEST.PY --sanitize
python3 -B examples/MAZE/BUILD.PY --dosbox DOSBOX-X --repo TOOLS --out NEW-DIR2 --main TEST.C
```

The second line checks the mazes, the walking and every view on any computer. The third builds the same test as a Windows
program; it writes `C:\MAZETEST.LOG`. Both must end with `replay=944589775`, because the drawing is assembly in one
and C in the other. `FONTGEN.PY` makes `FONT.H`. [EXLAB](../../tools/EXLAB/README.MD) explains the tools.

| File | Contents |
| --- | --- |
| GAME.H | Mazes, walking, par, the computer's walk |
| VIEW.H | The view, painted in memory |
| MAZE.C | Window, keys, map, results |
| SAVER.H | The screen saver, as before |
| SOUND.H | The Tandy's sound chip |

TESTS.MD and EVIDENCE describe the earlier build, which had gray walls and is kept in [ACCEPTED](../ACCEPTED/README.MD).

**Status:** built with Microsoft C 6 and exercised in all five screen modes under Wine, where the 16-bit test
gives the same checksum as the host. Not yet run on real Windows 3.0 or a real Tandy.
