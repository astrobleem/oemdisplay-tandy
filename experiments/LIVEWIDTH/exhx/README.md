# EX/HX full panning, opt-in experiment

This is a new controller, not the source for the earlier Tandy Preview 2.
The transaction policy is host-tested. A read-only Win16 diagnostic now
accompanies it; neither adds a driver or changes the Start menu.

## Native route

- Start from the existing HPXY renderer source: XYPAN/XYPATCH, XYRRECT/XRPATCH
  and the HPXY DIB stage. Keep both owned shadow bands (64,000 and 17,920 bytes),
  16 inks, the existing 320 x 200 physical software presentation, and the
  original checked EX/HX DOS video reservation. Give the pair a new private
  display name and a new named capability. Do not call Disable/Enable to switch:
  HPXY initialization clears both backing bands.
- Make the same backing store boot in bounded fixed 320 x 200. All public
  draw/DIB/cursor paths must stay within the reported logical desktop, while the
  underlying bitmap stride and two-band split are immutable. Geometry changes
  only between (320,200) and (640,256); confirm that the resulting real-mode
  driver still uses the recognized 320 x 200 BIOS and VRAM ownership setup.
  Fixed mode must refuse mutating pan escapes. Use the existing 0x5860 private
  viewport tuple, verify native x alignment of eight and y alignment of four.
  Start with software presentation only; do not silently route to hardware
  scroll, mode cycling, ordinary live-width, or a second running pan owner.
- The mutating Win16 bridge is not implemented here. Adapt the guarded stock-real-mode
  reads in the existing PCjr JRLAY/JRTXN and ColorPlus CPTXN targets; do not
  assume their metric offsets, region lengths, or physical-pixel contracts
  apply without an EX/HX read-only comparison. Exact named+ordinal
  GETINTERNALWINDOWPOS may read restore geometry once the stock code and
  identities are confirmed. Include hidden, minimized and maximized application
  top-level windows and their owners, including tracked hidden handles;
  unknown saved placement is refusal. Do not move or remap a saved normal
  rectangle to make shrink succeed. An offscreen window must be moved by the
  user before retry, not silently relocated.
- Keep USER/GDI and the exact current view transaction snapshot pinned across
  apply, validation and rollback. Identify every live held screen DC, separate
  default visibility from independent application clipping, preserve each app
  clip unmodified and rebuild only the proved default clip. The host rectangle
  helper models intersection only, not complex regions or Win16 DC cache
  layout. Refuse unrecognized raw visibility, ambiguous application clips,
  unknown handles or SaveDC stacks until each class is separately verified on
  native Win3.0. No task/message dispatch during shared intermediate state.
  Repaint or reflow windows only after the coherent low-level state is visible;
  a geometry failure must not tell the caller the switch worked.
- Begin with a disposable owned guest and enable TStart only after general
  stock-window and DC coverage. Bind the control to the new named capability
  and one existing launcher owner. On refusal say nothing changed; on confirmed
  rollback say the previous view is retained. On unverified rollback, lock out
  another switch until a clean guest restart. No installer, release binary, or
  default profile change is part of this experiment.

## Gate for the first native claim

Use original Windows 3.0 real mode and the correct EX/HX emulator model with the
matching reservation and fresh output, under the existing shared lease. Prove
fixed boot and clean DOS recovery before a live transition. Confirm the same
Notepad window and content, a held 16-ink DDB, viewport overlap at x160/y28 and
x320/y56, a correct fixed return, and a repeat of the full round trip. Read
GDI caps, USER metrics, desktop bounds and raw native pixels independently.

On shrink the original screen DC and one acquired at fixed size must show
the new bounds; on re-expand both must expand. Preserve an app clip at
(288,170)..(482,245) while its effective intersection ends at (320,200) in
fixed mode. Try a normal window outside fixed space, then a hidden or maximized
window with saved normal placement (350,201)..(525,245). Require byte-stable
refusal in all unsafe placements; move it inside and actually exercise
SC_RESTORE. Run non-default raw visibility and SaveDC refusal controls, and
force failure after a partially applied shrink while panned at (320,56).
Restore the exact origin, task/handle state, clip and backing data, not just
the dimensions. Confirm wrong driver, wrong USER/GDI layout and active pan
owner refuse with no writes. Verify clean DOS return and a fixed reboot.

Host model check (does not run the driver):

    cc -x c -std=c89 -pedantic -Wall -Wextra -Werror EHTXN.C EHCHK.C -o eh-check
    ./eh-check

## Read-only observation step

EHREAD.C is a diagnostic for a disposable EX/HX real-mode Windows 3.0
guest with the known, pinned HPXY.DRV and a quiescent software viewport.
It does not set any mode, move the viewport, hide the cursor, or modify USER
or GDI. It returns a process status (zero on agreement). It compares driver
exports, BIOS mode, desktop, caps, default screen clip and two independent
view queries. Between those queries it streams one row at a time and checks
all 32,000 visible B800 bytes against the original planar backing, including
the row-200 split. A visible cursor or a transient repaint can cause a
deliberate refusal. Do not use a matched file name or successful observation
as proof of ownership or as permission to write.

The host harness uses API doubles and existing Windows qualification data:

    cc -x c -std=c89 -pedantic -Wall -Wextra -Werror EHRECHK.C EHTXN.C -o eh-read
    python3 EHREPLAY.PY ../../../docs/QUAL/HPXY/WINDOWS.ZIP ./eh-read

The four software-origin captures are replayed as-is. Other cursor-free
shots use a hardware start address. The runner rebases those four banks
separately for extra pixel coverage only; the observer still refuses a
hardware-enabled guest. Those reference images are not new guest runs. Period native linking is
verified, and the distinct guest witness below exercises the same read path.
No new driver or switch is enabled.

