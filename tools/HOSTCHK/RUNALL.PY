#!/usr/bin/env python3
"""Run every host-only check that needs no emulator, no Windows and no external toolchain.

One line per check (PASS, FAIL, KNOWN or SKIP, with reason and seconds). Logs
go to --logs (default: a new temporary directory). A FAIL makes the exit status
1; a SKIP is not a failure. KNOWN is a failure whose script or fixture is pinned
evidence, so it is reported every time but does not hide a new FAIL. Scratch output goes to a temporary work directory that
is removed afterwards. The script checks that git status and the __pycache__
directories are unchanged across the run.

Usage:
  python3 -B tools/HOSTCHK/RUNALL.PY [--list] [--only SUBSTRING] [--logs DIR]
Exit: 0 no FAIL, 1 at least one FAIL, 2 usage error.
"""
import argparse
import importlib.util
import os
import shlex
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
COMMIT = 'cba234b88b0d120ca7b31bfefbc1b4de3f9fc822'
FETCH = 'git -c protocol.version=2 fetch --no-tags --depth=1 origin ' + COMMIT
MATRIX_ZIP = 'docs/QUAL/HPDIB/MATRIX.ZIP'


def py(script, *args):
    return ['PY', script] + list(args)


def sh(*argv):
    return list(argv)


class Check:
    def __init__(self, name, steps, commit=False, windows=False, module=None, tool=None, timeout=900,
                 known=None, stock_zlib=False):
        self.name = name
        self.steps = steps
        self.commit = commit
        self.windows = windows
        self.module = module
        self.tool = tool
        self.timeout = timeout
        self.known = known
        self.stock_zlib = stock_zlib


def ensure_matrix(ctx):
    target = ctx['work'] / 'hpdib-matrix'
    if target.exists():
        return
    target.mkdir(parents=True)
    with zipfile.ZipFile(ROOT / MATRIX_ZIP) as archive:
        archive.extractall(target)


def copy_tree(relative, name):
    """Run a script that writes next to itself from a copy, never from the repository."""
    def step(ctx):
        shutil.copytree(ROOT / relative, ctx['work'] / name)
    step.__name__ = 'copy-' + name
    return step


def compile_cpset(ctx):
    exe = ctx['work'] / 'cpset-meta'
    subprocess.run(['gcc', '-x', 'c', '-std=c89', '-O2', '-DHOST_TEST', 'tools/CPSET/METATEST.C', '-o', str(exe)],
                   cwd=ROOT, check=True)


