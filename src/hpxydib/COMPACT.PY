"""Compact HPXY packing on the qualified Output/text baseline."""
import hashlib
import importlib.machinery
from pathlib import Path

SOURCE_SHA256 = "aacd9f95ab0263b1a66fbb38db35f50587c06e9b463146c7280f33a0d81e95f5"


def transform(raw):
    if hashlib.sha256(raw).hexdigest() != SOURCE_SHA256:
        raise ValueError("Expected qualified HPXY Output/text source")
    text = raw.decode("latin1").replace("\r\n", "\n")
    start = text.index("xyc_group:\n") + len("xyc_group:\n")
    end = text.index("    endm\n", start) + len("    endm\n")
    if "mov bl,[si+80]" not in text[start:end]:
        raise ValueError("Wrong HPXY plane stride")
    fixed = importlib.machinery.SourceFileLoader(
        "hpxy_fixed_pack", str(Path(__file__).parents[1] / "tandysw/TPACK.PY")
    ).load_module()
    pack = fixed.converter().replace("TFast", "XYFast")
    # Bind the shared converter to HPXY's 80-byte rather than 40-byte planes.
    for old, new in ((120, 240), (80, 160), (40, 80)):
        pack = pack.replace(f"[si+{old}]", f"[si+{new}]")
    text = text[:start] + "    call XYFastGroup\n" + text[end:]
    anchor = "public FlushShadow,FlushRows,FlushRetainRows,FlushColumns,FlushRetainColumns\n"
    if text.count(anchor) != 1:
        raise ValueError("HPXY flush anchor changed")
    return text.replace(anchor, pack + anchor).replace("\n", "\r\n").encode("latin1")
