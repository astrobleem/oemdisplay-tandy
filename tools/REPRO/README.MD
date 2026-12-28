# Rebuild the EX/HX packet from source

`REPRO.PY` rebuilds the Windows XT EX/HX packet from a commit of this
repository and checks the result. It runs the steps that were checked by hand
on Ubuntu 24.04:

1. Verifies the locked dependency bytes.
2. Makes a source view of the committed HEAD.
3. Builds the five Tandy modes and HPXY in DOSBox-X, one at a time.
4. Checks the six drivers against their size and CRC32 pins.
5. Builds `WXTEXRC.ZIP` with Open Watcom 1.9.
6. Compares the result with a published ZIP, if you give one.

It runs on Linux only. It was tested on Ubuntu 24.04. On Windows it stops
with a message and does nothing.

## What it proves

It shows that the six drivers, `FIXXT.EXE`, `SETUP.EXE` and `WXTEXRC.ZIP`
come from the committed source and the pinned dependency bytes.

It does not prove runtime behaviour, Windows behaviour or hardware
compatibility. DOSBox-X runs only the build tools here. Its output is build
output, not a test result.

## Requirements

- Ubuntu 24.04, or another Linux with the same tools. Only Ubuntu 24.04 was tested.
- Python 3.8 or newer, and git. Run the command from a git checkout.
- DOSBox-X: `sudo apt install dosbox-x`. Tested with version 2024.03.01.
- Open Watcom 1.9 for Linux, from the Open Watcom project at
  https://github.com/open-watcom/open-watcom-1.9/releases. Unpack it into one folder. That folder must
  contain `binl` and `h`. You need it for the installer packet only.
- Dependency bytes. Either give a folder you already have with `--deps`, or
  add `--fetch` to download the locked commit from GitHub. Nothing is
  downloaded unless you add `--fetch`.
- Time: about 5 minutes on the test machine. Each emulator build takes about
  27 seconds.
- Disk space: the output folder used about 255 MB in testing. A fetched
  dependency copy is extra. Its size was not measured.
- Commit your changes first. Uncommitted edits under the driver source paths
  stop the run unless you add `--allow-dirty`.

## The two commands most people need

Rebuild the whole packet and compare it with a published ZIP. Replace the
paths with your own. The output folder must not exist yet:

    python3 -B tools/REPRO/REPRO.PY --out ~/repro-out --fetch \
      --watcom ~/ow/w19 --compare ~/Downloads/WXTEXRC.ZIP

Rebuild only the six drivers. No Open Watcom is needed:

    python3 -B tools/REPRO/REPRO.PY --out ~/repro-drv --fetch --drivers-only

## Options

- `--out DIR` is required. The folder must not exist. It must be outside the repository.
- `--deps DIR` uses a dependency folder you already have. Use it instead of `--fetch`.
- `--fetch` downloads the locked commit. Use it instead of `--deps`.
- `--watcom DIR` is the Open Watcom 1.9 folder. Without it, the installer step is skipped.
- `--compare FILE` compares the built ZIP with a published ZIP, member by member.
- `--drivers-only` stops after the six drivers.
- `--dosbox PATH` sets the DOSBox-X program. The default is `dosbox-x` on your PATH.
- `--lock FILE` sets the emulator lease file. Pass the lease that your other
  emulator jobs use. Without it, REPRO uses a private file in `--out` and
  prints a warning, because that file does not stop another job on the same machine.
- `--allow-dirty` builds even with uncommitted driver source changes.

## Sample output

This is real output from a run at commit d3db359, compared with the owner's own
build of the same commit. Paths are changed. Lines
that repeat the same kind of result are shortened.

    REPRO WXTEXRC.ZIP rebuild from commit d3db359238732c58ae0dfe00a57d842772265c96
      out: /home/you/repro-out
      dosbox: /usr/bin/dosbox-x
      lock: /home/you/emu.lock
    [1/6] dependencies (locked commit, file hashes and sizes)
        verify: exit 0, 0.6 s | PASS: exact dependency membership, SHA256 and sizes
    [2/6] source view at the committed HEAD, profile display
        view: exit 0, 1.0 s | ...
    [3/6] emulator builds, one at a time under the lease and watchdog
        build-320x200x16: exit 0, 26.4 s | {"purpose": "build-320x200x16", "exit_code": 0, "seconds": 26.4, "refused": null}
        ...
        build-hpxy: exit 0, 26.8 s | {"purpose": "build-hpxy", "exit_code": 0, "seconds": 26.8, "refused": null}
    [4/6] six drivers against the size and CRC32 pins in tools/FONTPACK/EXNEXT.PY
    IDENTICAL TANDY88.DRV 59,424 bytes
    IDENTICAL TNDY6404.DRV 57,936 bytes
    IDENTICAL TNDY160.DRV 59,184 bytes
    IDENTICAL TNDY3204.DRV 58,784 bytes
    IDENTICAL TNDY6402.DRV 57,744 bytes
    IDENTICAL HPXY.DRV 62,432 bytes
    [5/6] installer packet
        Open Watcom 1.9 detected.
        ...
        pack: exit 0, 0.1 s | /home/you/repro-out/pkt/WXTEXRC.ZIP: 1,202,002 bytes, 85 members
        audit: exit 0, 0.1 s | All five shipped System strikes verified; no obsolete wide-M/W copy anywhere in the ZIP.
    BUILT WXTEXRC.ZIP 1,202,002 bytes sha256 668c3260a9c190dfc1430d22826541bbcc755d7ab6ee6d46f76aba33f649b8cf
    [6/6] comparison with a published ZIP
    IDENTICAL WXTEXRC.ZIP 1,202,002 bytes (whole file, sha256 668c3260a9c190df)
    IDENTICAL README.TXT 4,429 bytes
    IDENTICAL SETUP.EXE 95,770 bytes
    IDENTICAL WINXT/FIXXT.EXE 53,814 bytes
    ...
    IDENTICAL WINXT/XYCTL.EXE 33,220 bytes
    SUMMARY: BUILT 1, IDENTICAL 92
    Scope: this shows the binaries come from this committed source with the pinned inputs. It does not prove runtime behaviour or hardware compatibility.
    exit 0

Each line starts with `IDENTICAL`, `DIFFERS`, `MISSING` or `BUILT`. A run
against the r2 package ends with `DIFFERS SETUP.EXE`. That is expected: r2
predates the FRESH floppy fix in commit 36bb2c1. The other 90 checks match, and
the process exits with code 1.

## Exit codes

- 0: everything requested matched.
- 1: a comparison differs. The driver checks stop the run earlier, with code 1 too.
- 2: bad arguments, or a precondition failed. Nothing was run.
- 3: the emulator lease is busy, or another emulator is running. Nothing was
  retried. Run again later.
- 4: a build step failed. The message names the log file to read.

## Limits

- Linux only.
- The installer step needs Open Watcom 1.9. With another version, `FIXXT.EXE`
  and `SETUP.EXE` will likely differ. REPRO prints a warning.
- `IDENTICAL` for a driver means its size and CRC32 match the pins in
  `tools/FONTPACK/EXNEXT.PY`. It does not mean the driver was run.
- `--compare` checks one ZIP per run.
- The dirty-tree check covers `src/tandysw`, `src/hpxydib`, `tools/HPDIB`,
  `experiments/XYPAN`, `experiments/XYRRECT` and `experiments/XYSTRIP`. The
  packet scripts under `tools/FONTPACK` and `tools/XTFONTS` are read from the
  working tree and are not checked. Commit changes there before you rely on a run.
- REPRO runs one emulator job at a time. It stops only the emulator processes
  that it starts.