CHECKS = [
    # documentation links
    Check('doclink-selftest', [py('tools/HOSTCHK/DOCLINK.PY', '--self-test')]),
    Check('doclink', [py('tools/HOSTCHK/DOCLINK.PY')]),
    # DOS-side completeness of the consumer packages kept in this repository
    Check('packchk-selftest', [py('tools/HOSTCHK/PACKCHK.PY', '--self-test')]),
    Check('packchk', [py('tools/HOSTCHK/PACKCHK.PY', 'tools/FONTPACK/BIN/WINXT.ZIP', 'downloads/RESUI/CGA.ZIP',
                         'downloads/PAN/JRPAN.ZIP', 'downloads/PAN/CPPAN.ZIP', 'downloads/PAN/PAN.ZIP',
                         'downloads/experimental/PC1512/PC1512.ZIP', 'downloads/experimental/TGA2/TNDYV2.ZIP',
                         'downloads/experimental/yamaha/PC1.ZIP', 'downloads/experimental/yamaha/YAMAHA.ZIP',
                         'downloads/experimental/TEXT80/TEXT80.ZIP', 'downloads/CUBE/CUBE.ZIP')]),
    # pinned evidence and packet verifiers
    Check('cgapack-verify', [py('tools/CGAPACK/VERIFY.PY')]),
    Check('resui-checkcga', [py('tools/RESUI/CHECKCGA.PY')]),
    Check('cgacmp-testrepl', [py('tools/CGACMP/TESTREPL.PY')], commit=True),
    Check('cgacmp-test', [py('tools/CGACMP/TEST.PY', '--out', '{work}/cgacmp-gate')], commit=True),
    Check('cgacmp-verify', [py('tools/CGACMP/VERIFY.PY')], commit=True),
    Check('drvset-verify', [py('tools/DRVSET/VERIFY.PY')], commit=True),
    Check('root-testdisk', [py('oemdisk/TESTDISK.PY')]),
    Check('tga2-t2ptest', [py('src/tga2/T2PTEST.PY')]),
    Check('tga2-t2rtest', [py('src/tga2/T2RTEST.PY')]),
    Check('tga2-t2patch-check', [py('src/tga2/T2PATCH.PY', '--check')]),
    Check('tga2-t2itest', [py('src/tga2/T2ITEST.PY')]),
    Check('tga2-t2pack-verify', [py('src/tga2/T2PACK.PY', '--verify', 'downloads/experimental/TGA2/TNDYV2.ZIP')]),
    Check('yampack-test', [py('tools/YAMPACK/TEST.PY')]),
    Check('yampack-pc1-verify', [py('tools/YAMPACK/PACK.PY', '--profile', 'pc1', '--verify', 'downloads/experimental/yamaha/PC1.ZIP')]),
    Check('yampack-b800-verify', [py('tools/YAMPACK/PACK.PY', '--profile', 'b800', '--verify', 'downloads/experimental/yamaha/YAMAHA.ZIP')]),
    Check('xrsync-testpkg', [py('tools/XRSYNC/TESTPKG.PY')]),
    Check('dosinst-testpub', [py('tools/DOSINST/TESTPUB.PY')]),
    Check('dosinst-testcrc', [py('tools/DOSINST/TESTCRC.PY')]),
    Check('dosinst-testhpxy', [py('tools/DOSINST/TESTHPXY.PY')]),
    Check('dosinst-testgrab', [py('tools/DOSINST/TESTGRAB.PY')], windows=True),
    Check('xr1pack-testprep', [py('tools/XR1PACK/TESTPREP.PY')]),
    Check('xr1pack-testpub', [py('tools/XR1PACK/TESTPUB.PY')]),
    Check('buildeps-testdeps', [py('tools/BUILDDEPS/TESTDEPS.PY')]),
    Check('flashdisk-testwave', [py('tools/FLASHDISK/TESTWAVE.PY')]),
    Check('flashdisk-testfat', [py('tools/FLASHDISK/TESTFAT.PY')]),
    Check('flashdisk-testpkg', [py('tools/FLASHDISK/TESTPKG.PY')]),
    Check('savpack-testpkg', [py('tools/SAVPACK/TESTPKG.PY')]),
    Check('xtfonts-comtest', [py('tools/XTFONTS/COMTEST.PY')]),
    Check('propfont-test', [py('tools/PROPFONT/TEST.PY')]),
    Check('fontpack-testsrc', [py('tools/FONTPACK/TESTSRC.PY')]),
    Check('fontpack-testpkg', [py('tools/FONTPACK/TESTPKG.PY')]),
    Check('sysfont-check', [py('tools/SYSFONT/CHECK.PY')]),
    Check('appset-testpkg', [py('tools/APPSET/TESTPKG.PY')]),
    Check('cpset-testmeta', [compile_cpset, py('tools/CPSET/TESTMETA.PY', '--parser', '{work}/cpset-meta')], tool='gcc'),
    Check('display3-testpkg', [py('experiments/DISPLAY3/TESTPKG.PY')]),
    Check('rrect-rrtest', [py('src/rrect/RRTEST.PY')]),
    Check('ovals-testfx', [py('examples/OVALS/TESTFX.PY', '--report', '{work}/ovals-geometry.json')]),
    Check('ovals-testdens', [py('examples/OVALS/TESTDENS.PY', '--report', '{work}/ovals-density.json')]),
    Check('ovals-testfxrs', [py('examples/OVALS/TESTFXRS.PY', '--report', '{work}/ovals-resources.json')]),
    Check('ovals-testfxck', [py('examples/OVALS/TESTFXCK.PY', '--report', '{work}/ovals-checker.json')]),
    # TSHELL, CUBE and the Tandy shell suites
    Check('tshell-runhost', [py('examples/TSHELL/TESTS/RUNHOST.PY')]),
    Check('tshell-testcp', [py('examples/TSHELL/TESTS/CONTROL/TESTCP.PY')], tool='gcc'),
    Check('tshell-testmn', [py('examples/TSHELL/TESTS/CONTROL/TESTMN.PY')], tool='gcc',
          known=('pinned MNTEST.C fixture predates the 2026-12-04 Display menu (56b6c3e)',
                 "implicit declaration of function 'FindWindow'", 'implicit declaration of function ‘FindWindow’')),
    Check('tshell-bndtest', [py('examples/TSHELL/TESTS/BNDTEST.PY')]),
    Check('tshell-grptest', [py('examples/TSHELL/TESTS/GRPTEST.PY')]),
    Check('tshell-dos-testsel', [copy_tree('examples/TSHELL/DOS', 'tshell-dos-sel'), py('{work}/tshell-dos-sel/TESTSEL.PY')]),
    Check('tshell-dos-testnite', [copy_tree('examples/TSHELL/DOS', 'tshell-dos'), py('{work}/tshell-dos/TESTSEL.PY'),
                                  py('{work}/tshell-dos/TESTNITE.PY')]),
    Check('cube-host', [py('examples/CUBE/SOURCE/RUNHOST.PY', '--out', '{work}/cube-host')]),
    Check('cga-testkey', [py('src/cga/TESTKEY.PY', '--out', '{work}/testkey')], windows=True),
    # colour, PC1512 and PCjr packets
    Check('pcp-patch-check', [py('src/pcp/PCPPATCH.PY', '--check')]),
    Check('pcp-cpotest', [py('src/pcp/CPPOTEST.PY')]),
    Check('pcp-cpctest', [py('src/pcp/CPCTEST.PY')]),
    Check('pcp-cpverify', [py('src/pcp/CPVERIFY.PY')], commit=True),
    Check('cppack-testscp', [py('tools/CPPACK/TESTSCP.PY')]),
    Check('cppack-testpub', [py('tools/CPPACK/TESTPUB.PY')]),
    Check('cppack-testcur', [py('tools/CPPACK/TESTCUR.PY')]),
    Check('cppack-testpkg', [py('tools/CPPACK/TESTPKG.PY')]),
    Check('pc1512-patch-check', [py('src/pc1512/P15PATCH.PY', '--check')]),
    Check('pc1512-otest', [py('src/pc1512/P15OTEST.PY')]),
    Check('pc1512-ctest', [py('src/pc1512/P15CTEST.PY')]),
    Check('pc1512-verify', [py('src/pc1512/P15VERIFY.PY')]),
    Check('p15pack-testscp', [py('tools/P15PACK/TESTSCP.PY')]),
    Check('dgscopy-testvfy', [py('experiments/DGSCOPY/TESTVFY.PY')]),
    Check('dgscopy-test', [py('experiments/DGSCOPY/TEST.PY', '--out', '{work}/copy-span')]),
    Check('pcjr-testpack', [py('src/pcjr/INSTALL/TESTPACK.PY')]),
    # Tandy display, splash, text and sound helpers
    Check('splash-test', [py('src/splash/tools/TEST.PY')]),
    Check('tandysw-rletest', [py('src/tandysw/RLETEST.PY')], module='PIL'),
    Check('tandysw-rleabi', [py('src/tandysw/test_rle_abi.py')]),
    Check('tandysw-verify', [py('src/tandysw/verify.py')]),
    Check('text80-t80chk', [py('src/text80/T80CHK.PY', '--check')]),
    Check('soundown-testown', [py('tools/SOUNDOWN/TESTOWN.PY')], tool='gcc'),
    Check('soundown-testupd', [py('tools/SOUNDOWN/TESTUPD.PY')]),
    Check('soundown-testfix', [py('tools/SOUNDOWN/TESTFIX.PY')], windows=True),
    Check('display3-testlock', [sh('pwsh', '-File', 'experiments/DISPLAY3/TESTLOCK.PS1')], windows=True),
    # HPDIB gate, using the same arguments as .github/workflows/xr1pack.yml
    Check('hpdib-testgate', [ensure_matrix, py('tools/HPDIB/TESTGATE.PY', '--fixture', '{work}/hpdib-matrix/baseline')]),
    Check('hpdib-testpub', [ensure_matrix, py('tools/HPDIB/TESTPUB.PY', '--lease', '{work}/hpdib-matrix/candidate/LEASE.JSN')]),
    Check('hpdib-testprep', [ensure_matrix, py('tools/HPDIB/TESTPREP.PY', '--driver', 'tools/HPDIB/BIN/HPXY.DRV', '--build', 'docs/QUAL/HPDIB/BUILD2.JSN')]),
    Check('hpdib-testset', [py('tools/HPDIB/TESTSET.PY')]),
    Check('hpdib-testhist', [py('tools/HPDIB/TESTHIST.PY')]),
    # SoftPAN, desktop and panel checks
    Check('sppack-testrel', [py('tools/SPPACK/TESTREL.PY')]),
    Check('sppack-testpkg', [py('tools/SPPACK/TESTPKG.PY')], stock_zlib=True),
    Check('legacy-test', [py('tools/LEGACY/TEST.PY')]),
    Check('panui-hostui', [py('src/panui/HOSTUI.PY')], module='PIL'),
    Check('softpan-testui', [py('src/softpan/TESTUI.PY')]),
    Check('wdesk-core', [py('src/wdesk/BUILD.PY', '--skip-win16', '--out', '{work}/wdesk-core')]),
    Check('wdesk-adapter', [py('src/wdesk/ADAPTER.PY', '--out', '{work}/wdesk-adapter')]),
    Check('wdesk-placement', [py('src/wdesk/PLACE/TESTS/RUN.PY', '--out', '{work}/placement')]),
    Check('panui-test', [py('tools/PANUI/TEST.PY')]),
    # other host suites
    Check('w31check-unittest', [['PY', '-m', 'unittest', 'discover', '-s', 'tools/W31CHECK', '-p', 'test_*.py']], module='capstone'),
    Check('wheel-mocktest', [py('tools/WHEEL/TESTS/MOCKTEST.PY')]),
    Check('wheel-win16-runhost', [py('tools/WHEEL/WIN16/HOST/RUNHOST.PY')]),
    Check('winr1-test-vectors', [py('tools/WINR1/KIT/mouse/test_vectors.py')]),
    Check('pinball-pin', [py('examples/PINBALL/UPDATE.PY', '--check')]),
    Check('swat-curtest', [py('examples/SWAT/CURTEST.PY')]),
    Check('swat-runhost', [py('examples/SWAT/RUNHOST.PY')], tool='cc'),
    Check('xteyes-geomtest', [py('examples/XTEYES/TESTSRC/GEOMTEST.PY')]),
    Check('matrix-runhost', [py('examples/MATRIX/SOURCE/RUNHOST.PY')]),
    Check('starfld-runhost', [py('examples/STARFLD/SOURCE/RUNHOST.PY')], tool='cc'),
    Check('maze-test', [py('examples/MAZE/TEST.PY')]),
    Check('cookie2-testsave', [sh('gcc', '-x', 'c', '-std=c89', '-Wall', '-Wextra', '-Werror', '-o', '{work}/testsave',
                                  'examples/COOKIE2/TESTSAVE.C'), sh('{work}/testsave')], tool='gcc'),
    Check('excheck', [py('tools/HOSTCHK/EXCHECK.PY')]),
    Check('slosh-testwat', [sh('gcc', '-o', '{work}/testwat', 'examples/SLOSH/TESTWAT.C'), sh('{work}/testwat')], tool='gcc'),
    Check('gifload-testhost', [sh('gcc', '-DHOSTCLI', '-o', '{work}/gif', 'examples/GIFLOAD/GIFCORE.C'),
                               py('examples/GIFLOAD/TESTHOST.PY', '--exe', '{work}/gif', '--out', '{work}/gif-out')],
          tool='gcc', module='PIL'),
    Check('exjoy-runhost', [py('examples/EXJOY/RUNHOST.PY')], tool='cc'),
    Check('tabout-test', [py('examples/TABOUT/TEST.PY')], tool='cc'),
    Check('tandinat-testpub', [py('examples/TANDINAT/TESTPUB.PY')]),
    Check('tandylab-verify', [py('examples/TANDYLAB/VERIFY.PY')]),
    Check('wxtspl-art-test', [py('examples/WXTSPL/ART/tools/TEST.PY')]),
    Check('promo-verify', [py('docs/PROMO/VERIFY.PY')]),
    Check('expp-verify', [py('tools/EXPPUB/PACKAGE.PY', '--verify', 'downloads/experimental')]),
]


