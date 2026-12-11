# Tandy 1000 live-width preview

Windows 3.0 real mode on the Tandy 1000. A single 16-color session can
switch between 320×200 and 160×200. TStart exposes it under
**Settings → Display → Resolution**, with **Panning** and **Panning options**
beside it. The panel checks that the running driver and Windows layout match
before it attempts a change. Turn panning off before changing resolution.

The preview uses a clipped shadow-buffer copy for eligible lines, pixels,
blits and opaque text fills. This reduces repaint work while typing in Notepad.
TStart's bar and dialog controls use the active font's dimensions. Fixed-mode
drivers and the existing installer remain unchanged. The separate
[live panning preview and cross-adapter matrix](../../docs/LIVE-DISPLAY.MD)
do not change this width panel's requirement to turn panning off first.

**Preview status:** The 320↔160 round trip was tested in emulation. A switch to
160 with Notepad open has frozen on real hardware, so keep a spare install
and start at 320 when testing typing speed. The queued switch experiment is
not included here.

## Developer build

Use your own Windows 3.0 DDK and DOS toolchain with `BIN`, `DDK`,
`INCLUDE` and `LIB`, and an installed DOSBox-X. Use a full clone: the builder
extracts the original pre-RLE 8088 renderer staging scripts from history.
No Windows system files or toolchain binaries are included here.

```sh
python3 experiments/LIVEWIDTH/BUILD.PY --tools /path/to/toolchain \
  --dosbox /path/to/dosbox-x --out /path/to/fresh-output
```

This builds `LIVE.DRV`, `WINVIEW.EXE` and `TSUI7.FON`. The optional
`--tandy-cursor` build keeps the original Tandy cursor scale instead of
reproducing TNDTST8's compact cursor settings. TStart builds from
[`examples/TSHELL`](../../examples/TSHELL). The existing `PANCFG.EXE`,
`XTPAN.EXE` and `PANKEY.DLL` in [`tools/PAN/BIN`](../../tools/PAN/BIN)
supply the panning options; they are not new builds.
