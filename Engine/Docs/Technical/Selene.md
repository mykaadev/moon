# Selene

Selene draws a mesh in small parts, called **clusters**. The GPU skips each cluster that you cannot see. A cliff of 130,000 triangles then costs only what shows of it.

Use Selene for meshes with many triangles: rocks, cliffs, statues, buildings. The mesh looks the same with it and without it.

## Turn it on

1. Double-click the mesh in the asset browser.
2. In the **Import** section of its tab, turn on **Selene**.

The editor cuts the mesh in the background. It shows the new version when it is ready.

In a script or on a build machine, cook the models:

```powershell
Binaries\Development\MyGameCLI.exe "asset.cook --selene"
```

This cooks only the models with Selene on. A mesh with Selene on but no cooked data still draws, whole, and the log tells you to cook it.

## What the engine skips

A cluster has up to 128 triangles that lie together. For each one the GPU asks:

| Question | If yes |
| --- | --- |
| Is it outside of the view? | Skipped |
| Do all its triangles show their backs? | Skipped |
| Is it behind other things? | Skipped. Perspective cameras only |

Each shadow cascade asks the first two questions for itself. It asks the second one only for a **closed** mesh, one without holes in its surface, because the back of an open mesh casts a shadow too. The engine finds this out when it cooks the mesh.

`show clusters` shows the clusters. `show clustercull` shows which of them are skipped, and why. See [View Modes](Views.md#clusters-and-cluster-culling).

## What it gives and what it costs

Measured with the scenes of the [Sandbox](../../../Projects/Sandbox/README.md), at 1280 x 720 on an RTX 3050 Laptop, in a Development build. Each scene has the same mesh in both columns, with `r.Selene` off and on.

**`Selene/Clusters`**: 24 cliffs of 130,000 triangles, close to the camera and in front of each other.

| | Without | With Selene |
| --- | --- | --- |
| Triangles in the picture | 3.17 million | 0.66 million |
| Triangles in the shadows | 5.35 million | 3.39 million |
| Culling | 0.01 ms | 0.23 ms |
| Meshes | 1.59 ms | 0.81 ms |
| Shadows | 2.25 ms | 1.48 ms |
| Whole frame on the GPU | **4.03 ms** | **2.57 ms** |

**`Selene/SmallMeshes`**: 10,000 boulders of 2,000 triangles, most of them only a few pixels large.

| | Without | With Selene |
| --- | --- | --- |
| Triangles in the picture | 20.3 million | 14.9 million |
| Culling | 0.02 ms | 0.69 ms |
| Meshes | 7.21 ms | 5.84 ms |
| Whole frame on the GPU | **7.65 ms** | **6.51 ms** |

Selene helps less, or not at all, when:

- **The mesh is small or simple.** Culling its clusters costs about as much as drawing them. In `Selene/Shapes`, with six meshes, the frame takes the same time with Selene and without it.
- **Everything shows.** A far shadow cascade sees most clusters of a rough rock. In `Selene/Clusters` that cascade takes 1.18 ms without Selene and 1.14 ms with it.
- **The surface is very rough.** The triangles of a cluster then face many ways, so few clusters show only backs. In `Selene/Clusters` this skips one cluster in twenty.
- **The mesh is far away.** Selene does not use fewer triangles for a distant mesh yet. Give it [levels of detail](Rendering3D.md) as before.

It also takes memory: 48 bytes for each cluster of a mesh, so 49 KB for a cliff, and 24 bytes for each cluster that each view could draw.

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
| `GPU.Culling.Clusters` | The time to test the clusters. The camera's second test is in `GPU.Meshes.Occlusion` |

## How it works

1. `FMeshClusters::Cut` cuts the mesh when it is cooked. It puts the triangles in the order of their clusters, so each cluster is one range of the index buffer. The cooked file keeps a sphere and a cone of directions for each cluster.
2. `Cull.slang` tests whole meshes, as for any mesh. For a mesh with clusters it writes **tasks** instead of a draw. A task is up to 64 clusters of one mesh for one view.
3. `ClusterCull.slang` runs one group for each task. It tests the clusters, and writes one draw for each row of visible clusters that follow each other.
4. One indirect call draws all of them, for each view and each kind of material. The vertex and pixel shaders are the ones of every other mesh, so all view modes work.

With a perspective camera, steps 2 to 4 run two times, as for whole meshes. The first time draws what the camera saw in the last frame. The second time tests everything against the depth of that, and draws what is new. Each cluster of each placed mesh has its own bit for this, so one half of a cliff can be hidden while the other half shows.

A cluster's cone is tested in the space of its mesh, so it is right for a mesh that is stretched or mirrored.

**Why neighbors share a draw.** Three ways to draw the visible clusters were measured, on the shadows of `Selene/Clusters`. Without clusters they take 2.25 ms:

| Way | Shadows |
| --- | --- |
| A draw for each cluster, with shared corners | 1.95 ms |
| One draw for all clusters, with three corners for each triangle | 1.77 ms |
| A draw for each row of neighbors, with shared corners | **1.48 ms** |

The code is in `FVulkanClusters`, beside the other passes of the [renderer](Renderer.md).

## Limits

- Opaque meshes only. Materials with holes draw whole.
- A cluster never gets simpler with distance. A tree of simplified clusters is the next step.
- Only cooked meshes have clusters. A mesh that code makes at run time draws whole.
- A game does not cut meshes itself. **Zip Project** puts the clusters in the zip. If you copy a game by hand, copy `Intermediate/Cooked` too.