def skip_reason(check):
    if check.windows and os.name != 'nt':
        return 'Windows-only check; this host is %s' % sys.platform
    if check.commit and subprocess.run(['git', '-C', str(ROOT), 'cat-file', '-e', COMMIT + '^{commit}'],
                                       capture_output=True).returncode:
        return 'commit %s is absent; run: %s' % (COMMIT[:8], FETCH)
    if check.module and importlib.util.find_spec(check.module) is None:
        return 'python module %s not installed (pip install Pillow -r tools/W31CHECK/requirements.txt)' % check.module
    if check.stock_zlib and 'ng' in zlib.ZLIB_RUNTIME_VERSION:
        return 'compares deflated ZIP bytes; this Python uses %s, not stock zlib' % zlib.ZLIB_RUNTIME_VERSION
    if check.tool and shutil.which(check.tool) is None:
        return '%s not found on PATH' % check.tool
    for step in check.steps:
        if isinstance(step, list) and step and step[0] == 'PY' and '{work}' not in step[1] \
                and step[1][:1] != '-' and not (ROOT / step[1]).is_file():
            return 'script missing: %s' % step[1]
    return None


def expand(argv, ctx):
    out = []
    for item in argv:
        if item == 'PY':
            out += [sys.executable, '-B']
        else:
            out.append(item.replace('{work}', str(ctx['work'])).replace('{root}', str(ROOT)))
    return out


