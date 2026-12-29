# Cookie

Click the cookie. Buy helpers. Buy factories. Click some more.

![Cookie in 320x200 with 16 colors, with a golden cookie](SHOTS/320X16.PNG)

## Run

Run `COOKIE.EXE` from anywhere. Your game is saved as `COOKIE.SAV` beside the program and loads by itself next time.

| Do this | And |
| --- | --- |
| Click the cookie, or press Space | One more cookie, or many with rolling pins |
| Press 1 to 5, or click the shop | Buy something. A lit price means you can afford it |
| Click the golden cookie, or press G | A tenth of your cookies on top, or 20 seconds of frenzy: clicks count seven times |
| Press Escape | Save and leave. The first time it asks |

A golden cookie comes by every minute or two and stays eight seconds. The bakery stops while another window is in
use. Games saved by the first version still load.

## What is clever

- **A click is cheap.** Only the bottom rows of the cookie and the digits that changed are drawn: about 25 times fewer
  pixels than before, by our count. A second in which nothing changes draws nothing.
- **It paints once.** The window opens at its final size and every area is filled a single time.
- **One sheet for the screens with few colors.** The 2 and 4 color screens share black and white sheets, and
  Windows colors them as it copies.
- **Saves are checked.** A damaged file is recognized, left alone, and replaced only if you say so.

## Build

```text
python3 -B tools/EXLAB/BUILD.PY examples/COOKIE --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR
python3 -B tools/EXLAB/MKBMP.PY PICS4.ART PICS4.BMP
python3 -B tools/EXLAB/MKBMP.PY PICS1.ART OTHER.BMP --mono PICS1.BMP
```

The last two turn the drawings into the picture sheets, and `PICS.H` says where each picture is.
[EXLAB](../../tools/EXLAB/README.MD) explains the tools.

TESTS.MD, EVIDENCE and INSTALL.TXT belong to the first version. It is still in
[TANDYLAB](../TANDYLAB/README.MD) and in the COOKSET download. COOKSET's packer, `tools/APPSET/PACK.PY`, checks
the program's hash and refuses this newer one. To build COOKSET again, first put TANDYLAB's `COOKIE.EXE` in this folder.

**Status:** built with Microsoft C 6 and exercised in all five screen modes under Wine. Not yet run on real
Windows 3.0 or a real Tandy.
