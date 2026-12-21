> Historical / development guide. For the current download and installation,
> see [current downloads](../../docs/DOWNLOADS.MD). For the newer emulator
> work, see [live display previews](../../docs/LIVE-DISPLAY.MD).
> The commands below describe the earlier package or source checkpoint.

# Tandy 1000 EX/HX Windows 3.0 display driver

Target: **8086/8088 instructions, Windows 3.0 real mode, 320x200 pixels,
16 colors, normal 640KB shared conventional/video memory**.

The correction builds as `TANDY88.DRV`. The original V1 source and frozen
binary are preserved for comparison in [V1NOTES.md](V1NOTES.md); its old
386/emulator workaround does not meet this target. Use the build and run
commands below for the correction. The legacy `src/tandy16` build is unchanged.

## Current correctness checkpoint

Candidate05: 51,296 bytes

SHA256: `ac1aadce894058ab6dbdeab2d2a3fd8673a8b4e78d8798198d295f61f32dafee`

Candidate05 fixes the candidate04 Paintbrush BMP save/reopen defect. Native
Paintbrush saved and reopened a 200x120 sixteen-color test image plus newly
entered cyan lettering; all 24,000 reopened canvas pixels match the saved BMP.
The earlier candidate04 screenshot remains a record of drawing, not proof
that its saving worked. See [DIB88.MD](DIB88.MD) and [ROUND.MD](ROUND.MD).

Verified in DOSBox-X 2026.08.31 SDL2, September 28 nightly, with the accepted
`8086_prefetch` CPU setting and normal 640KB Tandy memory:

- Windows 3.00 real-mode desktop, Paintbrush menus/text/save/reopen,
  Program Manager restore/maximize, clean Windows exit and relaunch
- Live Windows `GetSystemMetrics` and `GetDeviceCaps`: 320x200,
  BITSPIXEL=1, PLANES=4, NUMCOLORS=16; active BIOS mode 09h
- Native unscaled Paintbrush capture: exactly 320x200 pixels and all 16 Tandy
  RGBI colors; logical resolution is measured independently of host scaling
- Real8086 CPU semantics, including negative checks for later-CPU opcodes
- Strict 8086 assembly, complete linked-object accounting, generated-code
  review, and emitted-instruction audit
- 128 register/stack/FLAGS preservation cases and4,096 generated rotations
- 24 video-memory reservation checks on each of 8086 and8086_prefetch
- BI_RGB 1/4/8/24 bitmap conversion, odd-width partial-band roundtrips,
  56 direct-screen clipping/banding/rejection cases and no measured heap leak
- Full framebuffer comparison: all 64,000 coordinates, 32,000 visible bytes,
 768 unchanged padding bytes, all colors and packed-byte values

Candidate04 also passed mouse strokes with palette changes, window drag/resize,
Notepad editing, and all four cursor corners; these are retained historical
checks. Candidate05 repeated the live color/border/bank and 12-case SRCCOPY
probes, each matching all 64,000 pixels against an independent reference. See [STATUS88.TXT](STATUS88.TXT)
for exact limits and which checks were repeated on candidate05. Physical Tandy hardware and an explicit double-click case
have not been tested. This emulator is not a cycle-exact 8088 model.

## Build and reproduce tests

The automated harnesses were validated on Linux. Requirements: Python 3,
DOSBox-X, and this repository's existing BIN/LIB/DDK
inputs. Windows installation media is not needed for these builds/tests.
Each output path below must be new.

    python3 src/tandysw/BUILD88.PY --dosbox /path/to/dosbox-x --out /new/build
    python3 src/tandysw/TEST86.PY --dosbox /path/to/dosbox-x --out /new/cpu-tests
    python3 src/tandysw/RESERVE.PY --dosbox /path/to/dosbox-x --out /new/memory-tests --cpu 8086_prefetch
    python3 src/tandysw/TESTFB.PY --dosbox /path/to/dosbox-x --out /new/frame-tests

The build produces `TANDY88.DRV`, full MASM listings, logs, staged source and
`RESULT.json`. Runtime acceptance is separate from a successful build. The
memory tests also produce `RESERVE.COM` for installation. No tracked DDK files
are rewritten. Sources and batches retain DOS CRLF line endings.

DIB inputs are uncompressed BI_RGB; RLE is unsupported. See [DIB88.MD](DIB88.MD)
for screen-header, dimension and band limits.

Details: [AUDIT86.TXT](AUDIT86.TXT) explains every incompatible inherited
instruction, raw runtime-generated code, stack bounds and linked-library
closure. [RESERVE.MD](RESERVE.MD) describes the DOS memory reservation and its
supported layout/failure cases.

## Historical candidate05 installation record

Use Windows 3.0 Setup to install the driver and fonts. Do not manually edit
SYSTEM.INI for a normal installation. Work on a backed-up or disposable guest.

Extract DISK1 from the historical TANDY88.ZIP.
It already includes the exact candidate05 driver, RESERVE, DOS installer/launcher,
and all six Windows 3.0 Setup dependencies. End users do not need Python or a
separate media-staging step.

For an existing stock-CGA Windows 3.0 installation at C:\WINDOWS:

