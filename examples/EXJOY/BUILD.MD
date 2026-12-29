BUILDING EXJOY

The program was built with Microsoft C 6.00A, MASM 5.10 and the Segmented
Executable Linker 5.01.17. Tools, Windows and SDK libraries are not included.
Use your licensed period toolchain.

Build with the shared example tool (it runs BUILD.BAT in DOSBox-X, then binds
EXJOY.RC: the icon and the three bitmaps of each screen size):

python3 -B tools/EXLAB/BUILD.PY examples/EXJOY --toolchain TOOLS --watcom OW19 --lock EMU.LOCK --out NEW-DIR

TOOLS holds the period tools (BIN, INCLUDE, LIB, DDK/286/INC). OW19 is Open
Watcom 1.9, used only for its resource compiler. The output folder must be new.

DOS build layout, as BUILD.BAT expects it:
C:\BIN      CL.EXE, compiler passes, MASM.EXE, LINK4.EXE
C:\INCLUDE  C runtime headers
C:\DDK\286\INC  Windows headers
C:\LIB      SLIBCEW.LIB, LIBW.LIB
D:\         the source files

BUILD.BAT compiles with /nologo /c /G0 /Gw /Gs /AS /W3 /Os, assembles JOYCAP.ASM
with MASM /Mx, links with LINK4 /MAP /NOE /NOD @EXJOY.RSP and prints PASS or FAIL
into BUILD.LOG. The build is accepted only when the log ends in PASS.

Host logic tests (modern compiler, no Windows):
python3 -B RUNHOST.PY
RUNHOST.PY compiles HOSTTEST.C with JOYCORE.C using cc -std=c89 -pedantic -Wall
-Wextra -Werror -fsanitize=address,undefined, runs the result in a scratch folder
and prints PASS. LeakSanitizer is turned off (ASAN_OPTIONS=detect_leaks=0).

Capture and decode checks on the built program:
python3 CAPTEST.PY EXJOY.EXE
python3 AUDIT.PY EXJOY.EXE
CAPTEST runs the exact JOYCAP bytes in a small explicit instruction model with
simulated I/O: 128 cases, one OUT, 512 IN at 0201h. It is not an emulator or a
hardware timing test. AUDIT follows direct control flow from the entry and the
public symbols, excluding the Microsoft runtime __wflags word. It reports indirect
branch sites and I/O instructions; imported Windows routines are outside the audit.

Not included: the old TESTWIN.PY harness and the old BUILD.PY. TESTWIN drove the
removed /test and /porttest modes, and BUILD.PY copied files without the resources,
so the tools/EXLAB route above replaces both.

REUSABLE READER
JOYCAP.ASM: near C-callable fixed port capture into a 512-byte buffer.
JOYCORE.C/H: decode, range tracking, manual center, normalization, field
positions, readiness test and trail bounds. No Windows calls.
The raw buffer must be a valid near pointer in the caller's DS (small-model
application). Never call the reader from a timer interrupt or IRQ handler.
Use a normal application message or timer callback at low cadence. Do not
reinterpret a timeout or a valid pulse as reliable physical presence.
