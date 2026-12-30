# Wonderland Royal Pinball

The pinball game for the next Windows XT package: the Queen of Hearts, Alice, the
White Rabbit's pocket watch and a rabbit hole between the flippers.

![Wonderland Royal Pinball in 320x200 with 16 colors](SHOTS/320X16.PNG)

It has [its own repository](https://github.com/astrobleem/wonderland-pinball), with the source, an
ELKS version and a 3D edition you can play in a browser. This folder only holds the exact file
that goes into the Windows XT package.

## Play

Copy `PINBALL.EXE` to your Windows 3.0 disk and run it.

| Key | Action |
| --- | --- |
| Space | Start a game; hold and release to shoot the ball |
| A or Left, L or Right | Left and right flipper |
| P | Pause (losing focus also pauses) |
| S | Sound on or off |
| Alt+F4 | Quit |

The best score is kept in `WONDER.INI` in the Windows directory.

## All five screen modes

| 160x200, 16 colors | 320x200, 4 colors |
| --- | --- |
| ![160x200x16](SHOTS/160X16.PNG) | ![320x200x4](SHOTS/320X4.PNG) |

| 640x200, 4 colors | 640x200, 2 colors |
| --- | --- |
| ![640x200x4](SHOTS/640X4.PNG) | ![640x200x2](SHOTS/640X2.PNG) |

## Take a newer version

[PIN.JSN](PIN.JSN) names the commit and the checksum. To move to a newer one, fetch your clone
of the game's repository and run:

```text
python3 -B examples/PINBALL/UPDATE.PY ../wonderland-pinball
python3 -B tools/FONTPACK/EXAPPS.PY --help
```

The first command copies the game and pins it. The second shows how to build the next Windows XT package with it.

The game is under the [MIT license](LICENSE.TXT). The earlier Pinball example is in this
repository's history.

**Status:** this exact file was played in all five screen modes on real Windows 3.0 in an emulated Tandy
([what was tested](../NATIVE.MD)). Its own repository records what was tested on a Tandy 1000 EX.