1. Mount/copy the completed disk, switch to it, and run `INSTALL`
2. Run `C:\TANDY88\TANDY88 SETUP` from DOS
3. Select Display, Other, and supply the completed disk path when prompted
4. Select Tandy EX/HX 320x200 16 colors (8088 c05), then complete Setup
5. Always launch using `C:\TANDY88\TANDY88`, which reserves memory before WIN /R

Setup copies the driver/fonts/grabber/logo and updates SYSTEM.INI itself.
The helper lives outside Windows. Python is only needed for optional developer
rebuilds described in BUILDING.MD. See [the full instructions](../../README.TXT),
[packaging details](../../BUILDING.MD) and [OEM acceptance](../../docs/OEMDISK.MD).
Keep the stock Microsoft mouse driver; emulator tests use COM1 serialmouse.

`RUN88.PY` remains the developer validator/launcher for previously prepared
checkpoint guests. It checks exact binary hashes, fonts, INI and CPU settings;
use the OEM disk path above for installation.

`RESERVE.COM` is 1,512 bytes, SHA256:
`644290e234cab9a6ac3799fa32959bb493d82d566501a8925720bb5a28c6afa8`

The helper supports the tested 640KB physical Tandy layout: BIOS reports 624KB;
mode 09h uses physical 98000h-9FFFFh. DOS retains the exposed 16KB overlap with its
MCB at 97FFh, below video RAM. It leaves the BIOS size word unchanged, survives
Windows exit, and is idempotent until reboot. Unexpected/occupied memory fails
closed. This is not validation of every Tandy memory expansion or genuine
MS-DOS release.

## Exact emulator scope

The launcher uses:

    [dosbox]
    machine=tandy
    memsize=0
    memsizekb=640
    allow more than 640kb base memory=false
    [cpu]
    core=normal
    cputype=8086_prefetch
    cycles=fixed 20000
    fpu=false
    [dos]
    xms=false
    ems=false
    umb=false
    [serial]
    serial1=serialmouse
    [render]
    scaler=none
    doublescan=false
    aspect=false

**Do not use `cputype=8088`** in this DOSBox-X build: it is rejected and falls
back to auto. `8086_prefetch` is the accepted 8086 ISA core with the four-byte
8088 prefetch queue. The configuration name alone is not the evidence: CPU
semantic probes were run under this setting with a 386 comparison control.
The clock setting above is an emulator speed, not a claim of hardware timing.

Native captures exclude host-window scaling/decorations. Program Manager and
some application dialogs were designed for larger displays, so clipping or
scrollbars at 320x200 are possible. A Capture menu can deactivate the current
window and change its title-bar color.

## Performance

This correctness checkpoint still flushes the full shadow framebuffer after
many drawing calls. Each flush converts 8,000 planar groups / 64,000 pixels /
32,000 video bytes. At the test setting `cycles=fixed 20000`, 16 isolated full
conversions took 13 BIOS ticks, about 0.714 seconds total or 44.6 ms per flush.
The batch timer granularity is 54.9 ms. This excludes Windows, GDI and cursor
painting and is emulator throughput only. Large redraws remain slow.

Keep this frozen correctness baseline when testing future dirty-region or
query/no-flush optimizations, and rerun affected Windows interaction tests.

Cleanup note: the legacy src/tandy16 implementation and tanvidasm
provenance cited by this historical record are preserved at
[the exact DEV snapshot](https://github.com/astrobleem/oemdisplay-tandy/tree/96ce6971a1757f3c77094322ed82741791c79646/). Current source and
accepted binary identities remain unchanged.


## Fixed 320×200 converter preview

`PERF320.PY` is a separate opt-in build over the shipped fixed-profile
source. It shares one 32-byte table among the four fixed-mode flush paths.
It does not change the Windows drawing order, cursor, text bounds, resources,
panning, or any released package. Use an existing shared emulator lease,
an explicit pinned external build view, and fresh output directories:

```text
python -B src/tandysw/BUILDCALC.PY --repo DISPLAY-VIEW --dosbox DOSBOX-X --out FIXED-REFERENCE
python -B src/tandysw/PERF320.PY --repo DISPLAY-VIEW --dosbox DOSBOX-X --lease SHARED-LEASE --out FIXED-PREVIEW
python -B src/tandysw/PERFCHK.PY FIXED-REFERENCE FIXED-PREVIEW
```

Run those builds serially in a coordinated emulator slot. The last command
requires Unicorn and executes the linked conversion instructions without a
Windows guest. The reference rebuild matched shipped `TANDY88.DRV` exactly.
Across 5,376 groups the packed bytes matched both that driver and an
independent pixel reference. The inner path executed 53 instructions rather
than 104 per group. On this build, the driver file shrank from 58,880 to
58,208 bytes; summed NE segment minima shrank from 73,912 to 73,252 bytes.
Neither instruction counts nor segment minima measure responsiveness under
Windows, video wait states, or remaining DOS memory.

The proposed text-width shortcut was not taken: its accumulated font
width can overflow before the bounds check. The cursor rewrite and
unblanked HPXY strip presentation were not taken either. The submitted
HPXY build used 131,913 bytes of NE segment allocation against a 127,531-byte
ceiling and did not contain the shipped Output/text hotfix. That hotfixed
driver allocates 127,305 bytes. Keep it unchanged until a source-matched
candidate fits and is checked for tearing and pointer trails on an EX/HX.
