"""textures.py - every Texture's pixels: from its mip data still in memory,
else from its Direct3D copy (the size the Xbox showed it at).

UTexture (UC1): +0xAC TArray<FMipmap> Mips, +0xBC RenderInterface.
FMipmap (0x28 bytes): +0x04 USize, +0x08 VSize, +0x0C UBits/VBits,
  +0x18 the lazy array's file position (negative: never loaded), +0x1C Data,
  +0x20 Num.
RenderInterface: +0x04 CacheId (qword). The Xbox render device keeps a
record per CacheId: +0x00 CacheId, +0x28 the D3D texture, +0x30 width,
+0x34 height, +0x40 D3DFORMAT.
D3D texture: +0x04 Data (physical), +0x0C Format (dims, format, mip
count, log2 sizes), +0x10 Size (linear textures).
"""
import os
import numpy as np
import pixels as px
from uobj import read_object

UFMT = {0: "P8", 1: "RGBA7", 2: "RGB16", 3: "DXT1", 4: "RGB8", 5: "RGBA8", 6: "NODATA",
        7: "DXT3", 8: "DXT5", 9: "L8", 10: "G16", 11: "RRRGGGBBB"}

# Xbox D3DFORMAT: name, decoder kind, swizzled
D3DFMT = {0x00: ("L8", "l8", 1), 0x02: ("A1R5G5B5", "1555", 1), 0x03: ("X1R5G5B5", "1555", 1),
          0x04: ("A4R4G4B4", "4444", 1), 0x05: ("R5G6B5", "565", 1), 0x06: ("A8R8G8B8", "argb", 1),
          0x07: ("X8R8G8B8", "xrgb", 1), 0x0C: ("DXT1", "dxt1", 0), 0x0E: ("DXT3", "dxt3", 0),
          0x0F: ("DXT5", "dxt5", 0), 0x10: ("LIN_A1R5G5B5", "1555", 0), 0x11: ("LIN_R5G6B5", "565", 0),
          0x12: ("LIN_A8R8G8B8", "argb", 0), 0x13: ("LIN_L8", "l8", 0), 0x1E: ("LIN_X8R8G8B8", "xrgb", 0),
          0x28: ("G16", "g16", 1)}

