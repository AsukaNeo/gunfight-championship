"""level.py - the level's BSP, terrain and actors.

ULevel: +0x30 TTransArray<AActor*> Actors (Data, Num, Max, Owner), +0x90 Model.
UModel (UC1, TTransArray = Data, Num, Max, Owner):
  +0x58 Polys, +0x5C Nodes, +0x6C Verts, +0x7C Vectors, +0x8C Points,
  +0x9C Surfs, then TArrays: +0xAC bounds (FBox), +0xB8 LeafHulls,
  +0xC4 Leaves, +0xD0 Lights, +0xDC Sections (0x2C), +0xE8 light map
  textures; +0x118 NumSharedSides, +0x11C NumZones, +0x120 Zones[64] (0x18).
FBspNode (0x68): +0x00 Plane, +0x10 ZoneMask, +0x18 iVertPool, +0x1C iSurf,
  +0x20 iBack, +0x24 iFront, +0x28 iPlane, +0x2C bounding sphere,
  +0x44 iZone[2], +0x46 NumVertices, +0x47 NodeFlags, +0x48 iLeaf[2].
FVert (8): pVertex, iSide.
FBspSurf (0x40): +0x00 Material, +0x04 PolyFlags, +0x08 pBase, +0x0C vNormal,
  +0x10 vTextureU, +0x14 vTextureV, +0x18 iBrushPoly, +0x20 Actor,
  +0x2C Plane, +0x3C LightMapScale.
"""
import json, os, struct
import numpy as np
from uobj import read_object

MAT_LINKS = ("Diffuse", "Material", "Material1", "Material2", "SelfIllumination", "Specular",
             "Opacity", "FallbackMaterial")

def base_texture(E, path_to_obj, path, depth=0):
    """The texture a material draws, for texture sizes (Shader.Diffuse, FinalBlend.Material...)."""
    o = path_to_obj.get(path)
    if o is None or depth > 8:
        return None
    cn = E.cname(o)
    if cn in ("Texture", "Cubemap"):
        return path
    props = read_object(E, o)
    for k in MAT_LINKS:
        v = props.get(k)
        if isinstance(v, str):
            t = base_texture(E, path_to_obj, v, depth + 1)
            if t:
                return t
    return None

def _vec(s, base, i):
    return np.array(struct.unpack("<3f", s.b(base + 12 * i, 12)))

