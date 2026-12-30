# Examples

Programs for Windows 3.0 in real mode, on a PC with an 8088. They fit every Tandy screen mode, from 160x200 with 16
colors to 640x200 in black and white (Tandinator starts at 320x200). Click a picture to read more.

![Slosh, XTEyes, Pinball, Maze, Fly Swat, Cookie 2 and Ovals, moving](../docs/PROMO/DESKTOP.GIF)

## Games

| | | |
| --- | --- | --- |
| <a href="PINBALL/README.MD"><img src="PINBALL/SHOTS/320X16.PNG" alt="Wonderland Royal Pinball" width="250"></a><br>**[Wonderland Royal Pinball](PINBALL/README.MD)**<br>Flippers, bumpers and a queen. Chosen for the next Windows XT package. | <a href="MAZE/README.MD"><img src="MAZE/SHOTS/320X16.PNG" alt="Maze" width="250"></a><br>**[Maze](MAZE/README.MD)**<br>A brick maze at night. Behind the door the sun is shining. Also a screen saver. | <a href="SWAT/README.MD"><img src="SWAT/SHOTS/320X16.PNG" alt="Fly Swat" width="250"></a><br>**[Fly Swat](SWAT/README.MD)**<br>Keep the flies off the picnic. Mind the bee! |
| <a href="COOKIE2/README.MD"><img src="COOKIE2/SHOTS/320X16.PNG" alt="Cookie 2" width="250"></a><br>**[Cookie 2](COOKIE2/README.MD)**<br>One cookie, then a bakery, then a factory. | <a href="TANDINAT/README.MD"><img src="TANDINAT/SHOTS/320x200x16.PNG" alt="Tandinator" width="250"></a><br>**[Tandinator](TANDINAT/README.MD)**<br>Think of somebody. It guesses who. |  |

## Things for the desktop

| | | |
| --- | --- | --- |
| <a href="SLOSH/README.MD"><img src="SLOSH/SHOTS/320X16.PNG" alt="Slosh" width="250"></a><br>**[Slosh](SLOSH/README.MD)**<br>A fish tank. Drag it and the water knows. | <a href="XTEYES/README.MD"><img src="XTEYES/SHOTS/320X16.PNG" alt="XTEyes" width="250"></a><br>**[XTEyes](XTEYES/README.MD)**<br>They watch the pointer, and they have moods. | <a href="HILLS/README.MD"><img src="HILLS/SHOTS/320X16.PNG" alt="Wallpapers" width="250"></a><br>**[Wallpapers](HILLS/README.MD)**<br>Five scenes and a chooser. |
| <a href="TSHELL/README.MD"><img src="../docs/SHOTS/START160.PNG" alt="Windows XT Start" width="250"></a><br>**[Windows XT Start](TSHELL/README.MD)**<br>The Start button, its menu and the clock. |  |  |

## Tools

| | | |
| --- | --- | --- |
| <a href="TABOUT/README.MD"><img src="TABOUT/SHOTS/320X16.PNG" alt="About This XT" width="250"></a><br>**[About This XT](TABOUT/README.MD)**<br>What is in this computer, how fast it is, and what the screen can do. | <a href="GIFLOAD/README.MD"><img src="GIFLOAD/SHOTS/320X16.PNG" alt="GIF to BMP" width="250"></a><br>**[GIF to BMP](GIFLOAD/README.MD)**<br>See a GIF, save it for Paintbrush, make it the wallpaper. | <a href="EXJOY/README.MD"><img src="EXJOY/SHOTS/320X16.PNG" alt="Joysticks" width="250"></a><br>**[Joysticks](EXJOY/README.MD)**<br>Both sticks and all buttons, live, with calibration. |

## Screen savers

![Matrix, Starfield, Ovals and Cube, moving](../docs/PROMO/SAVERS.GIF)

| | | |
| --- | --- | --- |
| <a href="OVALS/README.MD"><img src="OVALS/SHOTS/RIBBONS.PNG" alt="Ovals" width="250"></a><br>**[Ovals](OVALS/README.MD)**<br>Five scenes made of nothing but ovals. | <a href="MATRIX/README.MD"><img src="MATRIX/SHOTS/320X16.PNG" alt="Matrix" width="250"></a><br>**[Matrix](MATRIX/README.MD)**<br>Green rain. | <a href="STARFLD/README.MD"><img src="STARFLD/SHOTS/320X16.PNG" alt="Starfield" width="250"></a><br>**[Starfield](STARFLD/README.MD)**<br>Off we go. A different sky every time. |
| <a href="CUBE/README.MD"><img src="../docs/SHOTS/CURRENT/CUBE.PNG" alt="Rotating cube" width="250"></a><br>**[Rotating cube](CUBE/README.MD)**<br>Shaded, dithered or just wires. |  |  |

## Try one

Copy a program's `.EXE` to the PC and start it with File, Run in Program Manager. Most are a single file; the READMEs of
Wallpapers, Tandinator, Start and the cube say what else those need. Some keep a small `.INI` in the Windows folder.
There are ready-made [downloads](../docs/DOWNLOADS.MD) too.

## Fast on an 8088

A drawing call costs about 8 ms on a Tandy 1000 EX, and every 100 pixels in 16 colors about 4 more. What the
programs have learned from that:

1. Draw only what changed, and let one thing change at a time.
2. Put a border of background around a moving picture, as wide as its step. The new place then wipes the old one.
3. Put a sprite on a white background and copy it with `SRCAND`. It needs no mask.
4. Join neighbors. One long fill costs less than two short ones.
5. When nothing happens, do nothing. That goes for icons too.

Each README says how its program does it, and [EXLAB](../tools/EXLAB/README.MD) counts the calls, estimates the time and takes
the pictures.

## Build one

```text
python3 -B tools/EXLAB/BUILD.PY examples/MAZE --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR
```

`TOOLS` holds Microsoft C 6 and the Windows 3.0 SDK, which are not in this repository. Some programs keep their source in a
`SOURCE` folder; name that one then.

## Also here

- [COOKIE](COOKIE/README.MD): the first Cookie. The COOKSET download is made from it
- [ACCEPTED](ACCEPTED/README.MD): four earlier builds that were tested on real Windows 3.0
- [TANDYLAB](TANDYLAB/README.MD): the collection of October 2026, as it was
- [WXTSPL](WXTSPL/README.TXT): the Windows XT startup picture and its updater

**Status:** the December 2026 versions were built with Microsoft C 6 and played in all five modes on real Windows 3.0 in an
emulated Tandy: [NATIVE.MD](NATIVE.MD) has the list. They have not run on a real Tandy yet. Tandinator, Start, Ovals and the
cube are unchanged; their READMEs say how they were tested.