def run_check(check, ctx, logdir, index):
    started = time.monotonic()
    log_path = logdir / ('%02d-%s.log' % (index, check.name))
    reason = skip_reason(check)
    if reason:
        log_path.write_text('SKIP: %s\n' % reason, encoding='utf-8')
        return 'SKIP', reason, 0.0, log_path
    env = dict(os.environ, ASAN_OPTIONS='detect_leaks=0', PYTHONDONTWRITEBYTECODE='1')
    with log_path.open('w', encoding='utf-8', errors='replace') as log:
        for step in check.steps:
            if callable(step):
                log.write('# step %s\n' % step.__name__)
                log.flush()
                try:
                    step(ctx)
                except Exception as error:  # a failed fixture step is a FAIL
                    log.write('ERROR: %r\n' % (error,))
                    return 'FAIL', 'setup step %s failed (log: %s)' % (step.__name__, log_path), time.monotonic() - started, log_path
                continue
            argv = expand(step, ctx)
            log.write('$ %s\n' % shlex.join(argv))
            log.flush()
            try:
                code = subprocess.run(argv, cwd=str(ROOT), stdout=log, stderr=subprocess.STDOUT,
                                      timeout=check.timeout, env=env).returncode
            except subprocess.TimeoutExpired:
                return 'FAIL', 'timeout after %ds (log: %s)' % (check.timeout, log_path), time.monotonic() - started, log_path
            if code:
                return 'FAIL', 'exit %d (log: %s)' % (code, log_path), time.monotonic() - started, log_path
    return 'PASS', '', time.monotonic() - started, log_path


