# Selene

Selene draws a mesh in small parts, called **clusters**. The GPU skips each cluster that you cannot see, and uses simpler clusters for what is far away. A mesh then costs what the picture can show of it, and not what it has.

Selene draws every mesh of the engine: imported ones, [terrain](Terrain.md), and those that your code makes, also while the game runs. There is nothing to turn on, and you never make simpler copies by hand.

## When a mesh gets its clusters

| Mesh | Its clusters are made |
| --- | --- |
| Imported | By the editor in the background, the first time that it reads the mesh and after each change. The task shows in the status bar |
| Imported, but not cooked yet | On the worker that reads it, each time. The mesh appears a little later |
| Piece of a [mesh partition](MeshPartition.md), such as a chunk of terrain | On the worker that builds the piece |
| Given to the engine by your code | When it is drawn for the first time, on the main thread. For a large mesh, call `FMeshClusters::Cut` in a [job](Jobs.md) first |

When you [share](../Guides/11-SharingAGame.md) a game, its meshes are cooked too. On a build machine, or before you start a game without the editor, cook the models yourself:

```powershell
Binaries\Development\MyGameCLI.exe "asset.cook"
```

This skips the models that are cooked already.

## What the engine skips

A cluster has up to 128 triangles that lie together. For each one the GPU asks:

| Question | If yes |
| --- | --- |
| Is it outside of the view? | Skipped |
| Do all its triangles show their backs? | Skipped |
| Is it behind other things? | Skipped. Perspective cameras only |

