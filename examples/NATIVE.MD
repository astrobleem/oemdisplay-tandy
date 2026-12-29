# Tested on real Windows 3.0

On December 28, 2026 the new and reworked examples were played on genuine Windows 3.0 in real mode, in all five Windows XT
screen modes. The computer was an emulated Tandy, not a real one.

![Fly Swat, Maze, Cookie 2, Slosh, GIF to BMP and Joysticks](../docs/QUAL/EX1228/PICK.PNG)

## The setup

| | |
| --- | --- |
| Emulator | DOSBox-X 2024.03.01, `machine=tandy`, 8086 with prefetch, no coprocessor, 60,000 cycles per millisecond |
| Memory | 640 KB, no EMS, XMS or UMB |
| DOS | IBM PC DOS 3.20, started from its own hard disk image |
| Windows | 3.00, real mode, the complete stock installation |
| Drivers | The Windows XT R4 drivers, fonts, keyboard and `WHEEL.DRV`, chosen through Windows Setup |
| Shell | Windows XT Start |

The emulated computer is much faster than a Tandy 1000 EX. **Nothing here says how fast a program runs on a real Tandy**,
what its sound is like, or how a real joystick reads.

## The programs

Every line was done in all five modes, unless it names one. Every program closed cleanly, and Windows then returned to DOS.
No session changed a file other than the programs' own saves and INI files, the converted picture, and the wallpaper line in
`WIN.INI`.

| Program | What was done |
| --- | --- |
| Wonderland Royal Pinball | Start, plunger, flippers with letters, PC arrows and Tandy arrows; score; pause; another window and back |
| Maze | Walking with PC and Tandy arrows, map off and on, the computer's walk through finished levels, pause, a new maze, another window and back; the screen saver, ended by a key |
| Fly Swat | Hits with the mouse, points, combos, all the food gone, a new game; the swatter with PC and Tandy arrows; pause; another window and back; as an icon |
| Cookie 2 | Clicks and Space, buying with keys and mouse, the menus, New, Save and Load, About; as an icon; another window and back; the golden cookie and the frenzy (320x200, 16 colors); the saved games below |
| Slosh | Splash, dive, pebble, push; moving the window with keys, and by dragging (320x200, 16 colors); as an icon; another window and back |
| XTEyes | Looking, winking, crossing, color, nap and waking; its menu and About; as an icon; droopy after one minute and asleep after two (320x200, 16 colors) |
| About This XT | All four pages, the largest free block, the drawing test |
| GIF to BMP | Converting the duck, the full-size view; all five files equal the reference converter's, byte for byte. Paintbrush, a second name when the first is taken, and Wallpaper (320x200, 16 colors) |
| Joysticks | The demo, pause, calibration to the end and canceled, Reset with its question. Without `/demo` it reports "none", which is right: no joystick was emulated |
| Wallpapers | Choosing and using a scene. The picture was there at the next start of Windows |
| Matrix, Starfield | As a demo and as a screen saver, ended by a key and by the mouse; Preview in the shell (320x200, 16 colors) |

Maze's own test also ran as a 16-bit program on this Windows and gave `replay=1764877745`, the same as on a modern computer.

## Cookie's saved games

| On the disk | Open and close | After playing |
| --- | --- | --- |
| Nothing | Writes nothing, asks nothing | Asks once, then makes `COOKIE2.SAV` |
| A game of the first Cookie | Nothing is written. With helpers at work it asks, because cookies were earned | Asks before it makes `COOKIE2.SAV`. `COOKIE.SAV` was the same to the last byte, and the first Cookie loaded it afterwards |
| A game of Cookie 2 | The file stays the same | Saves by itself |
| One or two bytes too many, or counts of 65535 | Says "Damaged" and leaves the file alone | Asks before it replaces `COOKIE2.SAV`; never touches `COOKIE.SAV` |

Leaving Windows with an unsaved game asks the same question: Cancel keeps Windows open, and Yes saves before it closes.

`TESTSAVE.C` adds 469,595 checks, on a modern computer and as a 16-bit program: every count from 0 to 65535 in every place,
every wrong length and every wrong bit. With the old signed comparison it fails 163,840 times.

## The Windows XT package

The packet with the new Pinball, About, Matrix and Starfield was built from R4 with
[EXAPPS](../tools/FONTPACK/EXAPPS.PY). It is **not released**: `WXTEXAPP.ZIP`, 1,259,640 bytes, SHA-256
`e8788638fc15404fb498a89309ddd7e968568d1c1784749d80e8a3db7c3fefb2`. After every step all files on the disk were
compared.

| Step | Result |
| --- | --- |
| `SETUP UPDATE` on stock Windows | The desktop starts. Three existing files changed: `SYSTEM.INI`, `SETUP.INF` and `SOUND.DRV` |
| `SETUP UPDATE` on R4 | Seven programs changed, in `C:\WINXT`, its copy in `FILES` and the shell in `C:\WINDOWS`. Settings and display stayed |
| The same update again | Changed nothing |
| `C:\UNDOXT` after either | All files of the stock disk were back, byte for byte, and Program Manager started |
| `DISPLAY` and `DISPWIN` on PC DOS 3.20, without the desktop | Worked in 320x200 with 16 colors and in black and white |
| All five displays through Windows Setup | Each one started |

Things to know, all the same in R4:

- `SETUP UPDATE` needs DOS 3.3 or later, and the test disk has 3.20. Setup, `STARTXT` and `UNDOXT` therefore ran under the
  emulator's own DOS, which reports 5.0. Windows itself was the genuine one.
- After choosing 320x200 with 16 colors in `DISPLAY` on top of a CGA installation, `STARTXT` stops and asks for `C:\FIXXT`. Run
  it once.
- An update keeps your Start menu. Coming from R4, the entries still say "Pinball" and "About Windows XT".
- In the shell's Screen saver box, Alt+P does not start the preview. Click Preview, or Tab to it and press Space.

## What Wine had not shown

The first round of tests had used Wine. Real Windows showed six things more, now fixed:

- The 2 and 4 color drivers have no gray. The tablecloth in Fly Swat and the lines in Joysticks were invisible.
- Pointers are 32x16 pixels. The fly swatter had lost its handle.
- Message boxes are wider than a 160 pixel screen. No, Cancel and OK were out of sight in Cookie, Slosh, XTEyes and Joysticks.
- Maze's floor had the same gray as the walls of level 5.
- The joystick demo could not always finish its calibration.
- Windows 3.0 rounds a timer of 60 ms up to 110. XTEyes ran at half speed, and so did the reveal in GIF to BMP.

## Not tested

- A real Tandy 1000 EX or HX: speed, sound, the real keyboard and mouse
- A real joystick
- `SETUP FRESH`, which needs the original Windows disks
- The packet's panning driver, HPXY, with these programs

## Evidence

[docs/QUAL/EX1228](../docs/QUAL/EX1228) has a sheet with every picture of every session, the steps, and a record with the
SHA-256 of each program. The pictures in the examples' `SHOTS` folders come from the same sessions.
