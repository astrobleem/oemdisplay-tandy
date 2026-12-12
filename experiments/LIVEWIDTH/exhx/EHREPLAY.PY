"""Replay local HPXY qualification shots. No guest, driver or card writes."""
import re
import subprocess
import sys
from pathlib import Path
from zipfile import ZipFile


def replay(path, reader):
    original = normalized = 0
    positions = set()
    with ZipFile(path) as source:
        for case in ("baseline", "candidate", "baseline-qual", "candidate-qual"):
            log = source.read(case + "/PANQA.LOG").decode("ascii")
            assert log.endswith("END FAILURES=0\r\n")
            frames = re.findall(
                r"^FRAME id=(\d+) shadow=(\d+) x=(\d+) y=(\d+) "
                r"head=(\d+) enabled=(\d+) cursor=0 ", log, re.M
            )
            assert frames
            for item in frames:
                number, shadow, x, y, head, enabled = map(int, item)
                planes = source.read(f"{case}/S{shadow:03d}.BIN")
                vram = source.read(f"{case}/V{number:03d}.BIN")
                assert len(planes) == 81920 and len(vram) == 32768
                if enabled:
                    # Hardware shots are useful only as independent crops.
                    # Rebase within each bank, never rotate across banks.
                    # The probe itself must still refuse enabled hardware.
                    assert 2 * head == (y // 4) * 160 + x // 2
                    start = 2 * head
                    banks = [vram[i:i+8192] for i in range(0, 32768, 8192)]
                    vram = b"".join(b[start:] + b[:start] for b in banks)
                    normalized += 1
                else:
                    assert number == 43 and (x, y, head) == (0, 4, 0)
                    original += 1
                positions.add((x, y))
                subprocess.run([reader, str(x), str(y)], input=planes + vram,
                               stdout=subprocess.PIPE, check=True)
    assert original == 4 and (320, 56) in positions
    print(f"HPXY read-only replay: {original} unmodified software captures; "
          f"{normalized} bank-rebased reference crops; {len(positions)} origins.")


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Assertions required")
    replay(Path(sys.argv[1]), Path(sys.argv[2]).resolve())
