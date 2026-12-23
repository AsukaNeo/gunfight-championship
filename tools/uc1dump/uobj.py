"""uobj.py - the engine's objects, names and classes in a snapshot.

UC1 (Unreal Championship, Xbox, v1285) addresses:
  GNames       TArray<FNameEntry*> at 0x004D74AC; entry text (ANSI) at +0xC
  GObjObjects  TArray<UObject*>    at 0x004E3574
UObject: +0x04 Index, +0x10 _Linker, +0x14 _LinkerIndex, +0x18 Outer,
         +0x1C ObjectFlags, +0x20 Name, +0x24 Class.
"""
GNAMES = 0x004D74AC
GOBJECTS = 0x004E3574

class Engine:
    def __init__(self, s):
        self.s = s
        self.gn, self.gnn = s.u32(GNAMES), s.u32(GNAMES + 4)
        self.go, self.gon = s.u32(GOBJECTS), s.u32(GOBJECTS + 4)
        self._names = {}
        self._full = {}

    def name(self, i):
        if i in self._names:
            return self._names[i]
        n = None
        if i is not None and 0 <= i < self.gnn:
            e = self.s.u32(self.gn + 4 * i)
            if e:
                n = self.s.astr(e + 12, 256)
        self._names[i] = n
        return n

    def objects(self):
        for i in range(self.gon):
            o = self.s.u32(self.go + 4 * i)
            if o:
                yield i, o

    def oname(self, o):  return self.name(self.s.u32(o + 0x20))
    def outer(self, o):  return self.s.u32(o + 0x18)
    def cls(self, o):    return self.s.u32(o + 0x24)
    def flags(self, o):  return self.s.u32(o + 0x1C)
    def cname(self, o):
        c = self.cls(o)
        return self.oname(c) if c else None

    def path(self, o):
        """Package.Group.Name, as UE writes a full name."""
        if o in self._full:
            return self._full[o]
        parts, x, n = [], o, 0
        while x and n < 16:
            parts.append(self.oname(x) or "?")
            x = self.outer(x); n += 1
        p = ".".join(reversed(parts))
        self._full[o] = p
        return p

    def find(self, path, cname=None):
        for i, o in self.objects():
            if self.path(o) == path and (cname is None or self.cname(o) == cname):
                return o
        return None

# ── Reflection ───────────────────────────────────────────────────────────
# UField:    +0x2C SuperField, +0x30 Next
# UStruct:   +0x40 Children, +0x44 PropertiesSize, +0x64 PropertyLink
# UProperty: +0x38 ArrayDim (u16), +0x3A ElementSize (u16), +0x3C Flags,
#            +0x4C Offset, +0x50 PropertyLinkNext, +0x64 type data
#            (Object/Class: PropertyClass, +0x68 MetaClass; Struct: Struct;
#            Byte: Enum; Bool: BitMask; Array: Inner)
# UEnum:     +0x38 TArray<FName> Names

def _props_of(E, struct):
    """Every property of a class or struct, base class first."""
    s, chain, x = E.s, [], struct
    while x:
        chain.append(x)
        x = s.u32(x + 0x2C)
    out = []
    for c in reversed(chain):
        f = s.u32(c + 0x40)
        while f:
            cn = E.cname(f)
            if cn and cn.endswith("Property"):
                out.append(f)
            f = s.u32(f + 0x30)
    return out

Engine._props_cache = None

def props(E, struct):
    if E._props_cache is None:
        E._props_cache = {}
    if struct not in E._props_cache:
        E._props_cache[struct] = _props_of(E, struct)
    return E._props_cache[struct]

def enum_names(E, enum):
    s = E.s
    data, num = s.u32(enum + 0x38), s.u32(enum + 0x3C)
    if not data or not num or num > 512:
        return []
    return [E.name(s.u32(data + 4 * i)) for i in range(num)]

def read_value(E, p, va, depth=0):
    """One element of property p stored at va, as plain Python data."""
    s, cn = E.s, E.cname(p)
    if cn == "IntProperty":   return s.i32(va)
    if cn == "FloatProperty": return s.f32(va)
    if cn == "BoolProperty":  return bool(s.u32(va) & s.u32(p + 0x64))
    if cn == "ByteProperty":
        v, en = s.u8(va), s.u32(p + 0x64)
        if en:
            names = enum_names(E, en)
            if v is not None and v < len(names):
                return names[v]
        return v
    if cn == "NameProperty":  return E.name(s.u32(va))
    if cn == "StrProperty":
        data, num = s.u32(va), s.i32(va + 4)
        if not data or not num or num < 0 or num > 4096:
            return ""
        return s.wstr(data, num)
    if cn in ("ObjectProperty", "ClassProperty"):
        o = s.u32(va)
        return E.path(o) if o and s.ok(o, 0x28) else None
    if cn == "StructProperty":
        st = s.u32(p + 0x64)
        if depth > 6:
            return None
        return {E.oname(q): read_prop(E, q, va, depth + 1) for q in props(E, st)}
    if cn == "ArrayProperty":
        inner, data, num = s.u32(p + 0x64), s.u32(va), s.i32(va + 4)
        if not data or not num or num < 0 or num > 100000:
            return []
        es = s.u16(inner + 0x3A)
        return [read_value(E, inner, data + i * es, depth + 1) for i in range(num)]
    return None

def read_prop(E, p, base, depth=0):
    s = E.s
    dim, es, off = s.u16(p + 0x38), s.u16(p + 0x3A), s.u32(p + 0x4C)
    if dim == 1:
        return read_value(E, p, base + off, depth)
    return [read_value(E, p, base + off + i * es, depth) for i in range(dim)]

def read_object(E, o):
    """Every script-visible property of object o, by name."""
    c = E.cls(o)
    return {E.oname(p): read_prop(E, p, o) for p in props(E, c)}
