# Host checks

Four tools in this folder run the host-only checks. They need no emulator, no Windows host and no external toolchain beyond the C compiler (`gcc` or `cc`) that some C host tests use.

## Commands

Run these from the repository root.

    python3 -B tools/HOSTCHK/DOCLINK.PY --self-test
    python3 -B tools/HOSTCHK/DOCLINK.PY
    python3 -B tools/HOSTCHK/PACKCHK.PY WXTEXRC.ZIP
    python3 -B tools/HOSTCHK/EXCHECK.PY
    python3 -B tools/HOSTCHK/RUNALL.PY --list
    python3 -B tools/HOSTCHK/RUNALL.PY --only SUBSTRING
    python3 -B tools/HOSTCHK/RUNALL.PY --logs DIRECTORY

## DOCLINK.PY

`DOCLINK.PY` checks every tracked `.md` file. It checks:

- relative links and images, which must match the tracked tree with the same letter case;
- HTML `href` and `src` attributes;
- `#anchors`, which must match the heading slugs that GitHub generates;
- GitHub `blob` and `tree` links to `astrobleem/oemdisplay-tandy` on `main`.

Fenced code and inline code are ignored. External URLs are not fetched. The `--self-test` option proves that the checker catches a missing path, a wrong case and a bad anchor. On a problem, the checker prints `file:line` for each one and exits with status 1.

## PACKCHK.PY

`PACKCHK.PY` reads one or more driver ZIPs and checks what a DOS user depends on:

- every file that `OEMSETUP.INF` takes from its own disk is in the folder;
- each display's font metrics exist in the System, Fixed and Terminal lists;
- batch files are CRLF and every `GOTO` has a label that is unique in eight characters;
- names fit 8.3, and no Windows file asks for a version above 3.00.

A display title longer than 47 characters prints a `NOTE`, because the Windows 3.0 DDK sample sets that limit.

## EXCHECK.PY

`EXCHECK.PY` ties the examples to what is made from them:

- `tools/APPSET/PACK.PY` picks the accepted Cookie and Minesweeper by itself, and COOKSET and MINESET come out byte for byte as accepted. The compiler is the only part that is replaced. It fails when a newer program is put in the accepted one's place.
- `BOX.H` is the same in every example that uses it.

## RUNALL.PY

`RUNALL.PY` runs each check in one fixed order. It prints one line per check: `PASS`, `FAIL`, `KNOWN` or `SKIP`, with the reason and the seconds taken. The logs go to the `--logs` directory. If you do not give one, the script creates a new temporary directory.

- A `FAIL` makes the exit status 1. The log path is printed with it.
- `KNOWN` is a failure whose test script or fixture is pinned evidence and cannot simply be edited. It counts as `KNOWN` only while its log shows the recorded fault; any other error is a `FAIL`. It is listed on every run with its reason, and does not change the exit status.
- A `SKIP` is not a failure, unless you add `--strict`. Then only checks that need Windows or stock zlib may skip. Windows-only checks skip on other systems. A check that needs commit `cba234b8` skips when that commit is absent, and the reason shows the `git fetch` command to run.
- A check that writes files into its own source folder runs from a copy in a temporary directory, so the repository is not changed.
- The last line compares `git status` (ignored files included) and the `__pycache__` directories before and after the run. A change prints `FAIL` for `tree-clean`.

Scripts that build packets, publish releases, run an emulator, or need Open Watcom or MSC are not included. Checks that need Pillow or `capstone` use the module from the current Python. The workflows install those packages in their own steps.
