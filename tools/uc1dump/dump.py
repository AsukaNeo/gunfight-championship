"""dump.py - turn a snapshot from the game (F8 / UC1_DUMP_AFTER) into files.

    py -3 tools/uc1dump/dump.py dump/<snapshot> [out folder]

Writes, into <out> (default <snapshot>/out):
  objects.tsv        index, address, class, full name, flags: every object
  properties.jsonl   every non-script object's properties, by name, one per line
  materials.json     every other Material (Shader, Combiner, FinalBlend...), with
                     its properties and the texture it finally draws
  textures.json      every Texture: format, sizes, mips, where its pixels came from
  textures/          <full name>.png (and .dds for DXT, with all its mips)
  staticmeshes/      <full name>.obj (+ .uv.npy with every UV stream) and
                     staticmeshes.json (bounds, sections, materials)
  level/<map>/       bsp.obj + bsp.json (polygons, surfaces, texture axes),
                     terrain<n>.obj + terrain.json, actors.json (placement)
Needs numpy.
"""
import json, os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from snap import Snap
from uobj import Engine, read_object

SCRIPT = {"Class", "Function", "State", "Enum", "Struct", "Const", "Package", "LinkerLoad",
          "TextBuffer", "ScriptStruct"}

def jsonable(v):
    if isinstance(v, float):
        return v if v == v and abs(v) != float("inf") else str(v)
    if isinstance(v, dict):
        return {k: jsonable(x) for k, x in v.items()}
    if isinstance(v, list):
        return [jsonable(x) for x in v]
    return v

def main():
    snap = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(snap, "out")
    os.makedirs(out, exist_ok=True)
    t0 = time.time()
    E = Engine(Snap(snap))
    print(f"{E.gon} object slots, {E.gnn} names")

    with open(os.path.join(out, "objects.tsv"), "w", encoding="utf-8", newline="\n") as f:
        f.write("index\taddress\tclass\tname\tflags\n")
        for i, o in E.objects():
            f.write(f"{i}\t{o:08X}\t{E.cname(o)}\t{E.path(o)}\t{E.flags(o):08X}\n")

    n = 0
    with open(os.path.join(out, "properties.jsonl"), "w", encoding="utf-8", newline="\n") as f:
        for i, o in E.objects():
            cn = E.cname(o)
            if not cn or cn in SCRIPT or cn.endswith("Property"):
                continue
            try:
                props = read_object(E, o)
            except Exception as e:
                props = {"__error": repr(e)}
            for k in ("ObjectInternal", "Outer", "Name", "Class", "ObjectFlags"):
                props.pop(k, None)
            f.write(json.dumps({"name": E.path(o), "class": cn, "props": jsonable(props)},
                               ensure_ascii=False) + "\n")
            n += 1
    print(f"properties: {n} objects ({time.time() - t0:.0f} s)")

    import textures
    recs = textures.export(E, out)
    with open(os.path.join(out, "textures.json"), "w", encoding="utf-8") as f:
        json.dump(recs, f, indent=1)
    print(f"textures: {sum(1 for r in recs if r.get('png'))} of {len(recs)} with pixels ({time.time() - t0:.0f} s)")

    # Materials other than textures (Shader, Combiner, FinalBlend, TexPanner...):
    # their properties and the texture each one finally draws.
    from level import base_texture
    path_to_obj = {E.path(o): o for i, o in E.objects()}
    def is_material(c):
        n = 0
        while c and n < 12:
            if E.oname(c) == "Material":
                return True
            c = E.s.u32(c + 0x2C); n += 1
        return False
    mats = []
    for i, o in E.objects():
        cn = E.cname(o)
        if cn in ("Texture", "Cubemap") or not is_material(E.cls(o)):
            continue
        props = read_object(E, o)
        for k in ("ObjectInternal", "Outer", "Name", "Class", "ObjectFlags", "bDeleteMe"):
            props.pop(k, None)
        mats.append(dict(name=E.path(o), cls=cn, base_texture=base_texture(E, path_to_obj, E.path(o)),
                         props=jsonable(props)))
    with open(os.path.join(out, "materials.json"), "w", encoding="utf-8") as f:
        json.dump(mats, f, indent=1)
    print(f"materials: {len(mats)} ({sum(1 for m in mats if m['base_texture'])} reach a texture)")

    for mod in ("staticmeshes", "level"):
        try:
            m = __import__(mod)
        except ImportError:
            continue
        m.export(E, out)
        print(f"{mod} done ({time.time() - t0:.0f} s)")

if __name__ == "__main__":
    main()
