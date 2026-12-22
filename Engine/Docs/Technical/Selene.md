# Selene

Selene draws a mesh in small parts, called **clusters**. The GPU skips each cluster that you cannot see, and uses simpler clusters for what is far away. A mesh then costs what the picture can show of it, and not what it has.

Every mesh that you import uses Selene. You do not make levels of detail. The engine makes them when it cooks the mesh.

## When a mesh gets its clusters

The editor cuts a mesh into clusters in the background, the first time that it reads the mesh and after each change. The mesh draws whole until its clusters are ready. The task shows in the status bar.

When you [share](../Guides/11-SharingAGame.md) a game, its meshes are cooked too. On a build machine, or before you start a game without the editor, cook the models yourself:

```powershell
Binaries\Development\MyGameCLI.exe "asset.cook --selene"
```

This skips the models that are cooked already, and those with Selene off. A mesh with no cooked data still draws, whole, and the log tells you to cook it.

## Turn it off for a mesh

1. Double-click the mesh in the asset browser.
2. In the **Import** section of its tab, turn off **Selene**.

Do this to use levels of detail that you made by hand, or when a [measurement](#what-it-gives-and-what-it-costs) shows that the mesh is faster without it.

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

A part gets simpler when that changes the picture by less than about one pixel. `r.LodError` sets how many pixels. It is the same setting as for other meshes:

| `r.LodError` | Result |
| --- | --- |
| `0` | Always the full shape. Flat parts can still use fewer triangles |
| `1` | The default. Outlines look the same, and fine shading can change a little |
| `2` and more | Fewer triangles, and you can see the changes |

Shadows use the detail of the camera, so a mesh and its shadow have the same shape.

`show lod` gives each cluster the color of its level. `show loderror` shows how many pixels it is away from the full mesh. See [View Modes](Views.md#levels-of-detail).

If the model file has levels made by hand, such as `Rock_LOD1`, Selene uses its own. Yours draw when Selene is off for that mesh, or when `r.Selene` is off.

## What it gives and what it costs

Measured with the scenes of the [Sandbox](../../../Projects/Sandbox/README.md), at 1280 x 720 on an RTX 3050 Laptop, in a Development build. The columns show the same mesh with `r.Selene` off, with clusters but always the full detail (`r.LodError 0`), and with clusters that get simpler (the default).

"Culling" is the time to find what shows. Nothing moves in these scenes, so their [shadows](Shadows.md#what-costs-time) are not drawn again and take under 0.1 ms. The graphics chip runs slower when it has little to do, so times near 1 ms change by up to a quarter from run to run. These tables are older than the [visibility buffer](Renderer.md#how-a-pixel-gets-its-light), which has its own.

**`Selene/Clusters`**: 24 cliffs of 130,000 triangles, close to the camera and in front of each other.

| | Without | Full detail | Default |
| --- | --- | --- | --- |
| Triangles in the picture | 3.17 million | 0.59 million | 0.35 million |
| Whole frame on the GPU | **2.17 ms** | **1.32 ms** | **1.38 ms** |

Here the simpler clusters bring nothing: the time goes into the pixels, not into the triangles.

**`Selene/SmallMeshes`**: 10,000 boulders of 2,000 triangles, most of them only a few pixels large.

| | Without | Full detail | Default |
| --- | --- | --- | --- |
| Triangles in the picture | 20.3 million | 14.1 million | 1.3 million |
| Whole frame on the GPU | **7.54 ms** | **6.05 ms** | **1.32 ms** |

**`Selene/ClusterField`**: copies of a rock with a million triangles, on a square kilometer. Without Selene this scene is far too much for the GPU, so do not turn it off there.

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

- **The mesh is small or simple.** Culling its clusters costs about as much as drawing them. In `Selene/Shapes`, with six meshes near the camera, the frame takes from 0.7 to 1.0 ms with Selene and without it. There is no clear difference.
- **Everything shows, close to the camera.** Then all of the full mesh is drawn, and the tests come on top. In `Shadows/MovingCasters`, with cubes and a ground of a few triangles, the frame takes 2.7 ms with Selene on for every mesh and 2.0 ms without it.
- **The surface is very rough.** The triangles of a cluster then face many ways, so few clusters show only backs. In `Selene/Clusters` this skips one cluster in sixty.

It also takes space. The simpler clusters add about as many triangles as the full mesh has, so the index buffer is twice as large. Each cluster takes 48 bytes, each group 32 bytes and each block 48 bytes. The cooked file of a cliff is 8.0 MB, and was 6.3 MB without simpler clusters. Each cluster that a view could draw needs 24 bytes of room.

Cooking takes longer: about 4 seconds for a mesh with a million triangles.

## Settings

| Setting | Default | Meaning |
| --- | --- | --- |
| `r.Selene` | `true` | `false` draws every mesh whole. Use it to compare |
| `r.MostClusters` | `1048576` | The most clusters that one view has room for, its shadows included |

A mesh that does not fit in that room draws whole, so nothing goes missing. The counter `Render.Clusters.DrawnWhole` shows how many did.

## Counters

| Counter | Meaning |
| --- | --- |
| `Render.Clusters`, `Render.Clusters.Shadows` | Clusters drawn in the picture and in the shadows |
| `Render.Clusters.Outside`, `.FacingAway`, `.Hidden` | Clusters of the camera that were skipped, by reason |
| `Render.Clusters.DrawnWhole` | Meshes drawn whole because there was no room |
| `Render.Clusters.Tested`, `.BlocksTested` | Clusters and blocks that the GPU tested, for all views. A cluster in a skipped block is in no other counter |
| `GPU.Culling.Clusters` | The time to test the clusters. The camera's second test is in `GPU.Meshes.Occlusion` |

## How it works

1. `FMeshClusters::Cut` cuts the mesh when it is cooked. It puts the triangles in the order of their clusters, so each cluster is one range of the index buffer. Then it makes simpler clusters from groups of clusters, again and again, until few are left. See [Clusters with levels](MeshPartition.md#clusters-with-levels). The cooked file keeps a sphere, a cone of directions and the two groups of each cluster.
2. `Cull.slang` tests whole meshes, as for any mesh. For a mesh with clusters it writes **tasks** instead of a draw. A task is up to 64 clusters of one mesh for one view. The simplest clusters come first in the list, so a far mesh needs only the first few of them. A quick search finds how many. A mesh that needs more than two blocks gets tasks of 64 blocks instead. A mesh that needs 16 clusters or fewer, as most far ones do, puts them in a list of **single clusters**.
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

- Opaque meshes only. Materials with holes draw whole.
- A mesh never gets simpler than its last cluster, about 100 triangles. Thousands of meshes that are only a few pixels large still cost that much each.
- The border between two materials of a mesh stays detailed. A mesh with many small materials gets less simple.
- A mesh with levels made by hand and a material with holes gets no simpler clusters. It uses the levels made by hand.
- Only cooked meshes have clusters. For a mesh that your code makes, call `FMeshClusters::Cut` on its data before you give it to the engine.
- A game does not cut meshes itself. **Zip Project** puts the clusters in the zip. If you copy a game by hand, copy `Intermediate/Cooked` too.
