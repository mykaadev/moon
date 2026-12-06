# Terrain

A **Terrain** turns a 16-bit grayscale height image into ground that draws and collides. It lives in its own module, `Terrain`, which every game and the editor have.

```cpp
const MEntity Ground = World.CreateEntity("Ground");
Ground.Add<FTransformComponent>();
Ground.Add<FTerrainComponent>({.Heights = HeightImage, .Size = {50000.0f, 50000.0f}, .HeightRange = {-2000.0f, 1200.0f}});
```

| Field | Means |
| --- | --- |
| `Heights` | the image: its top row is the back edge (-X), its left column the right edge (+Y); best 2^n + 1 pixels a side, such as 513 |
| `Size` | how far it reaches along X and Y, in cm, centered on the entity |
| `HeightRange` | the heights of black (X) and white (Y), in cm from the entity |
| `ChunkQuads` | cells along a chunk's side, a power of two (64) |
| `Friction` | how much the ground holds what slides on it (0.8) |
| `Layers` | up to four surfaces blended over the ground (see below); none draws plain white |
| `LayerWeights` | an image stretched over the whole terrain whose red, green, blue and alpha weigh layers 1 to 4; empty weighs them equally |
| `ColorMap` | a color image stretched over the whole terrain that tints it, for color that changes over large distances |

The ground is made as **generated children**, never saved or copied: one per chunk, each a Static Mesh, and one `Collision` child with a height field collider. A game makes it as it starts, the collider at once so bodies stand on it from the first step, the chunks on the workers (`Terrain.Build` in Insights), so the first frames may draw no ground. An editor makes it again when the terrain or one of its holes changes; the old chunks draw until the new ones are built.

## Chunks and levels of detail

Each chunk is an ordinary mesh with levels of detail down to 4 cells a side. They share one set of corners, and each level hangs a **skirt** from the chunk's edges, deep enough to hide the gap to a neighbor drawn at any level, so chunks need nothing from each other. The renderer picks each chunk's level by its error on screen, as it does for every mesh ([Rendering in 3D](Rendering3D.md), `show lod`).

A height image whose cells do not divide into whole chunks repeats its last row and column, with a warning.

## Layers

Each layer is a surface, such as sand or rock, read from image assets that repeat `Tiling` times across the whole terrain:

```cpp
Terrain.Layers.Add({.BaseColor = Regolith, .Orm = RegolithOrm, .Tiling = 62.5f}); // one repeat every 8 m on 500 m
Terrain.Layers.Add({.BaseColor = Rock, .Normal = RockNormal, .Tiling = 125.0f});
Terrain.LayerWeights = Splat;                                                      // red: regolith, green: rock
```

| Layer field | Means |
| --- | --- |
| `BaseColor` | the color image; empty for white |
| `Normal` | the normal map; empty for flat |
| `Orm` | ambient occlusion in red, roughness in green, metalness in blue; empty for fully rough, unoccluded, not metal |
| `Tiling` | how many times the images repeat across the terrain |

Every layer is read at every point, whatever its weight. Changing only the layers, weights or color map gives the chunks the new material without building their shapes again.

## Areas and holes

An **Area** is a flat circle around its entity, stretched along the entity's forward axis by `Length` into a strip with round ends.

```cpp
const MEntity CaveMouth = World.CreateEntity("Cave Mouth");
CaveMouth.Add<FTransformComponent>().Local.Location = {1200.0f, -300.0f, 0.0f};
CaveMouth.Add<FAreaComponent>({.Radius = 800.0f, .Use = EAreaUse::Hole});
CaveMouth.SetParent(Ground);
```

| Use | Does |
| --- | --- |
| `Clear` | keeps scatters out, thinning them over `Falloff` past its edge |
| `Hole` | under a terrain: cuts away the cells whose centers lie inside, in the mesh and the collider |

Holes have the cells' square edges; put a rim mesh over them. A chunk with a hole keeps its full level of detail.

## Data made from content

Every chunk mesh and holed collider image gets an asset id worked out from what it is made from: the image's pixels, the settings, and the chunk's own holes. A second world with the same terrain, such as the game started from the editor, uses the same data without building it again, and a change gives new ids, so only the chunks it reaches are built again. Data no terrain uses anymore is removed from the loader, and its drawn meshes freed.

| Counter | Shows |
| --- | --- |
| `Terrain.Chunks` | the chunks of the terrain made last |
| `Terrain.BuildMs` | how long the workers took to build its chunks |