The shadows ask the first two questions too. "Outside" then means that the cluster touches no [part of the shadow map](Shadows.md#how-it-works) that is drawn in this frame. They ask the second one only for a **closed** mesh, one without holes in its surface, because the back of an open mesh casts a shadow too. The engine finds this out when it cooks the mesh.

A mesh with thousands of clusters would take long to ask them all. So the engine first asks for **blocks** of 64 clusters that lie together. When a block does not show, all its clusters are skipped at once.

`show clusters` shows the clusters, and `show clusterblocks` the blocks. `show clustercull` shows which clusters are skipped, and why. See [View Modes](Views.md#clusters-and-cluster-culling).

## How detail changes with distance

The engine makes simpler versions of small parts of the mesh, not of the whole mesh. So the near side of a cliff can have all its triangles while its far side has few.

A part gets simpler when that changes the picture by less than about one pixel. `r.DetailError` sets how many pixels:

| `r.DetailError` | Result |
| --- | --- |
| `0` | Always the full shape. Flat parts can still use fewer triangles |
| `1` | The default. Outlines look the same, and fine shading can change a little |
| `2` and more | Fewer triangles, and you can see the changes |

Shadows use the detail of the camera, so a mesh and its shadow have the same shape.

`show clusterlevels` gives each cluster the color of its level. `show detailerror` shows how many pixels it is away from the full mesh. See [View Modes](Views.md#cluster-levels).

### What counts as a change

Two things make a part stray from its full shape:

- **Its surface moves.** This is the distance between the simpler triangles and the full ones.
- **Its light changes.** A rough rock is almost as flat as a smooth one from a few meters away, but each small facet catches the light another way. The engine measures how much the directions of the surface differ from what is left of them, and how large the triangles are that hide it. So a rough rock keeps its small triangles longer than a smooth wall.

If the model file has simpler copies made by hand, such as `Rock_LOD1`, the engine leaves them out.

## What it gives and what it costs

Measured with the scenes of the [Sandbox](../../../Projects/Sandbox/README.md), at 1280 x 720 on an RTX 3050 Laptop, in a Development build. The columns show the same mesh drawn whole, as the engine could do before Selene drew every mesh, with clusters but always the full detail (`r.DetailError 0`), and with clusters that get simpler (the default).

"Culling" is the time to find what shows. Nothing moves in these scenes, so their [shadows](Shadows.md#what-costs-time) are not drawn again and take under 0.1 ms. The graphics chip runs slower when it has little to do, so times near 1 ms change by up to a quarter from run to run. These tables are older than the [visibility buffer](Renderer.md#how-a-pixel-gets-its-light), which has its own. They are also older than the rule that a rough surface keeps its small triangles longer. With it, the default draws 0.48 million triangles in `Clusters` and 1.25 million in `GiantRocks`. The count in `SmallMeshes` stays the same. The times have not been measured again on a quiet computer.

**`Selene/Clusters`**: 24 cliffs of 130,000 triangles, close to the camera and in front of each other.

| | Whole | Full detail | Default |
| --- | --- | --- | --- |
| Triangles in the picture | 3.17 million | 0.59 million | 0.35 million |
| Whole frame on the GPU | **2.17 ms** | **1.32 ms** | **1.38 ms** |

Here the simpler clusters bring nothing: the time goes into the pixels, not into the triangles.

**`Selene/SmallMeshes`**: 10,000 boulders of 2,000 triangles, most of them only a few pixels large.

| | Whole | Full detail | Default |
| --- | --- | --- | --- |
| Triangles in the picture | 20.3 million | 14.1 million | 1.3 million |
| Whole frame on the GPU | **7.54 ms** | **6.05 ms** | **1.32 ms** |

**`Selene/ClusterField`**: copies of a rock with a million triangles, on a square kilometer. Drawn whole, this scene is far too much for the GPU.

| Copies | Triangles in the scene | Triangles in the picture | Culling | Whole frame on the GPU |
| --- | --- | --- | --- | --- |
| 250 | 250 million | 0.10 million | 0.06 ms | 0.82 ms |
| 1,000 | 1 billion | 0.22 million | 0.06 ms | 0.81 ms |
| 4,000 | 4 billion | 0.70 million | 0.09 ms | 1.31 ms |
| 16,000 | 16 billion | 2.59 million | 0.36 ms | 3.36 ms |
| 40,000 | 40 billion | 6.08 million | 0.81 ms | 6.92 ms |

The cost grows much slower than the scene, but it does grow. Each far rock still needs at least one cluster of about 100 triangles, and each one is tested on its own.

**`Selene/GiantRocks`**: 64 of the same rocks, five times as large, with the camera between them. The frame takes 1.17 ms for 0.41 million triangles in the picture.

Two things keep the tests cheap. Each was measured on its own when it was made, as the whole frame on the GPU, before shadows had pages:

| | `GiantRocks` | `SmallMeshes` | 40,000 copies in `ClusterField` |
| --- | --- | --- | --- |
| Each cluster and each mesh alone | 1.67 ms | 1.58 ms | 11.4 ms |
| Blocks of clusters first | 1.28 ms | 1.57 ms | 8.63 ms |
| And small meshes tested together | 1.31 ms | 1.19 ms | 7.63 ms |

Blocks help large meshes close by, where most clusters are out of view. Testing small meshes together helps scenes with thousands of far meshes. The first step in `ClusterField` is mostly a better rock: its seams were closed at the same time, so its far copies use fewer triangles.

Selene helps less, or not at all, when:

- **The mesh is small or simple.** Culling its clusters costs about as much as drawing them. In `Selene/Shapes`, with six meshes near the camera, the frame takes from 0.7 to 1.0 ms with clusters and without them. There is no clear difference. A part of a mesh with up to 128 triangles is one cluster, and draws without the tests for clusters.
- **Everything shows, close to the camera.** Then all of the full mesh is drawn, and the tests come on top. See `Shadows/MovingCasters` for such a scene.
- **The surface is very rough.** The triangles of a cluster then face many ways, so few clusters show only backs. In `Selene/Clusters` this skips one cluster in sixty.

It also takes space. The simpler clusters add about as many triangles as the full mesh has, so the index buffer is twice as large. Each cluster takes 48 bytes, each group 32 bytes and each block 48 bytes. The cooked file of a cliff is 8.0 MB, and was 6.3 MB without simpler clusters. Each cluster that a view could draw needs 24 bytes of room.

Cooking takes longer: about 4 seconds for a mesh with a million triangles.

## Settings

| Setting | Default | Meaning |
| --- | --- | --- |
| `r.DetailError` | `1` | How many pixels a mesh may stray from its full shape |
| `r.MostClusters` | `1048576` | The most clusters that one view has room for, its shadows included |

The engine shares this room between the camera and the shadows, by what each of them used in the frame before. A mesh that does not fit in that room draws whole, so nothing goes missing. The counter `Render.Clusters.DrawnWhole` shows how many did.

## Counters

| Counter | Meaning |
| --- | --- |
| `Render.Clusters`, `Render.Clusters.Shadows` | Clusters drawn in the picture and in the shadows |
| `Render.Clusters.Outside`, `.FacingAway`, `.Hidden` | Clusters of the camera that were skipped, by reason |
| `Render.Clusters.DrawnWhole` | Meshes drawn whole because there was no room |
| `Render.Clusters.Tested`, `.BlocksTested` | Clusters and blocks that the GPU tested, for all views. A cluster in a skipped block is in no other counter |
| `GPU.Culling.Clusters` | The time to test the clusters. The camera's second test is in `GPU.Meshes.Occlusion` |

## How it works

1. `FMeshClusters::Cut` cuts the mesh. It puts the triangles in the order of their clusters, so each cluster is one range of the index buffer. Then it makes simpler clusters from groups of clusters, again and again, until few are left. See [Clusters with levels](MeshPartition.md#clusters-with-levels). The cooked file keeps a sphere, a cone of directions and the two groups of each cluster.
2. `Cull.slang` tests whole meshes, as for any mesh. It writes **tasks** instead of a draw, but for a part of a mesh that is one cluster. A task is up to 64 clusters of one mesh for one view. The simplest clusters come first in the list, so a far mesh needs only the first few of them. A quick search finds how many. A mesh that needs more than two blocks gets tasks of 64 blocks instead. A mesh that needs 16 clusters or fewer, as most far ones do, puts them in a list of **single clusters**.
3. `BlockCull.slang` tests those blocks. A block has a sphere around its clusters, and the largest and the smallest error of their levels. So one test tells that all of them are out of view, hidden, too fine or too simple. Each other block becomes a task of 64 clusters.
4. `ClusterCull.slang` runs one group for each task of clusters, and one for each 64 single clusters, whatever mesh they come from. So no group of the GPU runs almost empty. It first tests if the cluster has the right level: it is good enough, and the next simpler one is not. Then it tests if the cluster shows, and writes one draw for each row of clusters that follow each other.
5. One indirect call draws all of them, for each view and each kind of material. The vertex and pixel shaders are the ones of every other mesh, so all view modes work.

With a perspective camera, steps 2 to 5 run two times, as for whole meshes. The first time draws what the camera saw in the last frame. The second time tests everything against the depth of that, and draws what is new. Each cluster of each placed mesh has its own bit for this, so one half of a cliff can be hidden while the other half shows. The first time skips a block when none of its bits is set.

A cluster's cone is tested in the space of its mesh, so it is right for a mesh that is stretched or mirrored.

**Why neighbors share a draw.** Three ways to draw the visible clusters were measured, on the shadows of `Selene/Clusters` at full detail, when these were still drawn whole in each frame. Without clusters they take 2.25 ms:

| Way | Shadows |
| --- | --- |
| A draw for each cluster, with shared corners | 1.95 ms |
| One draw for all clusters, with three corners for each triangle | 1.77 ms |
| A draw for each row of neighbors, with shared corners | **1.48 ms** |

The code is in `FVulkanClusters`, beside the other passes of the [renderer](Renderer.md).

## Limits

- A mesh never gets simpler than its last cluster, about 100 triangles. Thousands of meshes that are only a few pixels large still cost that much each.
- The border between two materials of a mesh stays detailed. A mesh with many small materials gets less simple.
- These draw without clusters: a part of up to 128 triangles, a mesh whose [round edges](Rendering3D.md) keep their size when it is stretched, and what does not fit in `r.MostClusters`.
- **Zip Project** puts the cooked meshes in the zip. If you copy a game by hand, copy `Intermediate/Cooked` too. Without it the game cuts its meshes each time it loads them.
