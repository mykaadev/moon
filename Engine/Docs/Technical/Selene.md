# Selene

Selene draws a mesh in small parts, called **clusters**. The GPU skips each cluster that you cannot see, and uses simpler clusters for what is far away. A mesh then costs what the picture can show of it, and not what it has.

Selene draws every mesh of the engine: imported ones, [terrain](Terrain.md), and those that your code makes, also while the game runs. There is nothing to turn on, and you never make simpler copies by hand.

## When a mesh gets its clusters

| Mesh | Its clusters are made |
| --- | --- |
| Imported | By the editor in the background, the first time that it reads the mesh and after each change. The task shows in the status bar |
| Imported, but not cooked yet | On the worker that reads it, each time. The mesh appears a little later |
| Piece of a [mesh partition](MeshPartition.md), such as a chunk of terrain | On the worker that builds the piece |
| Given to the engine by your code | When it is drawn for the first time, on the main thread. For a large mesh, call `LMeshClustersLibrary::Cut` in a [job](Jobs.md) first |

When you [share](../Guides/11-SharingAGame.md) a game, its meshes are cooked too. On a build machine, or before you start a game without the editor, cook the models yourself:

```powershell
Binaries\Development\MyGameCLI.exe "asset.cook"
```

This skips the models that are cooked already. It also makes the shaders of [material graphs](Rendering3D.md#make-a-material-from-nodes).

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

Shadows pick their own detail: a mesh may stray from its full shape by about one point of the [shadow map](Shadows.md#how-it-works), which is about as wide as a pixel. Plants that sway in the wind may stray by two. With `0`, shadows have the full shape too.

You can choose other limits for one kind of thing, such as coins or foliage. See [Detail Rules](DetailRules.md).

`show clusterlevels` gives each cluster the color of its level. `show detailerror` shows how many pixels it is away from the full mesh. See [View Modes](Views.md#cluster-levels).

### What counts as a change

Three things make a part stray from its full shape:

- **Its surface moves.** This is the distance between the simpler triangles and the full ones.
- **Its light changes.** A rough rock is almost as flat as a smooth one from a few meters away, but each small facet catches the light another way. The engine measures how much the directions of the surface differ from what is left of them, and how large the triangles are that hide it. So a rough rock keeps its small triangles longer than a smooth wall.
- **Its bones move it another way.** A sleeve can lie flat at rest and bend in a pose. The engine measures how much each corner follows its bones, so the corners at a joint stay longer.

### Leaves and grass

The leaves of a tree do not touch each other, so there is no surface to make simpler. Here the engine leaves out every second leaf and makes the others larger, until they cover the same area. It does so again and again: a far tree has few, large leaves, and looks as full as before. This starts where a leaf is about as wide as a pixel.

It works for all pieces of a mesh that touch nothing else, such as blades of grass. A blade gets wider and not taller, and keeps its bend. You do nothing for it.

If the model file has simpler copies made by hand, such as `Rock_LOD1`, the engine leaves them out.

## Characters

A character that follows bones uses the clusters of its model, so a far one draws with fewer triangles, in the picture and in the shadows. Two things differ from a mesh that stands still:

- All of the character has the same detail, as its nearest point needs it.
- The engine draws or skips it as a whole. The clusters of its back draw too.

The GPU moves the corners of a character into its pose. It moves only those that the simpler clusters use, so a character that is ten times as far away costs only a small part of the work and of the memory. When neither the camera nor a shadow in view shows a character, the GPU does not move its corners at all. You see the numbers with `Render.PosedMeshes` and `Render.PosedCorners` in [Insights](Profiling.md).

A [cloth](Cloth.md) always draws with all its triangles, as nothing is known about its folds before it moves.

## What it gives and what it costs

Selene helps the most when:

- **Meshes are far away.** A mesh with many triangles that is only a few pixels large costs only its simplest clusters.
- **Large meshes are close by.** Most of their clusters are out of view, behind other things, or show their backs.
- **A scene has many copies of a detailed mesh.** The cost grows much slower than the number of triangles in the scene. It does grow: each far mesh still needs at least one cluster.

Three things keep the tests cheap. Blocks of clusters help large meshes close by, where most clusters are out of view. A small or far mesh that shows just one cluster needs no test for its clusters at all. The other small meshes are tested together. Both help scenes with thousands of far meshes, such as fields of grass.

When most time goes into the pixels and not into the triangles, simpler clusters bring little.

Selene helps less, or not at all, when:

- **The mesh is small or simple.** Culling its clusters costs about as much as drawing them. A part of a mesh with up to 128 triangles is one cluster, and draws without the tests for clusters.
- **Everything shows, close to the camera.** Then all of the full mesh is drawn, and the tests come on top.
- **The surface is very rough.** The triangles of a cluster then face many ways, so few clusters show only backs.

It also takes space. The simpler clusters add about as many triangles as the full mesh has, so the index buffer is about twice as large. Each cluster takes 48 bytes, each group 32 bytes and each block 48 bytes. The cooked file of a mesh gets larger too. Each cluster that a view could draw needs 28 bytes of room.

A mesh with more triangles takes longer to cook.

## Settings

| Setting | Default | Meaning |
| --- | --- | --- |
| `r.DetailError` | `1` | How many pixels a mesh may stray from its full shape |
| `r.MostClusters` | `16777216` | The most clusters that one view may keep room for, its shadows included |

A view starts with little room, and gets more when its meshes need it, as long as the graphics card has memory to spare. The engine shares the room between the camera and the shadows, by what each of them used in the frame before. A mesh that does not fit draws whole until there is more room, so nothing goes missing. The counter `Render.Clusters.DrawnWhole` shows how many did.

## Counters

| Counter | Meaning |
| --- | --- |
| `Render.Clusters`, `Render.Clusters.Shadows` | Clusters drawn in the picture and in the shadows |
| `Render.Clusters.Outside`, `.FacingAway`, `.Hidden` | Clusters of the camera that were skipped, by reason |
| `Render.Clusters.DrawnWhole` | Meshes drawn whole because there was no room |
| `Render.Clusters.Tested`, `.BlocksTested` | Clusters and blocks that the GPU tested, for all views. A cluster in a skipped block is in no other counter |
| `GPU.Culling.Clusters` | The time to test the clusters. The camera's second test is in `GPU.Meshes.Occlusion` |

## How it works

1. `LMeshClustersLibrary::Cut` cuts the mesh. It puts the triangles in the order of their clusters, so each cluster is one range of the index buffer. Then it makes simpler clusters from groups of clusters, again and again, until few are left. See [Clusters with levels](MeshPartition.md#clusters-with-levels). The cooked file keeps a sphere, a cone of directions and the two groups of each cluster.
2. `GroupCull.slang` tests [groups of meshes](Renderer.md#how-culling-works), and `Cull.slang` the whole meshes in them, as for any mesh. It writes **tasks** instead of a draw, but for a part of a mesh that is one cluster. A task is up to 64 clusters of one mesh for one view. The simplest clusters come first in the list, so a far mesh needs only the first few of them. A quick search finds how many. A mesh that needs more than two blocks gets tasks of 64 blocks instead. A mesh that needs 16 clusters or fewer, as most far ones do, puts them in a list of **single clusters**. When the search leaves only one cluster that can show, the camera draws it at once. Shadows put just that one in the list.
3. `BlockCull.slang` tests those blocks. A block has a sphere around its clusters, and the largest and the smallest error of their levels. So one test tells that all of them are out of view, hidden, too fine or too simple. Each other block becomes a task of 64 clusters.
4. `ClusterCull.slang` runs one group for each task of clusters, and one for each 64 single clusters, whatever mesh they come from. So no group of the GPU runs almost empty. It first tests if the cluster has the right level: it is good enough, and the next simpler one is not. Then it tests if the cluster shows, and writes one draw for each row of clusters that follow each other.
5. One indirect call draws all of them, for each view and each kind of material. The vertex and pixel shaders are the ones of every other mesh, so all view modes work.

With a perspective camera, steps 2 to 5 run two times, as for whole meshes. The first time draws what the camera saw in the last frame. The second time tests everything against the depth of that, and draws what is new. Each cluster of each placed mesh has its own bit for this, but for one that is drawn at once, so one half of a cliff can be hidden while the other half shows. The first time skips a block when none of its bits is set.

A cluster's cone is tested in the space of its mesh, so it is right for a mesh that is stretched or mirrored.

**Why neighbors share a draw.** A draw for each cluster means many draws. One draw for all clusters needs three corners for each triangle, because corners cannot be shared. A draw for each row of neighbors shares the corners and needs few draws. The engine draws them this way.

**Why far copies share a draw.** A far mesh mostly shows one simple cluster, and many copies of it show the same one. The culling joins such copies into one draw with many instances. So a field of far plants needs few draws, and the picture is the same.

The code is in `LVulkanClustersLibrary`, beside the other passes of the [renderer](Renderer.md).

## Limits

- Each mesh in view needs at least one cluster. Tens of thousands of meshes that are only a few pixels large still cost some time each.
- The border between two materials of a mesh stays detailed. A mesh with many small materials gets less simple.
- These draw without clusters: a part of up to 128 triangles, a mesh whose [round edges](Rendering3D.md) keep their size when it is stretched, and what does not fit in `r.MostClusters`.
- **Zip Project** puts the cooked meshes in the zip. If you copy a game by hand, copy `Intermediate/Cooked` too. Without it the game cuts its meshes each time it loads them.