def export_bsp(E, model, out, path_to_obj):
    s = E.s
    nodes, nn = s.u32(model + 0x5C), s.i32(model + 0x60)
    verts = s.u32(model + 0x6C)
    vecs, nvec = s.u32(model + 0x7C), s.i32(model + 0x80)
    pts, npt = s.u32(model + 0x8C), s.i32(model + 0x90)
    surfs, ns = s.u32(model + 0x9C), s.i32(model + 0xA0)
    P = np.frombuffer(s.b(pts, 12 * npt), "<f4").reshape(npt, 3)
    V = np.frombuffer(s.b(vecs, 12 * nvec), "<f4").reshape(nvec, 3)
    surf_recs, tex_size = [], {}
    for k in range(ns):
        b = surfs + 0x40 * k
        mat = s.u32(b)
        mpath = E.path(mat) if mat else None
        rec = dict(material=mpath, poly_flags=s.u32(b + 4), base=P[s.i32(b + 8)].tolist(),
                   normal=V[s.i32(b + 12)].tolist(), texture_u=V[s.i32(b + 16)].tolist(),
                   texture_v=V[s.i32(b + 20)].tolist(), brush_poly=s.i32(b + 24),
                   actor=E.path(s.u32(b + 0x20)) if s.u32(b + 0x20) else None,
                   lightmap_scale=s.f32(b + 0x3C))
        if mpath and mpath not in tex_size:
            t = base_texture(E, path_to_obj, mpath)
            tex_size[mpath] = None
            if t:
                to = path_to_obj[t]
                tp = read_object(E, to)
                tex_size[mpath] = (t, tp.get("USize"), tp.get("VSize"))
        if mpath and tex_size.get(mpath):
            rec["texture"], rec["usize"], rec["vsize"] = tex_size[mpath]
        surf_recs.append(rec)
    polys = []
    lines = [f"# {E.path(model)}: BSP polygons (Unreal units, Z up)\n"]
    vt_lines, v_lines, f_lines = [], [], []
    nv_total = 0
    by_mat = {}
    for i in range(nn):
        b = nodes + 0x68 * i
        nv = s.u8(b + 0x46)
        if nv < 3:
            continue
        vp, isurf = s.i32(b + 0x18), s.i32(b + 0x1C)
        idx = [s.i32(verts + 8 * (vp + k)) for k in range(nv)]
        if not all(0 <= x < npt for x in idx) or not 0 <= isurf < ns:
            continue
        sr = surf_recs[isurf]
        pts_ = P[idx]
        base, tu, tv = np.array(sr["base"]), np.array(sr["texture_u"]), np.array(sr["texture_v"])
        us, vs = (pts_ - base) @ tu, (pts_ - base) @ tv          # in texels
        poly = dict(node=i, surf=isurf, flags=s.u8(b + 0x47), zone=[s.u8(b + 0x44), s.u8(b + 0x45)],
                    points=pts_.tolist(), uv_texels=np.stack([us, vs], 1).tolist())
        polys.append(poly)
        by_mat.setdefault(sr["material"] or "none", []).append((pts_, us, vs, sr))
    for mat, plist in by_mat.items():
        f_lines.append(f"usemtl {mat}\n")
        for pts_, us, vs, sr in plist:
            uw, vh = (sr.get("usize") or 1), (sr.get("vsize") or 1)
            first = nv_total + 1
            for p, u, v in zip(pts_, us, vs):
                v_lines.append("v %.3f %.3f %.3f\n" % tuple(p))
                vt_lines.append("vt %.6f %.6f\n" % (u / uw, 1.0 - v / vh))
                nv_total += 1
            n = len(pts_)
            # faces wound so the right-handed normal matches the surface's
            for k in range(1, n - 1):
                a, b_, c = first, first + k, first + k + 1
                f_lines.append(f"f {a}/{a} {b_}/{b_} {c}/{c}\n")
    with open(os.path.join(out, "bsp.obj"), "w", newline="\n") as f:
        f.writelines(lines + v_lines + vt_lines + f_lines)
    with open(os.path.join(out, "bsp.json"), "w") as f:
        json.dump(dict(model=E.path(model), surfs=surf_recs, polys=polys,
                       num_zones=s.i32(model + 0x11C)), f)
    return len(polys), len(surf_recs)

def terrain_obj(E, hm, tr, fn):
    """Terrain mesh from its G16 heightmap, as UE2 builds it: grid centred on
    the actor, Z = (height - 32768) * TerrainScale.Z / 256. UV = heightmap cell."""
    s = E.s
    m = s.u32(hm + 0xAC)
    w, h, data = s.u32(m + 4), s.u32(m + 8), s.u32(m + 0x1C)
    raw = s.b(data, w * h * 2) if data else None
    loc, sc = tr["Location"], tr["TerrainScale"]
    if raw:
        H = np.frombuffer(raw, "<u2").reshape(h, w).astype(np.float64)
        V = [(loc["X"] + (x - w / 2) * sc["X"], loc["Y"] + (y - h / 2) * sc["Y"],
              loc["Z"] + (H[y, x] - 32768) * sc["Z"] / 256) for y in range(h) for x in range(w)]
        src = "heightmap"
    else:
        # Most maps free the heightmap's pixels once the sectors are built.
        # The TerrainInfo keeps its own world-space copy (ATerrainInfo::Vertices,
        # +0x11D0 in UC1): find the FVector array whose first w*h vertices
        # run from the heightmap's first corner to its last. It can be longer
        # (DOM-ScorchedEarth: 1024 of its own, then 15360 more of a flat grid).
        V, src = None, "TerrainInfo vertices"
        x0, y0 = loc["X"] - w / 2 * sc["X"], loc["Y"] - h / 2 * sc["Y"]
        x1, y1 = x0 + (w - 1) * sc["X"], y0 + (h - 1) * sc["Y"]
        for off in range(0x400, 0x1800, 4):
            d, n = s.u32(tr["_addr"] + off), s.i32(tr["_addr"] + off + 4)
            if n < w * h or n > 1 << 20 or not d or not s.ok(d, w * h * 12):
                continue
            A = np.frombuffer(s.b(d, w * h * 12), "<f4").reshape(w * h, 3).astype(np.float64)
            if (abs(A[0, 0] - x0) < 1 and abs(A[0, 1] - y0) < 1 and
                    abs(A[-1, 0] - x1) < 1 and abs(A[-1, 1] - y1) < 1):
                V = [tuple(r) for r in A]
                break
        if V is None:
            return False
    with open(fn, "w", newline="\n") as f:
        f.write(f"# {tr['name']}: {w}x{h} {tr['TerrainMap']} (from {src})\n")
        for v in V:
            f.write("v %.3f %.3f %.3f\n" % v)
        for y in range(h):
            for x in range(w):
                f.write("vt %.6f %.6f\n" % (x / (w - 1), 1 - y / (h - 1)))
        for y in range(h - 1):
            for x in range(w - 1):
                a = y * w + x + 1; b = a + 1; c = a + w; d_ = c + 1
                f.write(f"f {a}/{a} {b}/{b} {c}/{c}\nf {b}/{b} {d_}/{d_} {c}/{c}\n")
    return True

