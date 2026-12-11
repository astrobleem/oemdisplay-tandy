"""Static checks for the staging boundaries of the guarded PCjr trial."""
from importlib.machinery import SourceFileLoader
from pathlib import Path
import tempfile

here = Path(__file__).resolve().parent
root = here.parent
port = SourceFileLoader("pcjr_live_port", str(here / "PORT.PY")).load_module()
stock = {}
with tempfile.TemporaryDirectory() as folder:
    folder = Path(folder)
    ega = folder / "EGA"
    ega.mkdir()
    for name, parent in (("TSOFT.ASM", "driver"), ("TCURSOR.ASM", "driver"), ("WINVIEW.C", "panel")):
        src = root / parent / name
        stock[src] = src.read_bytes()
        (folder / name if parent == "panel" else ega / name).write_bytes(stock[src])
    port.stage(folder, folder)
    raster = (ega / "TSOFT.ASM").read_text()
    cursor = (ega / "TCURSOR.ASM").read_text()
    panel = (folder / "WINVIEW.C").read_text()
    for source in (raster, cursor):
        assert "0b800h" not in source.lower()
        assert source.count("mov es,es:jr_video") == 2
    code = raster.split("jr_start_hardware:", 1)[1].split("jr_descriptor:", 1)[0]
    assert code.index("call far ptr jr_guard") < code.index("int 10h")
    assert code.index("call far ptr jr_page") < code.index("mov jr_video,ax")
    assert "mov al,old_mode\n    xor ah,ah\n    int 10h" in code
    guard = raster.split("jr_guard proc far", 1)[1].split("jr_guard endp", 1)[0]
    for text in ("0fffeh],0fdh", "cmp cx,2000h", "cmp word ptr es:[1],8"):
        assert text in guard
    assert "int 10h" not in guard
    tx = panel.split("static int near keySwitch(int width)", 1)[1]
    assert tx.index("printPreflight(old)") < tx.index("disableOEM();")
    assert tx.index("if(probe(18)!=") < tx.index("resizeUser(width)")
    assert "PCJR RESTORE FAILED; no layout write" in tx
    assert all(p.read_bytes() == content for p, content in stock.items())
    try:
        port.stage(folder, folder)
    except ValueError:
        pass
    else:
        raise AssertionError("Accepted a double PCjr port")
print("PCjr guard, layout order and aperture staging verified")
