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

Every layer is read at every point, whatever its weight. Changing only the layers, weights or color map keeps the collider, but builds every chunk again, since each chunk's mesh carries its material.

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

The terrain cuts its holes into a copy of its height image, its **ground**; the chunks, the collider and the scatters all read that one image:

```cpp
const TSharedPtr<const FGrayImage> Ground = World.GetSubsystem<MTerrain>()->FindGround(Terrain);
const bool bHole = FTerrainChunks::IsHole(*Ground, Size, {1200.0f, -300.0f});
```

`show areas` outlines every area on the ground: a Clear area's edge, where its falloff ends, and holes.

## Scatter

A **Scatter** places meshes, such as rocks, over the terrain under its entity, the same every run for the same seed:

```cpp
FScatterComponent& Rocks = Field.Add<FScatterComponent>({.Size = {49000.0f, 49000.0f}, .Density = 0.066f, .Seed = 7});
Rocks.Rules.Add({.Kind = EScatterRule::Slope, .Range = {0.0f, 38.0f}, .Factor = {1.0f, 3.0f}});    // none above 38°, 3x on the steepest
Rocks.Rules.Add({.Kind = EScatterRule::Noise, .Range = {0.0f, 1.0f}, .Factor = {0.4f, 1.0f}, .NoiseSize = 3000.0f}); // clumps
Rocks.Meshes.Add({.Mesh = Rock01, .Weight = 3.0f, .MinScale = 1.0f, .MaxScale = 3.0f, .Sink = 2.0f});
```

| Field | Means |
| --- | --- |
| `Size` | the rectangle around the entity that gets meshes, in cm |
| `Falloff` | the outer part of the rectangle where meshes thin out to none, as a fraction of its half size; above 0 rounds it |
| `Density` | meshes per square meter before the rules and areas |
| `Seed` | the same seed places the same meshes |
| `Rules` | each multiplies the density: inside `Range` by a factor from `Factor.X` to `Factor.Y`, outside it by 0 |
| `Meshes` | the kinds placed, by `Weight`; `Sink` sets them into the ground, `bCollides` gives each a hull collider |
| `SizeBias`, `GroundAlignment`, `MaxTilt`, `ShapeVariation` | how sizes spread, how far meshes lean with the slope and at random, how much each axis of their scale varies |

A rule measures the ground's `Slope` in degrees, or a smooth random `Noise` from 0 to 1 that changes over `NoiseSize`. Every Clear area multiplies every scatter's density too: 0 inside it, rising to 1 over its falloff. Hole cells get no meshes.

The terrain's space is cut into square cells that each hold one mesh at the scatter's highest density, rounded down to a power of two in centimeters. Each cell draws its own random numbers from the seed and its place, and keeps a mesh as often as the density there allows. So moving the terrain and the scatter together changes nothing, a change in one place only moves the meshes near it, and a density up to twice as high keeps every mesh and adds more. An area so large that its cells pass four million gets larger cells and fewer meshes than its density asks, with a warning.

The meshes are generated children with their cell as `Key`. A scatter places on its terrain's ground, holes included, so the terrain's subsystem runs first. A game places them as it starts, before the first physics step, and again when a scatter, terrain or area is added or changed later, such as one in a prefab spawned while playing. An editor places them again when a scatter, its terrain or an area changes, and only makes, changes or destroys the meshes whose cell did. The setting `scatter.Density` multiplies every scatter's density, such as `-scatter.Density=5` for five times as many rocks.

| Counter | Shows |
| --- | --- |
| `Scatter.Candidates` | the cells the last scatter tried |
| `Scatter.Placed` | the meshes it placed |
| `Scatter.Touched` | the meshes the last placing made, changed or destroyed |
| `Scatter.Capped` | 1 when the last placing had fewer cells than its density needs |

## Data made from content

Every chunk mesh and holed collider image gets an asset id worked out from what it is made from: the image's pixels, the settings, and the chunk's own holes. A second world with the same terrain, such as the game started from the editor, uses the same data without building it again, and a change gives new ids, so only the chunks it reaches are built again. Each world holds the ids it uses in the loader, and data goes, with its drawn meshes, when the last world that uses it lets go: its terrain changed or removed, or the world closed.

| Counter | Shows |
| --- | --- |
| `Terrain.Chunks` | the chunks of the terrain made last |
| `Terrain.BuildMs` | how long the workers took to build its chunks |

## Inside the terrain

Two subsystems do the work, both in the `PrePhysics` tick group, in games and in the edit world: `MTerrain` makes the ground, then `MScatter` places meshes on it. Neither keeps a copy of the scene; each keeps, per entity, a hash of what it last made it from:

