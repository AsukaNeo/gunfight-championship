"""snap.py - read a guest memory snapshot written by src/uc1_dump.c."""
import mmap, os, struct, bisect

KEEP = lambda va: va < 0x04000000 or 0x74000000 <= va < 0x84000000

class Snap:
    def __init__(self, folder):
        self.f = open(os.path.join(folder, "memory.bin"), "rb")
        self.m = mmap.mmap(self.f.fileno(), 0, access=mmap.ACCESS_READ)
        self.r = []
        for ln in open(os.path.join(folder, "regions.txt")):
            va, n, off = (int(x, 16) for x in ln.split())
            if KEEP(va):
                self.r.append((va, n, off))
        self.r.sort()
        self.starts = [x[0] for x in self.r]

    def off(self, va, n=1):
        i = bisect.bisect_right(self.starts, va) - 1
        if i < 0:
            return None
        s, size, off = self.r[i]
        if va + n > s + size:
            return None
        return off + va - s

    def ok(self, va, n=4):
        return va and self.off(va, n) is not None

    def b(self, va, n):
        o = self.off(va, n)
        return None if o is None else self.m[o:o + n]

    def u8(self, va):  o = self.off(va, 1); return None if o is None else self.m[o]
    def u16(self, va): o = self.off(va, 2); return None if o is None else struct.unpack_from("<H", self.m, o)[0]
    def u32(self, va): o = self.off(va, 4); return None if o is None else struct.unpack_from("<I", self.m, o)[0]
    def i32(self, va): o = self.off(va, 4); return None if o is None else struct.unpack_from("<i", self.m, o)[0]
    def f32(self, va): o = self.off(va, 4); return None if o is None else struct.unpack_from("<f", self.m, o)[0]

    def wstr(self, va, maxn=512):
        out = []
        for k in range(maxn):
            c = self.u16(va + 2 * k)
            if not c:
                break
            out.append(chr(c))
        return "".join(out)

    def astr(self, va, maxn=512):
        out = bytearray()
        for k in range(maxn):
            c = self.u8(va + k)
            if not c:
                break
            out.append(c)
        return out.decode("latin-1")
