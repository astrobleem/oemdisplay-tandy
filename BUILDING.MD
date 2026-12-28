The preserved HPXY DIB and unified-panning baseline uses `tools/HPDIB/PUBLISH.PY` for accepted-byte
packaging and the normal `tools/CURRENT` catalog checks. See
[PAN developer workflow](tools/PAN/README.MD) and [user controls](docs/PANNING.MD).
The preceding RCPUB producer remains the immutable baseline for older acceptance.

# Building and verifying Windows XT

This is developer guidance. Consumers use [WXTEXRC.ZIP and native DOS Setup](docs/DESKTOP.MD),
or [ordinary Windows Setup with its expanded driver folder](docs/DRIVERS.MD).
The ZIP root is `SETUP.EXE`, `README.TXT` and one `WINXT` folder of real files.
No Python or individual font/grabber/logo gathering is part of installation.
Installed DOS/Windows or original Windows OS media remain required.

## Verify the preserved font-inclusive baseline

The preserved baseline for the current EX/HX packet is `WXTF1107.ZIP`, which
was published before `WXTEXRC.ZIP`. Its accepted archive is
`tools/FONTPACK/BIN/WINXT.ZIP`; installer sources and the staging recipe are
in `tools/FONTPACK`. The prior five-driver, four-saver archive below remains
an immutable input, rather than being repinned for this update.

```text
python -B tools/XTFONTS/COMTEST.PY
python -B tools/PROPFONT/TEST.PY
python -B tools/FONTPACK/TESTSRC.PY
python -B tools/FONTPACK/TESTPKG.PY
python -B tools/FONTPACK/BUILD.PY --watcom C:\WATCOM --out FRESH-NATIVE-DIRECTORY
```

The native build runs on Windows with explicit Open Watcom. It verifies the
unchanged CPSET identity and two independent FIXXT/SETUP builds. SETUP uses
large model with read-only string literals in code segments (`-ml -zc`) so
its extended file inventory fits the 64 KB data group. This is a compiler
layout change; the target remains normal 640 KB without EMS/XMS or UMBs.
The `savpack.yml` workflow verifies both archives, the font sources and their
payload bindings; it does not compile DOS binaries or run Windows GUI tests.

## Build the current complete EX/HX packet

`tools/FONTPACK/EXNEXT.PY` stages from the accepted `WXTF1107.ZIP` above. Supply
all five qualified fixed-mode drivers from `BUILDCALC.PY` and the default HPXY
from `BUILDRV.PY`. Open Watcom **1.9** is the version that reproduces the shipped
`FIXXT.EXE` and `SETUP.EXE` byte for byte. A current Open Watcom 2.0 build does
not. The recipe checks all six binaries before staging, keeps the existing
apps, the other fonts, savers and launchers, and writes one full
`WXTEXRC.ZIP` with the corrected default fixed-320 System face.
The original stock `CGA.GR2` is not included; Setup reads it from the user's
Windows installation or original Windows 3.0 media.

1. Run `python -B tools/FONTPACK/EXNEXT.PY stage --drivers QUALIFIED-DRIVERS --out EX-PACKET`.
2. In `EX-PACKET/native`, build `FIXXT.EXE` with Open Watcom for 8086 DOS, using
   `-zq -bt=dos -0 -os -ms -k8192 -fe=FIXXT.EXE FIXXT.C`.
3. Back in the repository, run `python -B tools/FONTPACK/EXNEXT.PY bind --out EX-PACKET`.
4. In `EX-PACKET/native`, build `SETUP.EXE` with
   `-zq -bt=dos -0 -os -ml -zc -fe=SETUP.EXE SETUP.C`.
5. Back in the repository, run `python -B tools/FONTPACK/EXNEXT.PY pack --out EX-PACKET`.

To check the published drivers and installer against this source in one step,
use [REPRO.PY](tools/REPRO/README.MD). It rebuilds all six display drivers,
`FIXXT.EXE`, `SETUP.EXE` and the ZIP, then compares every byte:

```text
python3 -B tools/REPRO/REPRO.PY --deps DEPS --watcom OW19 --lock SHARED-LEASE --compare WXTEXRC.ZIP --out FRESH-DIR
```

