# uc1dump: assets out of the running game

Reads a map's objects out of a running Gunfight Championship, using the
engine's own object table and reflection, for the UC1 map importer in
Swords to a Gunfight 2. Everything it writes comes from your own copy of
the game: the `dump/` folder stays out of git and is never shipped.

## Take a snapshot

Start the game into a map and press **F8** in the game window, or let a
timer do it:

```powershell
$env:UC1_MAP="DM-Antalus"; $env:UC1_DUMP_AFTER="70"; $env:UC1_DUMP_EXIT="1"; .\build\Release\gunfightchampionship.exe
```

`UC1_DUMP_AFTER` takes one time or several (`40,70,100`, seconds after
start); `UC1_DUMP_EXIT=1` quits after the last one; `UC1_DUMP_DIR` changes
the parent folder (default `dump\` in the working folder). Each snapshot is
`dump\<date-time>\memory.bin` + `regions.txt`: main RAM, the extended VMA
and the contiguous window (about 150 MB), written in half a second while
the dump thread holds the guest CPU, so no game code runs during it.

## Turn it into files

```powershell
py -3 tools\uc1dump\dump.py dump\<date-time> [out folder]
```

Needs Python 3 with numpy; takes about 6 seconds. See `dump.py` for the
list of outputs: `objects.tsv`, `properties.jsonl` (every object's script
properties by name), `materials.json`, `textures.json` + `textures/`
(PNG, DDS for DXT, `.r16` for heightmaps), `staticmeshes/` (OBJ),
`level/<map>/` (BSP, terrain, actors).

## What is and isn't there

- **Textures**: a texture's pixels come from its mip data if still in
  memory, else from its Direct3D copy. The GPU copy is the size the Xbox
  showed (TextureDetail *Lower*: often 128 or 256 where the package has
  512 or 1024). Textures the game never loaded or drew (editor icons,
  unused weapon skins) have no pixels; `textures.json` still lists their
  format, sizes and each mip's file position. On DM-Antalus every texture
  the level uses has pixels. Cubemaps are not decoded yet.
- **Static meshes**: positions, normals, UV0 in the OBJ (all UV streams in
  `.uv.npy`), vertex colours when present, one group per section. Mesh
  materials are empty in UC1; each StaticMeshActor's `Skins` give them.
- **BSP**: polygons from the Model's nodes with each surface's material,
  texture axes and texel UVs (`bsp.json`), UVs normalised by the base
  texture's size in `bsp.obj`.
- **Terrain**: mesh built from the G16 heightmap the way UE2 does, plus
  the layer list (textures, alpha maps, scales) from the TerrainInfo.
- OBJ files are in Unreal units and axes (Z up); faces are wound so their
  right-handed normal points out.

## Layouts

`uobj.py`, `textures.py`, `staticmeshes.py` and `level.py` start with the
native layouts they read (UC1, Xbox v1285): GNames 0x4D74AC,
GObjObjects 0x4E3574, UObject/UStruct/UProperty offsets, FMipmap, the
render device's texture records, UStaticMesh, UModel, FBspNode, FBspSurf.
