"""staticmeshes.py - every StaticMesh to OBJ, with a JSON index.

UStaticMesh (UC1):
  +0x2C BoundingBox (Min, Max, IsValid)     +0x48 BoundingSphere
  +0x58 TArray<FStaticMeshSection> Sections (20 bytes: u32 unknown, IsStrip u32,
        then u16 FirstIndex, MinVertexIndex, MaxVertexIndex, NumTriangles,
        NumPrimitives)
  +0x64 VertexStream: +0x04 TArray<vertex>, 16 bytes on Xbox: FVector Position
        and a packed normal (x 11 bits, y 11, z 10, signed)
  +0x80 ColorStream, +0x9C AlphaStream (TArray<FColor> at +0x04)
  +0xB8 TArray<FStaticMeshUVStream> UVStreams (0x20 bytes: +0x04 TArray<FVector2D>,
        +0x10 CoordinateIndex)
  +0xC4 IndexBuffer: +0x04 TArray<u16>
  +0xFC Materials (script property: Material, EnableCollision)

UStaticMeshInstance (one per StaticMeshActor, its StaticMeshInstance property):
  +0x38 ColorStream, the placement's baked lighting: TArray<FColor> at +0x04,
        one per mesh vertex. Some are all black: those meshes are meant to be
        lit by the hardware lights at run time (the port's RECOMP_FF_LIGHTING).
"""
import json, os, struct
import numpy as np
from uobj import read_object

def _arr(s, va):
    return s.u32(va), s.i32(va + 4)

def unpack_normals(p):
    x = (p & 0x7FF).astype(np.int32); x = np.where(x >= 1024, x - 2048, x)
    y = ((p >> 11) & 0x7FF).astype(np.int32); y = np.where(y >= 1024, y - 2048, y)
    z = ((p >> 22) & 0x3FF).astype(np.int32); z = np.where(z >= 512, z - 1024, z)
    return np.stack([x / 1023.0, y / 1023.0, z / 511.0], 1)

def read_mesh(E, m):
    s = E.s
    bb = struct.unpack("<6f", s.b(m + 0x2C, 24))
    vdata, vnum = _arr(s, m + 0x68)
    if not vdata or vnum <= 0 or vnum > 200000:
        return None
    raw = s.b(vdata, vnum * 16)
    if raw is None:
        return None
    a = np.frombuffer(raw, np.uint8).reshape(vnum, 16)
    pos = a[:, :12].copy().view("<f4").reshape(vnum, 3)
    nrm = unpack_normals(a[:, 12:16].copy().view("<u4").reshape(vnum))
    lo, hi = np.array(bb[:3]) - 1.0, np.array(bb[3:]) + 1.0
    inside = float(np.mean(np.all((pos >= lo) & (pos <= hi), 1)))
    uvs = []
    ud, un = _arr(s, m + 0xB8)
    for k in range(max(0, min(un, 8))):
        st = ud + 0x20 * k
        d, n = _arr(s, st + 4)
        b = s.b(d, n * 8) if d and n == vnum else None
        uvs.append(np.frombuffer(b, "<f4").reshape(n, 2) if b else None)
    cd, cn = _arr(s, m + 0x84)
    colors = None
    if cd and cn == vnum:
        colors = np.frombuffer(s.b(cd, cn * 4), np.uint8).reshape(cn, 4)[:, [2, 1, 0, 3]]
    idata, inum = _arr(s, m + 0xC8)
    idx = np.frombuffer(s.b(idata, inum * 2), "<u2") if idata and inum > 0 else np.zeros(0, np.uint16)
    secs = []
    sd, sn = _arr(s, m + 0x58)
    for k in range(max(0, min(sn, 256))):
        strip, first, vmin, vmax, ntri, nprim = struct.unpack("<I5H", s.b(sd + 20 * k + 4, 14))
        secs.append(dict(strip=bool(strip), first=first, vmin=vmin, vmax=vmax, triangles=ntri, primitives=nprim))
    return dict(bbox=bb, pos=pos, nrm=nrm, uvs=uvs, colors=colors, idx=idx, sections=secs, inside=inside)

def triangles(sec, idx):
    f, n = sec["first"], sec["primitives"]
    if not sec["strip"]:
        return [tuple(idx[f + 3 * i: f + 3 * i + 3]) for i in range(n) if f + 3 * i + 3 <= len(idx)]
    out = []
    for i in range(n):
        if f + i + 3 > len(idx):
            break
        a, b, c = idx[f + i: f + i + 3]
        if a == b or b == c or a == c:
            continue
        out.append((a, b, c) if i % 2 == 0 else (b, a, c))
    return out