It runs on Linux with DOSBox-X and takes about five minutes. The sources in
`tools/FONTPACK/NATIVE` keep the older WXTF1107 pins, and EXNEXT replaces them in
its staged copy, so build the installer from the staged folder only. A match shows where
the files came from. It says nothing about how they behave on a real machine.

## Build the next EX/HX candidate (automatic undo)

`tools/FONTPACK/EXR4.PY` runs the EXNEXT staging, then applies its own changes to
that private copy: `C:\UNDOXT`, a free-space check, safer handling of long INI
lines and clearer launcher messages. It uses the same six drivers and leaves
EXNEXT able to reproduce the preceding packet. The steps mirror the ones above:

1. `python -B tools/FONTPACK/EXR4.PY stage --drivers QUALIFIED-DRIVERS --out R4`
2. In `R4/native`, build `FIXXT.EXE` with the same command as step 2 above.
3. `python -B tools/FONTPACK/EXR4.PY bind --out R4`
4. In `R4/native`, build `SETUP.EXE` with the same command as step 4 above.
5. `python -B tools/FONTPACK/EXR4.PY pack --out R4` writes `WXTEXR4.ZIP`.

Then run the DOS programs themselves on stand-in Windows files:

```text
python3 -B tools/FONTPACK/R4DOS.PY --packet R4 --watcom OW19 --lock EMU.LOCK --out FRESH-DIR
```

Its 13 cases cover install, undo, interrupted and damaged saves, a full disk, a
wrong folder, long INI lines and launcher errors. They do not run Windows. This packet is a candidate until
it has passed a real Windows 3.0 update and undo.

The pack step checks the M/W advances of every shipped System strike and
rejects any embedded copy of the obsolete wide font. Recheck an existing
archive with `python -B tools/FONTPACK/EXNEXT.PY audit --out EX-PACKET`.

These commands do not build, replace or publish the original Windows or DOS
binaries, and the accepted `WXTF1107.ZIP` is unchanged.

## Verify the combined five-driver, four-saver pack

The preceding dated download is `WXT61107.ZIP`. Its exact accepted archive is
`tools/SAVPACK/BIN/WINXT.ZIP`; native installer source is under
`tools/SAVPACK/NATIVE`, with staging recipes in `tools/SAVPACK`.

```text
python -B tools/SAVPACK/TESTPKG.PY
python -B tools/SAVPACK/BUILD.PY --watcom C:\WATCOM --out FRESH-NATIVE-DIRECTORY
python -B examples/TSHELL/TESTS/RUNHOST.PY
python -B src/tandysw/TSTLIVE.PY --repo EXTERNAL_VIEW
python -B src/tandysw/TSTBLDCAL.PY --repo EXTERNAL_VIEW
```