### Period compiler build (no Windows guest needed for linking)

Copy EHREAD.C, EHTXN.C, EHTXN.H, EHREAD.DEF and EHBLD.BAT into an
empty DOS build directory. Mount the private, existing C 6.0/Win16
SDK as read-only T: (BIN, LIB, DDK\286\INC, INCLUDE), then run EHBLD.BAT.
It compiles small-model 8086 (/AS /G0 /Gw) with warnings as errors, links
with segmented LINK4, and records PASS in BUILD.LOG. In an isolated
DOSBox build session invoke EXIT after the batch returns. On the host,
the linked binary can be checked against a local Windows 3.0 SYSTEM:

    python3 EHNE.PY EHREAD.EXE path/to/stock/windows/SYSTEM

EHNE checks this probe's NE header, entry segments and relocation targets
against the existing KERNEL, GDI and USER ordinals. It is not a general NE
validator, a full instruction-set audit or a Windows execution result.
The EXE, raw Microsoft headers, and stock system modules aren't committed.

### Native observation witness

Build EHOBS.EXE separately using EHOBLD.BAT (same T: layout as EHBLD.BAT
plus EHOBS.C and EHOBS.DEF). Only on a disposable, already working
Windows 3.0 real-mode EX/HX emulator copy with the ordinary HPXY.DRV,
put it at C:\EHOBS.EXE and use run=C:\EHOBS.EXE in the copy's WIN.INI.
Use the existing EX/HX reservation guard and a single emulator lease.
Do not overwrite a user's installed driver or copy the guest back.

The witness clears the cursor, paints four small spots including the
backing-band seam, calls the observation entry point at home, pans to
(320,56) with HPXY's existing software viewport, observes, pans home and
observes again. Logical desktop and physical mode stay unchanged. It logs
C:\EHOBS.LOG, then exits Windows. Require all records including PASS=1
and an independent return-to-DOS marker, not merely an emulator exit.

The isolated 640 KB Tandy/8086-prefetch emulator passed this with the
normal HPXY driver, Program Manager and original Windows 3.0 /R. This
does not qualify private USER/GDI cache offsets, the live transaction,
Start integration or physical EX/HX hardware.

### Read-only stock window-layout observation

EHOBLD.BAT also links the optional EHPRIV reader into the lab witness.
It checks the precise native USER/GDI code signatures and segment sizes,
then compares bounded, briefly locked private data to the public
desktop, device caps, viewport and clip getters. It never writes GDI
objects, USER caches, clipping regions or window placement. It does not
install a hook or leave any memory or code segment locked.

The same guest kept one screen DC open while obtaining a separate
fresh DC at home, far corner and home again. Both distinct objects
reported the same 640 x 256 layout and default clipping; the raw
geometry, USER cursor clip and desktop rectangle agreed. A wrong
640 x 200 expectation was explicitly rejected in both private readers
at each position. This verifies default held screen DC observation only,
not enumeration or ownership of every DC, a DC with saved/private clip
state, safe writes, or a geometry-changing live switch.

The reader also checks independently the application clipping slot,
SaveDC level/link, raw visible region, and the visibility-only save
link. The links are sampled as values, never traversed. The fixture
uses API calls only on its own screen DC to reproduce each case.
Full-size application clipping and a full-bounds raw region that has
an interior hole defeat an admission test that checks bounding boxes
alone. A visibility-only save can leave a stock GDI link even when
SAVEVISRGN returns zero; the fixture checks the observed link and
reset directly, not the API return value. A separate fresh screen DC
and final cache readback must stay unchanged. This is an observation,
not an implementation of safe switching with these active contexts.

### USER screen-cache census and exact backing observation

The lab reads the fixed five-entry stock USER cache, using the
confirmed initialization code and stride, and verifies three
simultaneously held GetDC(0) contexts and their release. A stock
CreateDC("DISPLAY") can create a distinct full raster DC that the USER
table **never sees**. In this guest it shared the caps table with the
tracked DC but had its own GDI object. This census alone is not an
ownership gate; do not claim it enumerates all live display contexts.

The ordinary HPXY driver's loaded XYRows procedure identifies the two
fixed split-row allocations by its exact anchored selector fixups.
The reader binds and locks each separately, requires disjoint complete
extents, and compares canonical row 199 and row 200 to the corresponding
two exported rows. Windows reported one additional allocator paragraph
on each block in this guest; only the canonical 64000 and 17920 byte
prefixes are backing. Handle/selector and module identities stay the
same through the three unchanged-geometry observations. The locks are
brief discovery locks, not proof that an eventual transaction owns
both bands and every screen DC continuously.

### Stock GDI side observation

The lab also checks the exact real-mode KERNEL allocator and GDI entry
signatures before looking at local handle blocks. KERNEL's resident
code may have no GetCodeInfo descriptor. The fallback pins only an
exact GlobalHandle/GlobalSize mapping and requires the examined bytes
to fit that verified allocation. Unbound code, layout mismatches,
unproved arena backlinks, overlaps, cycles, or count overflow refuse
the observation. No live GDI heap is written and no DC saved link is
followed.

In the stock guest the bounded local table view contained three blocks
and 96 slots. It found the direct display DC absent from USER and marked
a compatible memory DC separately. An owned display close/recreate
reused both the handle and object offset, so neither is a lifetime
identity by itself. SaveDC also creates a display-looking heap record:
the test compares its single observed saved-link value to an already
validated candidate and verifies its removal after RestoreDC. This is
a candidate set for the anchored display caps, not a census of only live
contexts or authorization to mutate layout. Other devices, saved chains,
unsafe observations, and ownership across a geometry transition remain
unqualified.