```
MTerrain
└─ Terrains            one per terrain entity
   ├─ Heights          the height image, from the loader, and the hash of its pixels
   ├─ Ground           Heights, or a copy with the holes cut in: what everything below reads
   ├─ Inputs           a hash of the image, Size, HeightRange, ChunkQuads, Friction, material, holes
   ├─ Chunks, Wanted   the chunk meshes shown, and those a running build will show (held in the loader)
   ├─ Collider         the id of Ground when it has holes
   └─ Build, Job       the chunks the workers are building
MScatter
└─ Scatters            one per scatter entity: the hash of what its meshes were placed from
```

A game makes the ground as it starts, before the first physics step, and then only when its change list of Terrain and Area components is not empty. The edit world refreshes every frame; a refresh only hashes, so a terrain that did not change costs a compare:

```
start       MTerrain   Refresh ─▶ Make: holes cut, collider now, chunks to the workers
            MScatter   Refresh ─▶ Place on Ground ─▶ Apply to its children
each frame  MTerrain   FinishBuilds: a build done? meshes to the loader, children point at them
                       Terrain or Area changed? Refresh
            MScatter   Scatter, Terrain or Area changed? Refresh
```

The rest of this section is one technique each.

### Chunks as ordinary meshes

A terrain of 513 by 513 heights with `ChunkQuads` 64 is 8 by 8 chunks. Each is a mesh like any other: one grid of 65 by 65 corners, a lowered copy of its four edges, and one section per level of detail, each with the error it strays from the full grid:

```
chunk mesh                   section  level  cells a side  error
 corners  65 × 65 + 4 × 65    0        0      64           0
 sections ─────────────────▶  1        1      32           how far its surface strays from
                              ...                           the skipped corners, in cm
                              4        4       4
```

`ChunkQuads` is rounded down to a power of two from 4 to 256. A chunk is a generated child with its number as `Key`, row after row; the renderer culls it, picks its level by its error on screen, and draws its shadow, as it does for every mesh.

| Gives | Costs |
| --- | --- |
| no terrain path in the renderer: Outpost's 64 chunks take the mesh pass to 0.79 ms against 0.87 ms for its 149,500-triangle mesh | the full level is the whole grid, 557,000 triangles, flat ground included; 23 MB of video memory against about 5 MB for that mesh |

`show lod` colors each chunk by the level it draws, best seen with an orthographic camera; `show draws` colors each draw. Insights shows `Render.Triangles` and `Render.ShadowTriangles` and times the mesh pass as `GPU.Meshes`, and `r.LodError 0` draws every chunk at its full level, to compare.

### Skirts

Two chunks side by side may draw different levels, so their shared edge can open a gap. Each level hangs a wall from its edges, down to the lowered edge copy, so the gap shows the wall instead of the sky:

```
side view of the edge between two chunks
  A, full level   ─╮╭─╮╭──┐  ┌──────────  B, coarser level
                   ╰╯ ╰╯  │  │
                    skirt │  │ skirt       depth: 2 × the largest error along the edges
                          └  ┘                    + 5% of a cell
```

Two neighbors at any levels differ along their edge by at most the sum of their errors there, so twice the largest is always deep enough, and needs nothing from the neighbors.

| Gives | Costs |
| --- | --- |
| no cracks between chunks at different levels, and each chunk builds alone | 6% more triangles (512 skirt triangles on 8,192 for a 64-cell chunk); skirts are overdrawn, and their stretched texture shows at grazing angles |

`show lod` shows neighbors at different levels; a crack would show the sky between two colors.

### Holed chunks kept at their full level

A Hole area marks every cell whose center lies inside it in a copy of the heights, the ground. A chunk with a hole cell skips that cell's two triangles and its skirt piece, and keeps only its full level:

```
 ┌──┬──┬──┐     chunk without a hole: levels 0 to 4
 │  │▓▓│  │     chunk with one: level 0 only, the ▓ cells left out,
 ├──┼──┼──┤     so the hole's edge never moves as the camera does
```

| Gives | Costs |
| --- | --- |
| a hole's edge never moves or opens a gap | those chunks never draw cheaper |

`show areas` outlines the holes on the ground; `show lod` shows their chunks at level 0 at every distance.

### Chunks built on the workers, collision made at once

`Make` gives each chunk an asset id hashed from what it is made from: the image's pixels, the settings, the chunk's number, its own hole cells and the material. A chunk whose id the loader already has is used as it is; the rest go to the workers, one job item each:

```
game thread                         workers
Make  collider child: height field  Terrain.Build  chunk 0 ─▶ FMeshData
      chunk ids, the missing ones ─▶Terrain.Build  chunk 1 ─▶ FMeshData   ...
...   frames draw no ground yet
FinishBuilds  every chunk built? ─▶ meshes to the loader, chunk children point at them
```

The collider needs only the ground image, so it is made at once, before the first physics step. In an editor the old chunks draw until the new ones are built, and a second world with the same terrain, such as the game started from the editor, finds every chunk in the loader.

| Gives | Costs |
| --- | --- |
| bodies stand on the ground from the first step; Outpost's 64 chunks take 44 ms of wall time, 155–160 ms of work on one thread | the first two or three frames draw no ground; the chunks' CPU copies (31 MB on Outpost) stay for picking |

