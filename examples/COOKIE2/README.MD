# Cookie 2

Click the cookie. Buy helpers. Buy factories. Click some more.

![Cookie in 320x200 with 16 colors, with a golden cookie](SHOTS/320X16.PNG)

## Run

Run `COOKIE2.EXE` from anywhere. Your game is saved as `COOKIE2.SAV` beside the program and loads by itself next time.

| Do this | And |
| --- | --- |
| Click the cookie, or press Space | One more cookie, or many with rolling pins |
| Press 1 to 5, or click the shop | Buy something. A lit price means you can afford it |
| Click the golden cookie, or press G | A tenth of your cookies on top, or 20 seconds of frenzy: clicks count seven times |
| Press Escape | Leave. The first time it asks if you want to save, later it saves by itself |

A golden cookie comes by every minute or two and stays eight seconds. The bakery stops while another window is in
use.

## Your saved games

- **The first Cookie's game comes along.** Without a `COOKIE2.SAV`, Cookie 2 reads the `COOKIE.SAV` of the
  [first Cookie](../COOKIE/README.MD) in the same folder. It asks before it keeps that game in `COOKIE2.SAV`.
- **You can always go back.** Cookie 2 never writes to `COOKIE.SAV`. Both programs can sit in one folder.
- **Looking changes nothing.** Open it, close it, and no file is written or changed.
- **Damaged files are left alone.** The length, the checksum and every number must be right, to the last byte. Otherwise the
  file is not loaded, and it is replaced only if you say so.

## What is clever

- **A click is cheap.** Only the bottom rows of the cookie and the digits that changed are drawn: about 25 times fewer
  pixels than before, by our count. A second in which nothing changes draws nothing.
- **It paints once.** The window opens at its final size and every area is filled a single time.
- **One sheet for the screens with few colors.** The 2 and 4 color screens share black and white sheets, and
  Windows colors them as it copies.
- **Counts are checked before they are numbers.** On a 16-bit computer a count of 65535 turns into -1 and slips under any
  limit. [SAVE.H](SAVE.H) compares the bytes first; [TESTSAVE.C](TESTSAVE.C) tries every count there is.
- **Questions fit the screen.** Windows makes its message boxes wider than a 160 pixel screen, so No and Cancel are out of
  sight. [BOX.H](BOX.H) measures its text and buttons.

## Build

```text
python3 -B tools/EXLAB/BUILD.PY examples/COOKIE2 --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR
python3 -B tools/EXLAB/MKBMP.PY PICS4.ART PICS4.BMP
python3 -B tools/EXLAB/MKBMP.PY PICS1.ART OTHER.BMP --mono PICS1.BMP
gcc -x c -std=c89 -o testsave examples/COOKIE2/TESTSAVE.C && ./testsave
```

The second and third turn the drawings into the picture sheets, and `PICS.H` says where each picture is. The last checks
the saved games; Microsoft C 6 builds the same file as a 16-bit DOS program.
[EXLAB](../../tools/EXLAB/README.MD) explains the tools.

**Status:** built with Microsoft C 6 and played in all five screen modes on real Windows 3.0 in an emulated Tandy
([what was tested](../NATIVE.MD)). Not yet run on a real Tandy.