def d3d_records(E):
    """CacheId -> D3D texture address, from the render device's records.

    A Texture's RenderInterface (+0xBC) has its CacheId at +0x04; the device
    record for it keeps the D3D texture at +0x28. A Cubemap's
    CubemapRenderInterface has its CacheId at +0x08, and its record keeps the
    cube texture at +0x2C (DM-Antalus: Antalus_b, 32x32 DXT1, six mips)."""
    s = E.s
    want = {}
    for i, o in E.objects():
        cn = E.cname(o)
        if cn in ("Texture", "Cubemap"):
            ri = s.u32(o + 0xBC)
            if ri and s.ok(ri, 12):
                want.setdefault((s.u32(ri + 4), s.u32(ri + 8)), []).append((o, False))
            if cn == "Cubemap":
                cri = read_object(E, o).get("CubemapRenderInterface") or 0
                if cri and s.ok(cri, 16):
                    want.setdefault((s.u32(cri + 8), s.u32(cri + 12)), []).append((o, True))
    los = np.array(sorted({k[0] for k in want}), dtype=np.uint32)
    found = {}
    for va, n, off in s.r:
        a = np.frombuffer(s.m, dtype="<u4", count=n // 4, offset=off)
        for i in np.nonzero(np.isin(a[:-16], los))[0]:
            key = (int(a[i]), int(a[i + 1]))
            if key not in want:
                continue
            for o, cube in want[key]:
                dt = int(a[i + (11 if cube else 10)])
                # a texture resource whose Format says 2 or 3 dimensions,
                # a cube exactly when a cube was asked for
                if not (s.ok(dt, 20) and (s.u32(dt) & 0x70000) == 0x40000
                        and (s.u32(dt + 12) >> 4) & 15 in (2, 3)):
                    continue
                if bool(s.u32(dt + 12) & 4) != cube:
                    continue
                # a Cubemap keeps the cube texture if it has one
                if o not in found or (cube and not s.u32(found[o] + 12) & 4):
                    found[o] = dt
    return found

def mip_chain_bytes(kind, w, h, mips):
    """Bytes of one face's mip chain, as D3D lays it out."""
    total = 0
    for k in range(max(1, mips)):
        mw, mh = max(1, w >> k), max(1, h >> k)
        if kind.startswith("dxt"):
            total += max(1, (mw + 3) // 4) * max(1, (mh + 3) // 4) * (8 if kind == "dxt1" else 16)
        else:
            total += mw * mh * {"l8": 1, "g16": 2, "565": 2, "1555": 2, "4444": 2}.get(kind, 4)
    return total

CUBE_FACES = ("px", "nx", "py", "ny", "pz", "nz")   # D3DCUBEMAP_FACES order

def d3d_info(s, dt):
    data, fmt, size = s.u32(dt + 4), s.u32(dt + 12), s.u32(dt + 16)
    code = (fmt >> 8) & 0xFF
    mips = (fmt >> 16) & 15
    if size:
        w, h = (size & 0xFFF) + 1, ((size >> 12) & 0xFFF) + 1
        pitch = ((size >> 24) + 1) * 64
    else:
        w, h, pitch = 1 << ((fmt >> 20) & 15), 1 << ((fmt >> 24) & 15), 0
    return dict(addr=0x80000000 | (data & 0x03FFFFFF), code=code, w=w, h=h, mips=mips,
                cube=bool(fmt & 4), pitch=pitch)

def decode(kind, data, w, h, swz, pal=None):
    if kind == "dxt1": return px.dxt(data, w, h, 1)
    if kind == "dxt3": return px.dxt(data, w, h, 3)
    if kind == "dxt5": return px.dxt(data, w, h, 5)
    if kind == "argb": return px.bgra8(data, w, h, swz)
    if kind == "xrgb": return px.x8(data, w, h, swz)
    if kind == "l8":   return px.l8(data, w, h, swz)
    if kind == "g16":  return px.g16(data, w, h, swz)
    if kind in ("565", "1555", "4444"): return px.r16(data, w, h, swz, kind)
    if kind == "p8":   return px.p8(data, w, h, swz, pal)
    return None

UKIND = {3: "dxt1", 7: "dxt3", 8: "dxt5", 5: "argb", 9: "l8", 10: "g16", 0: "p8"}

def palette(E, t):
    s = E.s
    p = s.u32(t + 0x54)                      # Palette (ObjectProperty at +0x54)
    if not p:
        return None
    data, num = s.u32(p + 0x2C), s.i32(p + 0x30)   # UPalette.Colors (TArray<FColor>)
    if not data or not (0 < num <= 256):
        return None
    a = np.frombuffer(s.b(data, num * 4), np.uint8).reshape(-1, 4)[:, [2, 1, 0, 3]]
    out = np.zeros((256, 4), np.uint8); out[:num] = a
    return out

def export(E, out, uswz=None):
    """Write textures/<path>.png (+ .dds for DXT) and return one record per Texture."""
    s = E.s
    tdir = os.path.join(out, "textures")
    os.makedirs(tdir, exist_ok=True)
    d3d = d3d_records(E)
    recs = []
    for i, t in E.objects():
        cn = E.cname(t)
        if cn not in ("Texture", "Cubemap"):
            continue
        path = E.path(t)
        props = read_object(E, t)
        fmt = props.get("Format")
        if isinstance(fmt, str):                   # the enum's name, TEXF_DXT1 and so on
            fmt = {("TEXF_" + v): k for k, v in UFMT.items()}.get(fmt, fmt)
        rec = dict(path=path, cls=cn, format=UFMT.get(fmt, fmt), usize=props.get("USize"),
                   vsize=props.get("VSize"), source=None)
        m, n = s.u32(t + 0xAC), s.i32(t + 0xB0)
        mips = []
        for k in range(max(0, min(n, 16))):
            b = m + 0x28 * k
            mips.append(dict(w=s.u32(b + 4), h=s.u32(b + 8), pos=s.i32(b + 0x18),
                             data=s.u32(b + 0x1C), num=s.i32(b + 0x20)))
        rec["mips"] = [dict(w=x["w"], h=x["h"], file_pos=x["pos"], in_memory=bool(x["data"])) for x in mips]
        img, raw = None, None
        base = os.path.join(tdir, path.replace(":", "_"))
        loaded = [x for x in mips if x["data"] and x["num"] > 0]
        try:
            if loaded and fmt in UKIND:
                top = loaded[0]
                need = px.mip_bytes(fmt, top["w"], top["h"])
                data = s.b(top["data"], need)
                if data:
                    swz = (uswz if uswz is not None else False) if fmt in (5, 9, 10, 0) else False
                    img = decode(UKIND[fmt], data, top["w"], top["h"], swz, palette(E, t) if fmt == 0 else None)
                    rec["source"] = "mips"
                    if fmt in (3, 7, 8):
                        raw = b"".join(s.b(x["data"], px.mip_bytes(fmt, x["w"], x["h"])) or b"" for x in loaded)
                        rec["dds_mips"] = len(loaded)
                    rec["w"], rec["h"] = top["w"], top["h"]
            if img is None and t in d3d:
                inf = d3d_info(s, d3d[t])
                name, kind, swz = D3DFMT.get(inf["code"], ("0x%02X" % inf["code"], None, 0))
                rec["d3d_format"] = name
                if kind and not inf["cube"]:
                    w, h = inf["w"], inf["h"]
                    if kind.startswith("dxt"):
                        need = max(1, (w + 3) // 4) * max(1, (h + 3) // 4) * (8 if kind == "dxt1" else 16)
                    else:
                        need = w * h * {"l8": 1, "g16": 2, "565": 2, "1555": 2, "4444": 2}.get(kind, 4)
                    data = s.b(inf["addr"], need)
                    if data:
                        img = decode(kind, data, w, h, bool(swz))
                        rec["source"] = "d3d"
                        rec["w"], rec["h"] = w, h
                        if kind.startswith("dxt"):
                            total, mw, mh, k = 0, w, h, 0
                            while k < max(1, inf["mips"]) and mw >= 1 and mh >= 1:
                                total += max(1, (mw + 3) // 4) * max(1, (mh + 3) // 4) * (8 if kind == "dxt1" else 16)
                                mw, mh, k = mw // 2, mh // 2, k + 1
                            raw = s.b(inf["addr"], total)
                            rec["dds_mips"] = k
                            fmt = {"dxt1": 3, "dxt3": 7, "dxt5": 8}[kind]
        except Exception as e:                       # a bad record should not stop the rest
            rec["error"] = repr(e)
        if img is None and t in d3d and rec.get("source") is None:
            inf = d3d_info(s, d3d[t])
            name, kind, swz = D3DFMT.get(inf["code"], ("0x%02X" % inf["code"], None, 0))
            if kind and inf["cube"]:
                # Six faces back to back, each a full mip chain padded to
                # 128 bytes (the Xbox cube face alignment).
                try:
                    w, h = inf["w"], inf["h"]
                    step = (mip_chain_bytes(kind, w, h, inf["mips"]) + 127) & ~127
                    rec.update(d3d_format=name, source="d3d_cube", w=w, h=h, faces=[])
                    os.makedirs(os.path.dirname(base) or ".", exist_ok=True)
                    for f, tag in enumerate(CUBE_FACES):
                        data = s.b(inf["addr"] + f * step, mip_chain_bytes(kind, w, h, 1))
                        face = decode(kind, data, w, h, bool(swz)) if data else None
                        if face is None:
                            break
                        px.png(base + "_" + tag + ".png", face)
                        rec["faces"].append(os.path.relpath(base + "_" + tag + ".png", out).replace("\\", "/"))
                except Exception as e:
                    rec["error"] = repr(e)
        if img is not None:
            os.makedirs(os.path.dirname(base) or ".", exist_ok=True)
            px.png(base + ".png", img)
            if fmt == 10 and rec.get("source") == "mips":   # heightmaps: keep all 16 bits
                with open(base + ".r16", "wb") as f:
                    f.write(s.b(loaded[0]["data"], loaded[0]["w"] * loaded[0]["h"] * 2))
                rec["r16"] = os.path.relpath(base + ".r16", out).replace("\\", "/")
            rec["png"] = os.path.relpath(base + ".png", out).replace("\\", "/")
            if raw:
                px.dds(base + ".dds", rec["w"], rec["h"], {3: b"DXT1", 7: b"DXT3", 8: b"DXT5"}[fmt], raw, rec["dds_mips"])
                rec["dds"] = os.path.relpath(base + ".dds", out).replace("\\", "/")
        recs.append(rec)
    return recs