The `savpack.yml` workflow checks the exact archive, its payload pins and
shipped input-DLL contract, plus shell and Ovals host source checks.
It does not compile DOS/Windows code or rerun native emulator tests.
The native build command runs on Windows with an explicit Open Watcom path
and a fresh output directory.
`EXTERNAL_VIEW` is the explicit DDK/toolchain view described below, not a
consumer input. `BUILDCALC.PY` builds the five optimized fixed modes while
leaving historical `BUILD88.PY` unchanged. Its normal 320x200x16 build includes
the [fixed-mode performance changes](src/tandysw/README.md#fixed-32020016-driver-performance).
For the current HPXY source build, see [BUILDRV.PY](tools/HPDIB/README.MD#build-the-performance-updated-hpxy-driver).
The quartet is Cube, Starfield, Matrix and Ovals; the installer still defaults
to its qualified fixed320, and the accepted HPXY packet bytes are preserved.

The earlier `WINXT.ZIP`, core records and catalog records remain available
unchanged. The following historical producers reproduce those records, not
the dated combined archive. No historical acceptance pin has been relaxed.

## Reproduce the preserved core catalog

Host packaging uses Python and accepted, already qualified binaries. It does
not launch an emulator or compile native source. Run from this checkout:

```text
python -B tools/HPDIB/PUBLISH.PY --out NEW-CORE --commit CORE_SOURCE_SHA
python -B tools/HPDIB/PUBLISH.PY --verify NEW-CORE --commit CORE_SOURCE_SHA
python -B tools/CURRENT/CHECK.PY --core NEW-CORE --sound SOUND-PACKETS --report catalog-check.json
python -B tools/CURRENT/BUNDLE.PY --core NEW-CORE --sound SOUND-PACKETS --commit CATALOG_SOURCE_SHA --out NEW-CATALOG
```

Replace `CORE_SOURCE_SHA` with `core_source_commit` in
`tools/CURRENT/PRODUCTS.JSN`; use the full reviewed checkout commit for
`CATALOG_SOURCE_SHA`. Reproduction must preserve all four published core
identities, including metadata, rather than restamping them with a newer commit.
Use fresh output directories. `--verify` checks the already built directory.

`SOUND-PACKETS` holds the exact ZIPs named by the `sound` entries in
`PRODUCTS.JSN`. Their immutable tracked-source URLs and identities are there;
[current.yml](.github/workflows/current.yml) shows the explicit retrieval and
verification. The curator reads these local files; it does not fetch them.
Original source-build inputs live under `tools/CURRENT/INPUTS` and are emitted
as developer-only `BUILDIN.ZIP`. See [catalog guidance](tools/CURRENT/README.MD).

The core producer emits `WINXT.ZIP`, `WINXTSRC.ZIP`, `WINXT.JSN`, `WINXT.SHA`.
The catalog adds current hardware/app ZIPs and `CURRENT.JSN`/`CURRENT.SHA`.
The CLI in `tools/XR1PACK/PUBLISH.PY` forwards to the core producer; its older
Python helper functions retain historical publisher tests. The standalone
`tools/XRSYNC/PUBLISH.PY` is a retained installation-kit reproducer, not a
second current consumer download.

## Host checks and CI

The DIB producer checks both complete native raster matrices, FRESH/UPDATE
preparation and both installed Windows routes before producing artifacts.
`tools/HPDIB/TESTGATE.PY`, `TESTPUB.PY`, `TESTPREP.PY`, `TESTSET.PY` and
`TESTHIST.PY` run in the package workflow. The first three need arguments.
From the repository root, run the lines below, which are the ones used in
`.github/workflows/xr1pack.yml`. The first line extracts the fixture that the
other three read.

```
python3 -c "import zipfile; zipfile.ZipFile('docs/QUAL/HPDIB/MATRIX.ZIP').extractall('hpdib-matrix')"
python3 tools/HPDIB/TESTGATE.PY --fixture hpdib-matrix/baseline
python3 tools/HPDIB/TESTPUB.PY --lease hpdib-matrix/candidate/LEASE.JSN
python3 tools/HPDIB/TESTPREP.PY --driver tools/HPDIB/BIN/HPXY.DRV --build docs/QUAL/HPDIB/BUILD2.JSN
```

Ordinary Setup used its documented
DISPLAY helper replacement; Setup itself is not claimed to have copied HPXY.


Run every host-only check, including the documentation links, with one command:

```text
python3 -B tools/HOSTCHK/RUNALL.PY
```

It takes about three minutes, needs no emulator and leaves the checkout clean.
[HOSTCHK](tools/HOSTCHK/README.MD) explains its results, and
[hostchk.yml](.github/workflows/hostchk.yml) runs it on every pull request.

Or choose the checks matching your changes:

| Area | Commands or workflow |
| --- | --- |
| Native core package and preparation boundaries | `python -B tools/DOSINST/TESTPUB.PY`, `python -B tools/XR1PACK/TESTPREP.PY`, `python -B tools/XR1PACK/TESTPUB.PY`; [.github/workflows/xr1pack.yml](.github/workflows/xr1pack.yml) |
| Native CRC implementation | `python -B tools/DOSINST/TESTCRC.PY` compiles a host C check; it uses the mandatory managed GCC launcher on Windows. |
| Tandy grabber installer transaction | `python -B tools/DOSINST/TESTGRAB.PY` (Windows host only); native clipboard and normal-package qualification remain separate. |
| Current HPXY acceptance bindings | `python -B tools/DOSINST/TESTHPXY.PY`; on Windows, `TESTDISP.PY` in the same directory exercises the actual C transaction through the managed GCC launcher. |
| Current catalog and pinned public products | `tools/CURRENT/CHECK.PY` and `BUNDLE.PY` above, after fetching commit `cba234b88b0d120ca7b31bfefbc1b4de3f9fc822` with `git -c protocol.version=2 fetch --no-tags --depth=1 origin cba234b88b0d120ca7b31bfefbc1b4de3f9fc822` as [.github/workflows/current.yml](.github/workflows/current.yml) does |
| External legacy input adapter | `python -B tools/BUILDDEPS/TESTDEPS.PY` |
| Fixed-profile disk | `python -B tools/FLASHDISK/TESTWAVE.PY`, `TESTFAT.PY`, `TESTPKG.PY`; [.github/workflows/release.yml](.github/workflows/release.yml) |
| PC1512/ColorPlus packets | `python -B tools/DRVSET/VERIFY.PY`, after fetching commit `cba234b88b0d120ca7b31bfefbc1b4de3f9fc822` as in the row above; [.github/workflows/driver-packets.yml](.github/workflows/driver-packets.yml) |

For the fixed-disk row, all three scripts are in `tools/FLASHDISK`. Keep
`FAT12_DOSBOX` unset for host-only TESTFAT; enabling its emulator cases requires
the normal coordinated slot. Test success does not imply fresh native execution
or physical-machine acceptance. Preserve the recorded scope of every receipt.

Actions run host checks and assemble pinned artifacts. The historical release
writers in `release.yml`, `winr1.yml` and `softpan.yml` are retired; these workflows
must not be described as creating current GitHub releases automatically.

## Native source builds

The [CGA display source](docs/CGA.MD) adds staging, native builders and
font/control checks under `src/cga/`. With the verified existing display view:

```text
python -B src/cga/TESTCGA.PY --repo DISPLAY-VIEW --out NEW-CGA-HOST
```

For a scheduled native build, create a commit-pinned `--profile cga` source view and follow
[its builder guide](src/cga/README.MD). The CGA access client additionally
requires exact qualified WDESK/WTPLACE source snapshots through BUILDUI.PY
--wdesk/--placement; one WDWIN owner handles root placement and recovery.
The driver build wraps BUILD88 with the shared
watchdog/lease runner. These commands do not qualify a new runtime. The accepted packet, original
reviewed source checkpoint and exact member/evidence pins are in
`tools/CGAPACK/ACCEPT.JSN`; verify them with
`python -B tools/CGAPACK/VERIFY.PY`. Current catalog CI includes that gate.

The PANKEY queue/lifetime API-stub check is `python -B src/cga/TESTKEY.PY --out NEW-KEY-HOST`.
It uses the managed host compiler and makes no native Windows claim.

CGA-specific integration uses `src/cga/INSTALLT.PY` for managed-host C89
transaction checks and `PACKCGA.PY` for the expanded packet. Separate native
`BUILDSET.PY` uses C6 and the existing leased child watchdog, preserving the
published Windows XT SETUP runtime. The [CGA guide](src/cga/README.MD) lists
prepare/build/finalize commands and required native installation/GUI gates.
No consumer Python or support-file gathering is part of that packet.

Main contains no DDK, legacy compiler or emulator. Use the explicit pinned
external inputs and source-view commands in [BUILDDEPS](tools/BUILDDEPS/README.MD).
Only its `fetch` command accesses the network; materialize/verify the locked
bytes, then create a view from a full source commit. No floating DEV/main input.
Use the full checkout for current core/catalog packaging. The adapter's retained
`release` profile is the fixed-profile closure, not the expanded current product;
its historical cleanup/review stages are not new removal instructions.

`src/tandysw/BUILD88.PY` is still a real developer entry point. It builds the
Tandy software-raster driver base (internally called `TR5`), not the complete
current HPXY/desktop product. From the documented
`display` source view, an example is:

```text
python DISPLAY-VIEW/src/tandysw/BUILD88.PY --repo DISPLAY-VIEW --dosbox DOSBOX-X --out NEW-DISPLAY --mode 640x200x4
python -B tools/BUILDDEPS/TESTSRC.PY --view DISPLAY-VIEW
```

Use the actual view/executable paths. The first command runs DOSBox-X and
therefore needs a coordinated lease/owned watchdog; BUILD88 does not acquire
that lease itself. It writes `RESULT.json`, emitted listings and the selected
driver. The second command checks staged source without running a compiler or
emulator. Omitted `--mode` selects 320x200x16; modes and output names are in
`src/tandysw/MODEPROF.PY`. PC1512's `src/pc1512/BUILD15.PY` also uses this
base. Read its explicit `--repo`/`--dosbox`/`--out` interface for that separate build.
A new native build does not replace a qualified runtime or relax package pins.

For the native expanded installer and DOS wrapper, supply external Open Watcom:

```text
python tools/DOSINST/BUILD.PY --watcom C:\WATCOM --target setup --out NEW-SETUP
python tools/DOSINST/BUILD.PY --watcom C:\WATCOM --target wrapper --out NEW-WRAPPER
```

These use 16-bit DOS tools, not host GCC. The Tandy-integrated FIXXT candidate
uses the same Open Watcom builder with `--target finisher`. Its exact source
and binary pins are in `tools/DOSINST/FIXBUILD.JSN`; focused package acceptance
is recorded under `docs/QUAL/TGRAB`. Historical Microsoft C6/LINK4 builds
remain reproducible through:

```text
python tools/SOUNDOWN/FINBUILD.PY --toolchain C6-TOOLCHAIN --dosbox DOSBOX-X --lease SHARED-LEASE --out NEW-FIXXT
```

That command launches a bounded, leased DOSBox-X build. Expanded SETUP pins
are in `SETNAT.JSN`. Earlier `docs/QUAL/DOSINST/EXPAND.JSN` and
`tools/XROEM/NATIVE.JSN` receipts retain their original byte identities.
Preserve guards and qualify changed bytes.

The current HPXY runtime is `tools/HPDIB/BIN/HPXY.DRV`, bound to the
current-base rebuild in `docs/QUAL/HPDIB/BUILD2.JSN` and the independently
reviewed native matrix/installation acceptance in `tools/HPDIB/ACCEPT.JSN`.
The preceding `tools/DOSINST/BIN/HPXY.DRV` and `HPXY.JSN` retain their original
identities and qualification.
`docs/QUAL/HPXY/PACKAGE.JSN` qualifies the normal expanded package delta;
older expanded/OEM/panning receipts retain their original byte identities.
The normal producer overlays this qualified HPXY and regenerates native
Setup's file/CRC pins. `FIXXT` also includes `HPXYID.H`, so both full setup
and DISPLAY's optional same-filename refresh use the current driver bytes.
The 127,531-byte HPXY project budget sums NE segment minimum allocations;
its remaining 398 bytes are not free DOS conventional RAM. See the focused
integration report in `experiments/XYSTRIP/INTEGRATION.MD` for actual Windows
heap measurements and the limits of emulator timing.

## Fixed profiles, original fonts and historical sources

```text
python -B tools/FLASHDISK/MAKEIMG.PY --out NEW-FIXED
python -B tools/FLASHDISK/TESTPKG.PY --verify NEW-FIXED
```

This produces the complete `WINXT720.IMG`/`WINXT720.ZIP` data-disk packet,
with the validated grabber, original fonts and startup artwork already included.
See [fixed-profile producer](tools/FLASHDISK/README.MD). Full Windows itself
is not redistributed. The current font generator needs host Python/Pillow,
not vintage Windows font media; [XTFONTS](tools/XTFONTS/README.MD) documents
its `HOST.PY BUILD.PY`/`TEST.PY` commands. Run the host shim on case-sensitive systems.

Historical `oemdisk/MAKEDISK.BAT` and `oemdisk/MAKEDISK.PY` reproduce the old
TANDY88 packet. [oemdisk/HISTORY.MD](oemdisk/HISTORY.MD), older font publishers
and rc.5/rc.6 records retain their original scope; they are not the current
download or support-dependency contract. Never reinstate their external
CGA/EGA font gathering in current installation paths.

The expanded Tandy packet uses `distributions/WINXT/TANDYGR.GR2` and
`TGCLIP.EXE`; older packets retain `CGA.GR2`. Packets include selected
XTC/XTE/XTTSYS fonts, with `XTSTATIC.LGO`/`WXTSPL01.RLE` and other approved
startup assets.
The current [portable OEM descriptor](tools/XROEM/OEMSETUP.INF) selects XTC3;
the full package also supplies the remaining font families. Do not restore
root duplicates, redesign assets or collect stock fonts merely to build a packet.

The current EX/HX download is `WXTEXRC.ZIP` in release
`windows-xt-2026-12-21-r2`; the rolling `windows-xt` tag holds the other
adapters, PAN, sound and apps. Publication is a separate authorized
operation after exact-head CI/review and anonymous asset checks. Preserve core
identities and component notices, update only the qualified affected product,
and retain old tags/assets; superseded release pages are reversible drafts.
