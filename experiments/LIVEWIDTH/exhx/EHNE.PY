"""Check a locally linked EHREAD.EXE against stock real-mode Win3.0 imports."""
import argparse
from pathlib import Path
import struct


def require(cond, msg):
    if not cond:
        raise ValueError(msg)


class NE:
    def __init__(self, path):
        self.path = path
        self.b = path.read_bytes()
        self.n = self.dword(60)
        require(self.b[:2] == b"MZ" and self.b[self.n:self.n+2] == b"NE", str(path))
    def word(self, p):
        return struct.unpack_from("<H", self.b, p)[0]
    def dword(self, p):
        return struct.unpack_from("<I", self.b, p)[0]
    def field(self, p):
        return self.word(self.n+p)
    def string(self, p):
        q = p+1+self.b[p]
        require(q<=len(self.b), f"{self.path.name}: string span")
        return self.b[p+1:q].decode("ascii")
    def exports(self):
        p = self.n+self.field(4)
        end = p+self.field(6)
        require(end<=len(self.b), f"{self.path.name}: entry table bounds")
        idx = 1
        used = set()
        while p<end and self.b[p]:
            count, kind = self.b[p:p+2]
            p += 2+(6 if kind==255 else 3 if kind else 0)*count
            require(p<end, f"{self.path.name}: entry bundle bounds")
            if kind:
                used.update(range(idx,idx+count))
            idx += count
        require(p<end and not self.b[p], f"{self.path.name}: entry terminator")
        return used
    def imports(self):
        results = set()
        modtab = self.n+self.field(0x28)
        strtab = self.n+self.field(0x2a)
        module_count = self.field(0x1e)
        mods = [self.string(strtab+self.word(modtab+2*i)) for i in range(module_count)]
        segtab = self.n+self.field(0x22)
        shift = self.field(0x32)
        require(shift<=16, "Bad NE file alignment")
        for i in range(self.field(0x1c)):
            sector,length,flags,_ = struct.unpack_from("<4H",self.b,segtab+8*i)
            require(sector and length, "Expected only stored EHREAD segments")
            limit = (sector<<shift)+length
            require(limit<=len(self.b), "Segment outside file")
            if flags&0x100:
                count = self.word(limit)
                require(limit+2+8*count<=len(self.b), "Relocation table outside file")
                for j in range(count):
                    srctype,target,source,mod,entry = struct.unpack_from("<BBHHH",self.b,limit+2+8*j)
                    require(srctype in (3,5) and source+(4 if srctype==3 else 2)<=length,
                            "Expected far pointer or offset and bounded fixup site")
                    require(target==1 and 1<=mod<=module_count and entry, "Unexpected relocation")
                    results.add((mods[mod-1],entry))
        return results


EXPECTED = {
    "KERNEL": {1,3,5,6,7,15,16,17,23,24,30,47,49,50,91,102,115,132,137,178},
    "GDI": {38,77,80,103},
    "USER": {5,33,50,66,68,179,286,471},
}


def verify(exe, system):
    image = NE(exe)
    require(image.b[image.n+0x36]==2 and image.field(0x3e)<=0x300, "Not a Win3.0-compatible NE")
    require(image.field(0xc)==2 and image.field(0x1c)==2, "Expected real-mode small app")
    require(image.field(0x16)==1 and image.field(0x1a)==image.field(0xe)==2, "Bad initial CS, SS or DGROUP")
    require(image.field(0x10)==1024 and image.field(0x12)==2048, "Unexpected heap or stack")
    require(not image.exports(), "Observation EXE exposes no outward entry points")
    required = {(name,ordnum) for name,ordnums in EXPECTED.items() for ordnum in ordnums}
    seen = image.imports()
    require(seen==required, f"Import change: {sorted(seen^required)}")
    for name,ords in EXPECTED.items():
        lib = NE(system/(name+".EXE"))
        require(lib.string(lib.n+lib.field(0x26))==name, "Wrong stock module")
        require(ords<=lib.exports(), f"{name}: missing ordinals {ords-lib.exports()}")
    print(f"Win16 EHREAD: {len(image.b)} bytes; {len(seen)} exact import targets "
          "present in local stock Windows modules; no Win3 guest launched.")


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=Path)
    parser.add_argument("stock_windows_system", type=Path)
    args = parser.parse_args()
    verify(args.exe,args.stock_windows_system)
