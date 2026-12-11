# Amstrad PC1512 live display preview

Opt-in source for the built-in Amstrad PC1512 display, Windows 3.0 **real mode**, and original PC1512-compatible firmware. This does not replace the fixed driver or its installer. The PC1640 and ordinary CGA adapters are not targets.

| Control | What changes |
| --- | --- |
| **Start > Settings > Display > Resolution**, then click the switch button or press **F5** | Changes the Windows desktop between **640 x 200, 16 colors** and **320 x 200, 4 displayed colors**. The driver retains 16 logical inks in its backing bitmaps at either size. |
| **Start > Settings > Display > Panning** from 640-wide mode | Keeps the **640 x 200** Windows desktop and shows it through a **320 x 200, four-color** viewport. Panning Options switches between the left and right views. The driver also supports intermediate positions in eight-pixel increments. Turn Panning off before changing desktop resolution. |

The width round trip and the panning driver controls were exercised in an 8086/8 MHz PC1512 guest in 86Box, with the same Notepad and off-screen bitmap retained. This is not a physical-machine, PC1640, or standard-mode qualification.

## Stage from a checkout

With the original build dependencies described in [BUILDING.MD](../../../BUILDING.MD), prepare stock BUILD88 source trees for **640x200x4**, **320x200x4**, and **320x200x16**. Pass their actual `renderer/` paths, not their build reports or binaries:

```sh
python3 -B experiments/LIVEWIDTH/pc1512/STAGE.PY \
  --high work/B640/renderer --low work/B3204/renderer \
  --colors work/B32016/renderer --out work/P15LIVE
```

The output is a disposable renderer overlay, panel, shell and separate launcher source. Assemble the staged renderer with the existing BUILD88 sequence (BLDCOR, BLDCUR, then the unchanged matching 640-wide resource stage); run the same instruction and REP-copy audits and attach those resources to `P15LIVE.DRV`. Build the staged resolution panel and TStart with their period `BUILD.BAT` scripts. The existing install and binaries remain unchanged.

To exercise the preview, use a separate backed-up test installation with the PC1512 display profile, the matching experimental `P15LIVE.DRV`, `WINVIEW.EXE` and TStart shell. Use the separate DOS launcher built from `P15TEXT.ASM` and `P15BOOT.BAT` (do not overwrite `WIN.COM`). Switching refuses unsupported driver and Windows layout combinations; if it refuses, leave the installed driver alone. No ROMs, Windows media, or compiled distribution are included here.