def export(E, out):
    mdir = os.path.join(out, "staticmeshes")
    os.makedirs(mdir, exist_ok=True)
    index = []
    for i, m in E.objects():
        if E.cname(m) != "StaticMesh":
            continue
        path = E.path(m)
        rec = dict(path=path)
        try:
            props = read_object(E, m)
            mats = [x.get("Material") if isinstance(x, dict) else None for x in props.get("Materials", [])]
            rec.update(materials=mats, use_vertex_color=props.get("UseVertexColor"))
            d = read_mesh(E, m)
        except Exception as e:
            rec["error"] = repr(e); index.append(rec); continue
        if not d:
            rec["error"] = "no vertex data in memory"; index.append(rec); continue
        rec.update(bbox=d["bbox"], vertices=len(d["pos"]), uv_streams=len(d["uvs"]),
                   vertex_colors=d["colors"] is not None, sections=d["sections"],
                   inside_bbox=round(d["inside"], 3))
        fn = os.path.join(mdir, path + ".obj")
        with open(fn, "w", newline="\n") as f:
            f.write(f"# {path}  (Unreal units; Z up)\n")
            for p, c in zip(d["pos"], d["colors"] if d["colors"] is not None else [None] * len(d["pos"])):
                if c is None:
                    f.write("v %.4f %.4f %.4f\n" % tuple(p))
                else:
                    f.write("v %.4f %.4f %.4f %.4f %.4f %.4f\n" % (p[0], p[1], p[2], c[0] / 255, c[1] / 255, c[2] / 255))
            uv0 = d["uvs"][0] if d["uvs"] and d["uvs"][0] is not None else None
            if uv0 is not None:
                for u, v in uv0:
                    f.write("vt %.6f %.6f\n" % (u, 1.0 - v))
            for n in d["nrm"]:
                f.write("vn %.4f %.4f %.4f\n" % tuple(n))
            for k, sec in enumerate(d["sections"]):
                mat = mats[k] if k < len(mats) and mats[k] else f"section{k}"
                f.write(f"g section{k}\nusemtl {mat}\n")
                for tri in triangles(sec, d["idx"]):
                    a, b, c = (int(x) + 1 for x in tri)
                    if uv0 is not None:
                        f.write(f"f {a}/{a}/{a} {c}/{c}/{c} {b}/{b}/{b}\n")
                    else:
                        f.write(f"f {a}//{a} {c}//{c} {b}//{b}\n")
        rec["obj"] = os.path.relpath(fn, out).replace("\\", "/")
        if len(d["uvs"]) > 1:
            np.save(os.path.join(mdir, path + ".uv.npy"), np.stack([u for u in d["uvs"] if u is not None]))
        index.append(rec)
    with open(os.path.join(out, "staticmeshes.json"), "w") as f:
        json.dump(index, f, indent=1)
    export_instances(E, out)
    good = sum(1 for r in index if "obj" in r)
    print(f"static meshes: {good} of {len(index)}; vertices inside their box: "
          f"{min([r['inside_bbox'] for r in index if 'obj' in r] or [0])} worst")


def export_instances(E, out):
    """Each StaticMeshActor's baked vertex lighting, as RGBA uint8 .npy."""
    s = E.s
    idir = os.path.join(out, "staticmeshes", "instances")
    os.makedirs(idir, exist_ok=True)
    rows = []
    for i, a in E.objects():
        if E.cname(a) != "StaticMeshActor":
            continue
        try:
            props = read_object(E, a)
        except Exception:
            continue
        name = props.get("StaticMeshInstance")
        inst = E.find(name) if isinstance(name, str) else None
        rec = dict(actor=E.path(a), mesh=props.get("StaticMesh"), instance=name)
        if inst:
            d, n = _arr(s, inst + 0x3C)
            b = s.b(d, n * 4) if d and 0 < n < 200000 else None
            if b:
                c = np.frombuffer(b, np.uint8).reshape(n, 4)[:, [2, 1, 0, 3]]
                fn = os.path.join(idir, E.path(a) + ".npy")
                np.save(fn, c)
                rec.update(vertices=n, colors=os.path.relpath(fn, out).replace("\\", "/"),
                           mean_rgb=round(float(c[:, :3].mean()), 1),
                           all_black=bool(c[:, :3].max() == 0))
        rows.append(rec)
    with open(os.path.join(out, "staticmesh_instances.json"), "w") as f:
        json.dump(rows, f, indent=1)
    got = [r for r in rows if "colors" in r]
    print(f"static mesh instances: {len(got)} of {len(rows)} with baked colours, "
          f"{sum(1 for r in got if r['all_black'])} all black")
