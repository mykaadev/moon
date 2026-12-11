# Ground assets

Sizes are width × depth × height in meters, and triangles are those of the full mesh.

## Rocks and boulders

| Asset | Size | Triangles | Image | Look |
| --- | --- | --- | --- | --- |
| Rock01 | 0.15 × 0.12 × 0.08 | 150 | 256 × 256 | Angular dark basalt with pits |
| Rock02 | 0.24 × 0.25 × 0.16 | 230 | 256 × 256 | Round light breccia with one fresh break |
| Rock03 | 0.35 × 0.27 × 0.18 | 420 | 512 × 512 | Layers |
| Rock04 | 0.45 × 0.35 × 0.25 | 496 | 512 × 512 | Dark basalt in two pieces |
| Rock05 | 0.60 × 0.54 × 0.42 | 540 | 512 × 512 | Breccia block with clasts |
| Rock06 | 0.80 × 0.63 × 0.31 | 590 | 512 × 512 | Flat slab |
| Boulder01 | 4.61 × 3.69 × 2.93 | 2,950 | 1024 × 1024 | Breccia block with cracks |
| Boulder02 | 3.30 × 2.85 × 1.89 | 2,900 | 1024 × 1024 | Old dark basalt with cracks and bands |

| Property | Value |
| --- | --- |
| Origin | The center of the bottom |
| Material | `M_<Name>`, roughness 0.92, metallic 0, no emission |
| Images | `T_<Name>` for the base color, `T_<Name>_Normal` for the normals |
| Levels of detail | `_LOD1` has 1/2 of the triangles, `_LOD2` has 1/4 |
| Collision | Boulders collide on their own mesh. Rocks have none |

## Earth

| Property | Value |
| --- | --- |
| Size | 2 × 2 × 2, a radius of 1 |
| Triangles | 3,968 |
| Origin | The center |
| Material | `M_Earth`, roughness 0.9, metallic 0, no emission |
| Image | `T_Earth`, 1024 × 512, equirectangular |
| North | +Z in Blender, +Y in the file |
| Collision | None |

## Terrain

The engine makes the terrain from a height image.

| Property | Value |
| --- | --- |
| Size | 500 × 500 × 23.6 |
| Material | Roughness 0.95, metallic 0, no emission |
| Base color image | `Content/Terrain/Regolith.png`, 1024 × 1024, repeats each 8 m |
| Mesh for the previews | 149,500 triangles |
| Collision | A height field that the engine makes |

### Height image

| Property | Value |
| --- | --- |
| File | `Content/Terrain/TerrainHeight.png` |
| Size | 513 × 513, 16-bit gray |
| Distance between samples | 500/512 = 0.977 m. The corner samples are on the corners of the terrain |
| Value 0 | -20.0 m |
| Value 65535 | +12.0 m |
| Height from a value | -20 + value / 65535 × 32 |
| Heights in use | -14.40 to +9.25 m |
| Flat area for the base | A radius of 60 m around the origin, at 0 m |

| Axes | Column 0 | Row 0 |
| --- | --- | --- |
| Blender | The -X edge | The +Y edge |
| glTF file | The -X edge | The -Z edge |

In the engine, rows go along +X, and columns go along -Y.

The mesh for the previews keeps all 2,048 samples at the edges. It is within 2 cm of the height image on average, and within 17 cm for 99% of its vertices.

## Scripts

| File in `Art/Blender` | Use |
| --- | --- |
| `Terrain.py` | Makes the terrain |
| `Rocks.py` | Makes the rocks and boulders, with one seed for each |
| `Earth.py` | Makes the Earth |
| `GroundCommon.py` | Code that these scripts share |
| `GroundCheck.py` | Reads the exported files, prints their numbers, and renders the previews |
| `GroundLineup.py` | Renders all rocks and boulders together |

The previews are in `Art/Previews`. `TerrainGround.png`, `TerrainCloseup.png` and `GroundLineup.png` show the ground.
