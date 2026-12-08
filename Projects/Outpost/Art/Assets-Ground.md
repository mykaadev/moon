# Ground team assets

Triangles are counted in the exported file. Sizes are width x depth x height in meters (Blender X x Y x Z; height is up). Every rock and boulder has its origin at the bottom center; the terrain is centered on the origin; the Earth's origin is its center. All materials are Principled BSDF with metallic 0 and no emission. The terrain and the Earth have one base color image; each rock and boulder has three, baked from its detailed sculpt: base color `T_<Name>`, roughness in green `T_<Name>_MetalRough` (0.81 to 0.91 on bare rock, 0.97 under dust) and a tangent-space normal image `T_<Name>_Normal` of the cracks, pits and grain the game mesh is too coarse to hold.

Each rock and boulder also has `_LOD1` and `_LOD2` nodes: the game mesh collapsed to a half and a quarter of its triangles, on the same images.

| Asset | Triangles | Size (m) | Materials |
| --- | --- | --- | --- |
| Terrain | built by the engine from `TerrainHeight.png` (513 x 513) | 500 x 500 x 23.6 (heights -14.4 to +9.2) | `Regolith.png` 1024x1024, repeats every 8 m, roughness 0.95; the 149,500-triangle mesh is only made for the previews |
| Rock01 | 150 | 0.15 x 0.12 x 0.08 | M_Rock01: T_Rock01 256x256 with roughness and normal images. Angular, dark basalt with pits |
| Rock02 | 230 | 0.24 x 0.25 x 0.16 | M_Rock02: T_Rock02 256x256 with roughness and normal images. Rounded, light breccia, one fresh break |
| Rock03 | 420 | 0.35 x 0.27 x 0.18 | M_Rock03: T_Rock03 512x512 with roughness and normal images. Layered, beds and partings |
| Rock04 | 496 | 0.45 x 0.35 x 0.25 | M_Rock04: T_Rock04 512x512 with roughness and normal images. Split in two pieces, dark basalt |
| Rock05 | 540 | 0.60 x 0.54 x 0.42 | M_Rock05: T_Rock05 512x512 with roughness and normal images. Blocky breccia with clasts |
| Rock06 | 590 | 0.80 x 0.63 x 0.31 | M_Rock06: T_Rock06 512x512 with roughness and normal images. Flat slab |
| Boulder01 | 2,950 | 4.61 x 3.69 x 2.93 | M_Boulder01: T_Boulder01 1024x1024 with roughness and normal images. Blocky, cracked breccia |
| Boulder02 | 2,900 | 3.30 x 2.85 x 1.89 | M_Boulder02: T_Boulder02 1024x1024 with roughness and normal images. Weathered dark basalt, cracks and bands |
| Earth | 3,968 | 2 x 2 x 2 (radius 1) | M_Earth: T_Earth 1024x512 equirectangular, roughness 0.9, no emission. North is +Z in Blender (+Y in the file) |

## Terrain heightmap

`Content/Terrain/TerrainHeight.png`: 513 x 513, 16-bit gray, one sample every 500/512 = 0.977 m, corner samples on the square's corners.

- **Height range: -20.0 m to +12.0 m.** Height = -20 + value / 65535 x 32. Value 0 is -20 m, 65535 is +12 m. The data uses -14.40 to +9.25 m; the flat base area (radius 60 m around the origin) is 0 m.
- **Orientation:** column 0 is the -X edge (Blender), row 0 is the +Y edge (Blender), so the image is a map seen from above with +Y up. In the glTF file that is row 0 at -Z, column 0 at -X; in the engine's axes, rows run along +X and columns along -Y.
- The mesh was built from these same samples and then simplified: it stays within 2 cm of the heightmap on average, and within 17 cm for 99% of its vertices. All 2,048 edge samples are kept, so the edges stay straight and match the heightmap exactly.

## Scripts and previews

- `Art/Blender/Terrain.py`, `Rocks.py` (all six rocks and both boulders, one seed each), `Earth.py`, with shared helpers in `GroundCommon.py`.
- `Art/Blender/GroundCheck.py` re-imports the exported files, prints counts and bounds, and re-renders previews without rebuilding. `GroundLineup.py` renders every rock and boulder together at real scale on the regolith.
- Previews in `Art/Previews/`: one per asset, plus `TerrainGround.png` (standing at the base's edge), `TerrainCloseup.png` (the ground near) and `GroundLineup.png`.