Insights shows `Terrain.Chunks` (the chunks of the terrain made last), `Terrain.BuildMs` (the build's wall time) and one `Terrain.Build` zone per chunk on the workers.

### Layered material as a branch in the one mesh shader

A material with layers fills its own GPU material slot and one slot after it per layer. The mesh shader blends them only when the material has layers, and every pixel of a draw has the same material, so the whole draw takes the same way:

```
slots      n     the material: LayerCount 2, LayerWeights, ColorMap as its base color image
           n+1   layer 1: BaseColor, Normal, Orm, Tiling
           n+2   layer 2
per pixel  LayerCount 0?  plain material
           else           weights = LayerWeights at the texture coordinate
                          each layer: its 3 images at the coordinate × Tiling, times its weight
                          color, roughness, metalness and occlusion multiply the material's
                          the layers' normal maps tilt the normal
```

| Gives | Costs |
| --- | --- |
| terrain draws in the same multi-draw as every mesh; plain meshes cost the same with the branch compiled in (0.667–0.675 ms against 0.716 ms without, on Outpost's plain ground) | every layer is read at every pixel, whatever its weight: three images each, plus the weights and the color map; a material is 96 bytes, 16 more for every mesh |

No view of its own: `show unlit` shows the blended layers without light, and the `GPU.Meshes` zone times the mesh pass, to compare with the layers taken off.

### Material images by asset, shared

A code-made material, such as a terrain's, names image assets instead of carrying images. Before such a mesh draws, the asset manager decodes each image it names once, on a worker, with its smaller sizes, in sRGB for colors and linear for data, and every mesh that names it shares the one texture:

```
64 chunks ─▶ material: Layer 1 BaseColor = Regolith ─▶ one decode ─▶ one texture, held by every chunk
```

| Gives | Costs |
| --- | --- |
| Outpost's 64 chunks share one 1024×1024 regolith texture instead of 64 copies | a mesh waits to draw until its images are decoded; they stay loaded while the program runs and do not reload when their files change |

`show textures` lists the regolith texture once, however many chunks use it; the `Assets.WaitMeshImages` zone shows a mesh loaded at once waiting for its images.

### Scatter in hashed cells, diffed by key

`FScatterRules::Place` cuts the terrain's space into square cells, each holding one mesh at the scatter's highest density: `100 / sqrt(Density × the most the rules multiply by)` cm, snapped down to a power of two. Every cell seeds its own random numbers from the scatter's seed and its place, and draws them in the same order: a place, a keep number, a kind, a size, a turn, a lean and a shape. It keeps a mesh when the keep number is below the density there times the cell's area:

```
the Rocks above: 0.066 a m², rules up to 3×  ─▶  100 / sqrt(0.198) = 225 cm  ─▶  128 cm cells
 ┌──────┬──────┬──────┐
 │ ·    │      │    · │   cell X, Y: random from hash(Seed, X, Y), key X << 32 | Y
 ├──────┼──────┼──────┤   keep when random < 0.066 × slope × noise × areas × 1.64 m²
 │      │   ·  │      │
 └──────┴──────┴──────┘   384 × 384 = 147,456 cells tried over 490 m
```

`MScatter::Apply` then walks the meshes already placed and the new places, both sorted by key, side by side:

```
old keys  3  5  9         only old  ─▶ destroyed
new keys  3     9  12     only new  ─▶ made
                          both      ─▶ Edit only the transform, mesh or collider that differs
```

| Gives | Costs |
| --- | --- |
| Outpost's 21,000 rocks place in about 45 ms as the game starts, 101,000 in about 180 ms; moving a 5 m area 2 m touched 26 of 1,996 meshes in the test | the count follows the density and is not exact; every cell is worked out again at each frame of a drag; a density change under double keeps every key, at the price of up to 4 times the cells to try; past four million cells the cells grow, with a warning and `Scatter.Capped` |

`show areas` outlines the Clear areas and their falloff. Insights shows `Scatter.Candidates`, `Scatter.Placed`, `Scatter.Touched` and `Scatter.Capped`, and times the `Scatter.Place` zone.

### Sampling the terrain instead of casting rays

A scatter asks the terrain's ground for the height and the slope under each place, with the math that makes the chunks' triangles: each cell of the grid is two triangles split from top right to bottom left, and a point takes the plane of the triangle it lies on:

```
TL ───── TR
│     ╱  │    across + down ≤ 1: the top left triangle
│   ╱    │    else: the bottom right one
│ ╱      │    height and normal: blended across that triangle's three corners
BL ───── BR
```

| Gives | Costs |
| --- | --- |
| no physics world needed, so the editor and a game place the same meshes before the first step: about 0.2 µs a cell, the meshes it makes included | a scatter only rests on a terrain, not on other meshes |

No view of its own: `show colliders` shows the scattered meshes on the ground's height field, and the `Scatter.Place` zone holds the sampling.