ACTOR_KEYS = ("Location", "Rotation", "DrawScale", "DrawScale3D", "PrePivot", "StaticMesh", "Skins",
              "Mesh", "Texture", "DrawType", "Style", "bHidden", "Tag", "Event", "Group",
              "LightType", "LightEffect", "LightBrightness", "LightHue", "LightSaturation", "LightRadius",
              "bStatic", "bNoDelete", "bCollideActors", "bBlockActors", "bBlockPlayers", "CollisionRadius",
              "CollisionHeight", "Region")

def export(E, out):
    s = E.s
    ldir = os.path.join(out, "level")
    os.makedirs(ldir, exist_ok=True)
    path_to_obj = {E.path(o): o for i, o in E.objects()}
    levels = [o for i, o in E.objects() if E.cname(o) == "Level" and E.oname(o) == "MyLevel"]
    for lv in levels:
        pkg = E.path(lv).split(".")[0]
        d = os.path.join(ldir, pkg)
        os.makedirs(d, exist_ok=True)
        model = s.u32(lv + 0x90)
        if model:
            npoly, nsurf = export_bsp(E, model, d, path_to_obj)
            print(f"{pkg}: BSP {npoly} polygons, {nsurf} surfaces")
        data, num = s.u32(lv + 0x30), s.i32(lv + 0x34)
        actors = []
        for k in range(max(0, num)):
            a = s.u32(data + 4 * k)
            if not a or not s.ok(a, 0x28):
                continue
            p = read_object(E, a)
            actors.append(dict(name=E.path(a), cls=E.cname(a),
                               **{k2: p[k2] for k2 in ACTOR_KEYS if k2 in p}))
        from dump import jsonable
        with open(os.path.join(d, "actors.json"), "w") as f:
            json.dump(jsonable(actors), f, indent=1)
        print(f"{pkg}: {len(actors)} actors")
        terr = []
        for a in actors:
            if a["cls"] == "TerrainInfo":
                p = jsonable(read_object(E, path_to_obj[a["name"]]))
                keep = {k: v for k, v in p.items() if k in ("Location", "Rotation", "TerrainScale",
                        "TerrainMap", "Layers", "DecoLayers", "DecoLayerOffset", "Inverted",
                        "TerrainSectorSize", "bKCollisionHalfRes", "DrawScale", "DrawScale3D")}
                keep["name"] = a["name"]
                keep["_addr"] = path_to_obj[a["name"]]
                terr.append(keep)
        for k, tr in enumerate(terr):
            hm = path_to_obj.get(tr.get("TerrainMap"))
            if hm and terrain_obj(E, hm, tr, os.path.join(d, f"terrain{k}.obj")):
                tr["obj"] = f"terrain{k}.obj"
            tr.pop("_addr", None)
        with open(os.path.join(d, "terrain.json"), "w") as f:
            json.dump(terr, f, indent=1)
        print(f"{pkg}: {len(terr)} terrain(s)")
