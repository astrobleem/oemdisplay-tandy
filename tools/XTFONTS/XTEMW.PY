"""Keep the approved narrow M/W drawings in the 12-row ANSI System face."""
import argparse
import importlib.machinery
from pathlib import Path
import struct

HERE = Path(__file__).resolve().parent
I = importlib.machinery.SourceFileLoader("xtemw_inspect", str(HERE / "INSPECT.PY")).load_module()
G = importlib.machinery.SourceFileLoader("xtemw_glyphs", str(HERE / "GLYPHS.PY")).load_module().G

# The same 12-row map used in the project's System font build. It keeps row
# 0, the baseline, and the descent/leading unchanged.
YMAP = (None, 0, 1, 2, 2, 3, 4, 4, 5, 6, 7, None)

# Exact original two-column glyph data for the stretched default face.
ORIGINAL = {
    "M": bytes.fromhex("00 60 60 70 6d 62 62 60 60 60 00 00"
                       " 00 20 20 60 a0 20 20 20 20 20 00 00"),
    "W": bytes.fromhex("00 60 60 60 60 61 61 66 78 60 00 00"
                       " 00 08 08 08 08 08 08 c8 38 08 00 00"),
}


def narrow(data):
    entries = [entry for entry in I.resources(data)[1] if entry[0] == 0x8008]
    if len(entries) != 1 or entries[0][1] & 0x7fff != 28:
        raise ValueError("Expected exact type/ID of the 12-row System strike")
    _, _, _, base, size = entries[0]
    raw = data[base:base + I.dword(data, base + 2)]
    h = I.fontinfo(raw)
    if (len(data), h["face"], h["height"], h["charset"], h["pix_width"],
            h["first"], h["last"], h["ascent"], h["internal"], h["external"]) != (
            5680, "System", 12, 0, 0, 32, 255, 10, 2, 0):
        raise ValueError("Expected exact XTESYS 12-row ANSI System metrics")
    out = bytearray(data)
    for char, original_width in (("M", 12), ("W", 14)):
        entry = 118 + (ord(char) - h["first"]) * 4
        width, offset = struct.unpack_from("<HH", raw, entry)
        if width != original_width or raw[offset:offset + 24] != ORIGINAL[char]:
            raise ValueError("Unexpected original metrics or drawing: " + char)
        if struct.unpack_from("<H", raw, entry + 6)[0] != offset + 24 or offset + 24 > size:
            raise ValueError("Unexpected XTESYS strike storage")
        rows = G[char]
        if len(rows) != 8 or any(len(row) != 7 for row in rows):
            raise ValueError("Approved 7-column M/W drawings changed")
        # Both advances still occupy two byte-columns. The approved seven
        # ink columns start after one blank; the second byte-column stays blank.
        struct.pack_into("<H", out, base + entry, 9)
        for y, oldy in enumerate(YMAP):
            out[base + offset + y] = (sum((c == "#") << (6 - x) for x, c in enumerate(rows[oldy]))
                                      if oldy is not None else 0)
            out[base + offset + 12 + y] = 0
    return bytes(out)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--input", type=Path, default=HERE.parents[1] / "distributions/WINXT/XTESYS.FON")
    p.add_argument("--output", type=Path, required=True)
    a = p.parse_args()
    result = narrow(a.input.read_bytes())
    with a.output.open("xb") as out:
        out.write(result)
    print("XTESYS: M 12 -> 9, W 14 -> 9; 12-row System and all other glyphs unchanged.")
