# Olivetti PC1 B000 developer experiments

Windows 3.0 real mode, in a disposable emulator guest with a PC1-specific
B000 video aperture. This is **not** the standalone Yamaha B800 profile.
Stock 86Box's Yamaha machine is not a substitute for the separate test
model. `MODEL.PY` provides only the private B000 mirrored-aperture
adaptation for an owner-supplied matching 86Box source; it is not an
Olivetti BIOS or machine model. Physical PC1 is untested. The emulated
qualification does not authorize an unrestricted live menu or change a
normal Windows XT installer.

| Build | Scope |
| --- | --- |
| ordinary | Native 160×200 in 16 colors and 320×200 in 4 colors. A separately controlled lab panel switched both ways with the same Notepad document open. The ordinary renderer is the default; an optional matching `WINVIEW.EXE` developer preview can be built with `--with-panel`. Do not pair it with pan-cold or pan-owned. |
| pan-cold | Fixed 160×200 or 320×240 logical at startup, both viewed through the native 160×200 16-color viewport. |
| pan-owned | Controlled live round trip between those fixed and panning profiles. The separate Win16 shell must own all participating windows and display contexts. The proof covered retained drawing, clipping, pan origins, cursor and rollback. The owned witness retains its sole Win16 window and cursor through the 320x240 -> 160x200 -> 320x240 round trip and forced rollback; it refuses unrelated windows, incompatible geometry, custom cursor clipping and saved/application-clipped DCs. This is software panning, not a physical 320x240 mode. |

## Build

From a full checkout, with your own DOSBox-X and period Windows 3.0
development tools, run the following in a fresh output location:

```sh
python3 experiments/PC1B000/BUILD.PY --profile pan-owned \
  --tools /path/to/toolchain --dosbox /path/to/dosbox-x \
  --lease /path/to/emulator.lock --out /path/to/new-pc1
```

Use `--profile ordinary --with-panel` only to reproduce the separate
160x200/16 and 320x200/4 preview and its matching controller. The
`pan-cold` and `pan-owned` targets never emit or accept that panel.

The owned shell is built separately with `pan/BUILDW.PY --transaction`.
Use `pan/BUILDW.PY --help` and `pan/RUNW.PY --help` for their explicit inputs.
The runner needs a compatible B000 emulator build, user-supplied ROMs,
stock Windows files and a disposable DOS image. Do not test these
developer-only binaries on a normal installation.
