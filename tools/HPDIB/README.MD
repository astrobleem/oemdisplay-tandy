# HPXY DIB optimization integration

This stage prepares the current PAN core with the general 4bpp DIB group
conversion improvement. It preserves the current PAN application, drivers,
fonts, grabber, support files, entry scripts, and consumer layout. The only
core payload changes are HPXY.DRV and the SETUP/FIXXT binaries whose exact
driver size/CRC pins must match it. Prior accepted packages remain immutable.

PREPARE.PY validates the accepted current PAN producer and the exact native
DIB build before compiling matching 8086 DOS installers with Open Watcom.
It produces a private expanded packet, ZIP and PREPARE.JSN. Its outcome is
PREPARED_NOT_QUALIFIED. It neither publishes nor establishes native acceptance.

BUILD.PY uses the pinned external HPXY source view and existing shared emulator
lease. Native builds and runs require an explicit coordinated slot, owned
watchdog, private fixtures and verified stop/release. No consumer Python,
manual INI edits, compiler/OS/ROM inputs, or nested archives enter the packet.

Independent review, repeated native DIB checks, actual FRESH/UPDATE/ordinary
Setup installation, installed PAN/application tests and final catalog checks
must pass before a publication proposal. Publication requires separate approval.

Current evidence in docs/QUAL/HPDIB records an exact current-base driver rebuild,
61 native DIB cases, 18 timing batches and 41 raster frames per driver. Both
drivers returned normally to DOS. Imports improved 12%; exports improved
9-11%. Native FRESH preparation matched 387 files and UPDATE matched 99.
These preparation checks do not establish completed Windows installation.

CHECKREP.PY requires exact frame coverage, the matching native log, a successful
DOS return and verified process/lease cleanup. TESTGATE.PY covers missing and
corrupt evidence, including the independent review's zero-frame reproduction.
PUBLISH.PY refuses output without exact-source independent review and completed
native installation acceptance. No ACCEPT.JSN is present yet.

The first installed application session rendered and saved the test bitmap
with equal RGB pixels, but timed out before confirmed DOS return. APPFAIL.JSN
retains that failed outcome. RUNUI.PY, SETUPIO.PY and APPTEST.PY prepare a bounded
follow-up through ordinary Windows Setup, the normal finisher and actual PAN
controls/Paintbrush. The follow-up's normal finisher and installed application
passed: exact driver/seven-helper readback, both PAN modes, equal saved RGB and
normal DOS return with clean stop/release in 950 seconds. INSTAPP.JSN/ZIP retain
that evidence. Its preceding ordinary Setup attempt returned status 1 and kept
the old driver; SETUPFAIL.JSN preserves that separate failure. Ordinary Windows
The remaining driver-only boot check and final independent review were pending
at that checkpoint.

The later single-step Setup test selected Other and the actual OEM folder,
completed the UI flow and also observed status 1. DISPLAY's documented prompt
then installed the exact candidate through its narrow replacement. DRVINST.JSN
and ZIP preserve this installation checkpoint and matching seven-helper readback.
The controlled DOS stop is not a Windows-return acceptance. The subsequent
documented DISPWIN boot of that image, without full repair, passed 640x256,
native PAN movement and normal DOS return with clean release in 173.782 seconds.
ORDWIN.JSN/ZIP contain that final route evidence. The earlier STARTXT refusal is
retained; that full-desktop entry checks ownership beyond the driver-only route.
CHECKSET/TESTSET distinguish this checkpoint from the final installed verdict.

BIN contains the independently reviewed and native-qualified runtime for the
pending release. ACCEPT.JSN seals the exact review at beb4a265 and all source,
packet, matrix and installation identities. Current entry points use this
producer; it replays the preceding PAN producer and changes only three members.
The historical source snapshot preserves its original source pins and four
core artifact identities. TESTHIST exercises the closed snapshot boundary.
Public downloads remain unchanged until separately approved publication.

## Build the performance-updated HPXY driver

Use the pinned external display view and the shared emulator slot:

```text
python -B tools/HPDIB/BUILDRV.PY --repo DISPLAY-VIEW --dosbox DOSBOX-X --lease SHARED-LEASE --out HPXY-BUILD
```

This produces `HPXY.DRV`, retaining the shipped Output/text hotfix. It packs
shadow bytes with the shared 32-byte lookup table, reduces cursor video-memory
accesses, and advances the video bank and row offset rather than multiplying
for each panning strip row. Cursor copies that would cross a bank still use
the original wrapped byte loop. Hardware moves within 64 pixels horizontally
and 16 lines vertically leave the display lit and advance in short, retrace-
checked steps. Each step prepares the next viewport before changing the display
start address; it does not try to race the beam. Large moves and retrace recovery
retain the guarded repaint. Software presentation stays unchanged.

`--edge-pan` still works as an alias, but the normal build already includes
the change. Add `--reference` and use a fresh output folder to reproduce the
original shipped hotfix for comparison. The build enforces the 127,531-byte NE
segment allocation ceiling separately from file size: the default driver is
62,432 bytes on disk, using 127,459 segment bytes with 72 bytes of headroom.
The assembled-code tests
below require Unicorn and take the reference and new build folders:

```text
python -B tools/HPDIB/HPPACKCHECK.PY HPXY-REFERENCE HPXY-BUILD
python -B tools/HPDIB/HPCURCHECK.PY HPXY-REFERENCE HPXY-BUILD
python -B tools/HPDIB/HPPANCHECK.PY HPXY-REFERENCE HPXY-BUILD
python -B tools/HPDIB/HPEDGECHECK.PY HPXY-BUILD
```

These checks are not hardware timing or tearing tests. `BUILD.PY` remains the
historical DIB-only producer and the shipped installer remains pinned.
