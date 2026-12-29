# About This XT

Shows which machine you are on, what its display can do, how much memory is free, and how fast it draws.

![About This XT in 320x200 with 16 colors](SHOTS/320X16.PNG)

## Run

Start `TABOUT.EXE` from Program Manager, or choose **System > About** in the Windows XT shell.

| Key | What it does |
| --- | --- |
| S, D, M, P, or Left and Right | Go to System, Display, Memory or Speed |
| Enter or R on the Speed page | Run the drawing test, or stop it |
| R on the Memory page | Look for the largest free block |
| Escape | Close |

You can also click the tabs and buttons.

## What it knows

- **The machine**, from the BIOS ROM: Tandy 1000 family, IBM PCjr, IBM PC and PC/XT, Amstrad PC, Olivetti PC1, or a
  PC, XT or AT compatible. The Tandy 1000 models share one signature, so EX, HX and SX all say "Tandy 1000
  family". It only reads ROM bytes: no ports, nothing written. [MACHINE.H](MACHINE.H) lists what each name rests on.
- **The processor**, 8088/8086 or an NEC V20, from one harmless instruction that the NEC chip handles differently.
- **The display driver**, by the name Windows Setup wrote into SYSTEM.INI, so it works with every driver.
- **Drawing speed**: text, fills, picture copies and scrolling, about a second each. `TABOUT.INI` keeps the last
  run for each screen mode, and the thin bar shows it, so you can compare two drivers.

## Build

```text
python3 -B tools/EXLAB/BUILD.PY examples/TABOUT --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR
python3 -B examples/TABOUT/TEST.PY
```

The second line checks the machine names against made-up ROM pictures. [EXLAB](../../tools/EXLAB/README.MD)
explains the tools. TESTS.MD and EVIDENCE describe the earlier version.

**Status:** built with Microsoft C 6 and played in all five screen modes on real Windows 3.0 in an emulated Tandy
([what was tested](../NATIVE.MD)). Not yet run on a real Tandy. Machine names are not checked on real
machines.