def git_state():
    status = subprocess.run(['git', '-C', str(ROOT), 'status', '--porcelain', '--ignored'],
                            capture_output=True, text=True)
    caches = sorted(str(p.relative_to(ROOT)) for p in ROOT.rglob('__pycache__') if '.git' not in p.parts)
    return status.stdout.splitlines(), status.returncode, caches


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--list', action='store_true', help='print the checks in run order and exit')
    parser.add_argument('--only', metavar='SUBSTRING', help='run only checks whose name contains SUBSTRING')
    parser.add_argument('--strict', action='store_true',
                        help='for CI: a SKIP is a FAIL unless the check needs Windows or stock zlib')
    parser.add_argument('--logs', type=Path, help='directory for logs (default: a new temporary directory)')
    args = parser.parse_args(argv)
    selected = [c for c in CHECKS if not args.only or args.only.lower() in c.name.lower()]
    if args.list:
        for check in selected:
            print('%-24s %s' % (check.name, 'commit-gated' if check.commit else ('windows-only' if check.windows else '')))
        print('%d checks' % len(selected))
        return 0
    if args.only and not selected:
        print('RUNALL: no check name contains %r' % args.only, file=sys.stderr)
        return 2
    logdir = args.logs.resolve() if args.logs else Path(tempfile.mkdtemp(prefix='hostchk-logs-'))
    logdir.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix='hostchk-work-'))
    ctx = {'work': work}
    before = git_state()
    counts = {'PASS': 0, 'FAIL': 0, 'KNOWN': 0, 'SKIP': 0}
    began = time.monotonic()
    try:
        for index, check in enumerate(selected, 1):
            status, detail, seconds, log_path = run_check(check, ctx, logdir, index)
            if check.known and status == 'FAIL':
                # Only the recorded fault is known. Anything else is a new FAIL.
                text = log_path.read_text(encoding='utf-8', errors='replace')
                if any(sign in text for sign in check.known[1:]):
                    status, detail = 'KNOWN', check.known[0] + '; ' + detail
            elif check.known and status == 'PASS':
                detail = 'was a known failure; remove its note from RUNALL.PY'
            if args.strict and status == 'SKIP' and not check.windows and not check.stock_zlib:
                status = 'FAIL'
            counts[status] += 1
            print('%-5s %-24s %6.1fs  %s' % (status, check.name, seconds, detail), flush=True)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    after = git_state()
    changed = sorted(set(before[0]) ^ set(after[0])) + sorted(set(before[2]) ^ set(after[2]))
    guard_ok = before[1] == 0 and after[1] == 0 and not changed
    guard_detail = 'git status (ignored included) and __pycache__ unchanged' if guard_ok else \
        'changed during run: ' + '; '.join(changed[:8]) + (' ...' if len(changed) > 8 else '')
    counts['PASS' if guard_ok else 'FAIL'] += 1
    print('%-5s %-24s %6.1fs  %s' % ('PASS' if guard_ok else 'FAIL', 'tree-clean', 0.0, guard_detail))
    total = time.monotonic() - began
    print('RUNALL: %d checks, %d PASS, %d FAIL, %d KNOWN, %d SKIP in %.1fs; logs: %s'
          % (sum(counts.values()), counts['PASS'], counts['FAIL'], counts['KNOWN'], counts['SKIP'], total, logdir))
    return 1 if counts['FAIL'] else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
