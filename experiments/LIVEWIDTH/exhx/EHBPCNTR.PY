import fcntl
import os
from pathlib import Path
import pty
import select
import signal
import struct
import termios
import time

root = Path.cwd()
emulator = Path(os.environ['XT_HEAVY_BIN']).resolve(strict=True)
assert emulator.is_file()
expected = (root / 'C/CMPCODE.COM').read_bytes()[:36]
for name in ('MEMDUMP.BIN', 'C/RESULT.TXT', 'C/NEGATIVE.TXT'):
    (root / name).unlink(missing_ok=True)
transcript = root / 'terminal.log'
child, fd = pty.fork()
if child == 0:
    fcntl.ioctl(0, termios.TIOCSWINSZ, struct.pack('HHHH', 45, 135, 0, 0))
    os.environ.update(TERM='xterm', SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
                      HOME=str(root))
    os.execv(str(emulator), [str(emulator), '-silent', '-exit', '-conf', str(root / 'run.conf')])

with transcript.open('wb') as log:
    def pump(until, predicate=lambda: False):
        deadline = time.monotonic() + until
        while time.monotonic() < deadline:
            if predicate():
                return True
            if select.select([fd], [], [], 0.05)[0]:
                try:
                    data = os.read(fd, 65536)
                except OSError:
                    break
                if not data:
                    break
                log.write(data)
                log.flush()
        return predicate()

    def command(text):
        for byte in text.encode('ascii') + b'\r':
            os.write(fd, bytes([byte]))
            time.sleep(0.006)

    def dump(which, count):
        output = root / 'MEMDUMP.BIN'
        output.unlink(missing_ok=True)
        command(f'MEMDUMPBIN {which} {count:X}')
        if not pump(2.5, lambda: output.exists() and output.stat().st_size == count):
            raise AssertionError(f'No exact debugger dump for {which}')
        return output.read_bytes()

    done = False
    try:
        negative = root / 'C/NEGATIVE.TXT'
        assert pump(5.0, negative.is_file), 'mismatching control did not reject'
        pump(0.7)
        assert dump('CS:IP', 36) == expected, 'not stopped at own exact COM entry'
        command('BP CS:0118')
        pump(0.15)
        command('RUN')
        pump(1.1)
        assert not (root/'C/RESULT.TXT').exists(), 'program returned without breaking'
        assert dump('CS:IP', 5) == expected[24:29], 'not stopped before candidate instruction'
        assert dump('CS:0100', 36) == expected, 'working code changed under heavy debugger'
        command('BPDEL *')
        pump(0.1)
        command('RUN')
        result = root / 'C/RESULT.TXT'
        assert pump(4.0, result.is_file), 'no DOS result'
        assert result.read_text().strip() == 'SELF_COMPARE_36_OK', 'self check failed'
        print('NEGATIVE_CONTROL_OK; DEBUGBOX exact code; physical BP prefetch; all 36 bytes unchanged while guest ran; clean DOS return.')
        done = True
        pump(0.5)
    finally:
        pid, _ = os.waitpid(child, os.WNOHANG)
        if pid == 0:
            os.kill(child, signal.SIGTERM if done else signal.SIGKILL)
            os.waitpid(child, 0)
