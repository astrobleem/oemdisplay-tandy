# Plantronics ColorPlus developer experiments

These are source-only Windows 3.0 real-mode lab drivers. They are not part of
the current ColorPlus package or the Windows XT installer. Use a disposable
guest. Do not replace the release driver with these builds.

| Experiment | Windows desktop and display |
| --- | --- |
| Ordinary mode switching | Native 320×200 in 16 colors to 640×200 in 4 colors and back. The wide scanout projects the image to four colors; Windows keeps all 16 inks in its backing and device bitmaps. |
| Live software panning | Switch between a fixed 320×200 desktop and a 640×400 logical desktop viewed through a 320×200 16-color window. This is software panning, not a 640×400 hardware mode. |

Both experiments were exercised in stock Windows 3.0 real mode using the
86Box Plantronics model. The dedicated lab shell owns the test windows and
display contexts. Its checks include retained drawing, refusal of incompatible
clipping or saved state, rollback, and return to DOS. These experiments do
not qualify arbitrary application contexts, a general TStart switch, or
physical hardware. The current [ColorPlus download](../../docs/SOFTPAN/RELEASE.MD)
is unchanged.

## Build in a disposable workspace

From the repository root, with your own DOSBox-X and Windows 3.0 development
tools arranged under `BIN`, `DDK`, `INCLUDE` and `LIB`, use a fresh output
folder and an existing shared emulator lock:

```sh
python3 experiments/COLORPLUS/win-mode/BUILD.PY --repo . \
  --tools /path/to/toolchain --dosbox /path/to/dosbox-x \
  --lease /path/to/emulator.lock --out /path/to/new-colorplus-mode
```

Use `win-txn/BUILD.PY` instead of `win-mode/BUILD.PY` for a separate panning
build. The same-named output files from the two builds are not interchangeable.
The runners take an explicit 86Box installation, user-supplied ROMs, stock
Windows files and disposable seed image; `--help` lists their arguments.
The ordinary live runner requires two cold checks with the exact built files
before it enables the controlled switch.
