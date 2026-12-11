# IBM CGA live switching and panning previews

These are **source previews**, separate from the released fixed CGA and panning
packages. Both change a running Windows 3.0 real-mode session in a controlled
single-task test. Neither exposes a general Start-menu switch, and neither
has been qualified on physical hardware. Do not copy these drivers over a
working Windows installation.

- **Ordinary CGA width** ([source](mono)): BIOS 06h **640×200, two inks** to BIOS
  04h **320×200 with the driver using only two inks**, then back. The native
  320×200 CGA mode is four-color capable; this preview is deliberately not
  a four-color driver. The test keeps its editor open and checks held and
  fresh screen clipping, native cursor save/restore, and return to DOS.
- **RGBI text-raster panning** ([source](rgbi)): 160×100 physical RGBI colors
  in both states; the fixed 160×100 desktop and the 320×200 logical desktop
  are different. The raster itself does not change to 320×200. See the
  [CGA driver guide](../../docs/CGA.MD) for supported downloads and controls.

## Build in a disposable workspace

Use this repository's source, DOSBox-X, and your own Microsoft C 6.0,
MASM 5.1, resource tools and Windows 3.0 DDK. The period tool directory must
have `BIN`, `LIB`, `INCLUDE`, and `DDK`. Both build entry points use a
writable lock file and a new output directory. They do not ship a Windows
guest or modify the project’s downloads.

```sh
touch /path/to/period-build.lock
python experiments/CGALIVE/mono/BUILD.PY --repo . --tools /path/to/tools --dosbox /path/to/dosbox-x --lease /path/to/period-build.lock --out /path/to/new-mono-build
python experiments/CGALIVE/rgbi/BUILD.PY --keys --repo . --tools /path/to/tools --dosbox /path/to/dosbox-x --lease /path/to/period-build.lock --out /path/to/new-rgbi-build
```

Each produces `CGVIEW.DRV` and a private-shell test program named
`witness/CGCHECK.EXE`. The checks are pinned to the observed USER/GDI
layouts and refuse unknown layouts rather than attempting a live change.
