# Inside Selene

Selene is Moon's virtual geometry: a mesh cut into clusters of triangles, with levels of detail the GPU picks for each cluster. It is built step by step, as [the plan](../Planning/Selene.md) says. This page describes only what is built. To learn it by doing, read [Learning Selene](../Guides/13-LearningSelene.md).

Today that is step S.0, the ground work: a setting that marks a mesh, the library that will cut it, and a culling fix that clusters need.

```text
Rock.glb.meta   [Import] bSelene = true     marks the mesh; nothing reads it until S.1
meshoptimizer   clusters, simplification     linked by the authoring tools only
Cull.slang      Seen |= 1                    one word per mesh, right when its parts disagree
```

## What is built

| Built | Not yet |
| --- | --- |
| the **Selene** import setting, saved and edited | clusters, cluster pages and cluster culling (S.1) |
| meshoptimizer, tested on a flat square | the tree of levels and the error rule per cluster (S.2) |
| the visibility word, safe for many writers | a Selene view mode: none yet; `show occlusion` shows the word |

A mesh marked Selene imports and draws as before. Backlog.md lists this until S.1 reads the setting.

## The import setting

A mesh's import settings are an `FMeshImportSettings` in its `FAssetMeta`. `FAssetMetaFile` saves them under `[Import]` in the `.meta` file, and only the values that differ from the defaults:

```toml
[Asset]
Id = "08021b42-dda3-4325-8dfa-a3a978b69d34"
Type = "Mesh"

[Import]
bSelene = true
```

| Field | Default | What |
| --- | --- | --- |
| `bSelene` | `false` | cut the mesh into clusters, with levels of detail the GPU picks per cluster; for dense, still, opaque meshes |

In the editor, open the mesh: the Asset Viewer shows an **Import** section below **Used By**. A change is written to the `.meta` file at once, with no undo. A duplicated mesh keeps its settings.

The cook key hashes the whole `.meta` file with the model's bytes, so a changed setting cooks the mesh again.

## The clustering library

meshoptimizer v1.3 comes in as five files pinned by hash (`meshoptimizer.h`, `allocator.cpp`, `clusterizer.cpp`, `partition.cpp`, `simplifier.cpp`), as the target `meshoptimizer`. Only Authoring links it, so games carry none of it. Its MIT notice ships in `ThirdPartyNotices.txt`.

The two calls the later steps build on, tested on a square of 16 × 16 quads (512 triangles):

| Call | Does | The test checks |
| --- | --- | --- |
| `meshopt_buildMeshlets` | cuts triangles into clusters of at most 128 triangles and 255 corners | every cluster has at most 128 triangles; together they keep all 512 |
| `meshopt_simplify` with `meshopt_SimplifyLockBorder` | removes triangles until a target count or an error, its outer edges kept | half the triangles or fewer, an error of at most 0.01 |

The border is locked because neighbor clusters share those edges: moved on one side only, they would open a crack.

## The visibility word

Occlusion culling keeps one word per mesh copy (a primitive): was it seen this frame. The next frame's first pass draws only what was seen ([how it works](Renderer.md#occlusion-culling-in-two-passes)). One thread tests each section of each copy, so several threads write one word:

```text
before the first pass    Seen[this] = 0                     a buffer fill
second pass, a section   in view and not hidden -> InterlockedOr(Seen[this], 1)
                         hidden or out of view  -> no write
next frame               Seen[this] becomes Seen[last]
```

A plain write of 0 or 1 would keep the last thread's answer, by chance. With the OR, any section that is seen marks its copy seen, in any order. Today all sections of a copy test the same sphere, so nothing draws differently. Clusters each get their own sphere, and then the parts of a copy disagree.

A new view or a new scene fills `Seen[last]` with 1: everything counts as seen, and the first frame draws all of it in the first pass.

## Views

There is no Selene view yet. `show occlusion` draws what the first pass drew in blue and what the second pass found in orange. The golden image `OcclusionWallSeen` (CullingAndLod/OcclusionWall from its Edge Camera, `show occlusion`) is all blue. If the word were never set, it would be all orange.

## Gives and costs

| Gives | Costs |
| --- | --- |
| a mesh is marked once, in its `.meta` file, and keeps today's path until Selene draws it | the setting does nothing yet; its change has no undo |
| clustering and simplification from a tested, widely used library, with no code of our own to keep | five more files to build for the authoring tools |
| the visibility word stays right when a mesh's parts disagree | one buffer fill a frame, too small to measure; `Render.Occluded` stayed the same in CrateField and OcclusionWall |

## In the code

| Where | What |
| --- | --- |
| `Assets/Public/Meshes/Data/FMeshImportSettings.h` | the import settings of a mesh, with `bSelene` |
| `FAssetMetaFile` | reads and writes `[Import]` in a `.meta` file |
| `FAssetViewer::SaveImport` | saves a change made in the Asset Viewer's Import section |
| `Engine/ThirdParty/ThirdParty.cmake` | fetches meshoptimizer's five files by hash |
| `Authoring/Tests/MeshoptimizerTests.cpp` | cuts and simplifies a square |
| `Cull.slang`, `IsNewlySeen` | sets the visibility word with `InterlockedOr` |
| `FVulkanCulling::PrepareOcclusion` | fills this frame's words with 0 before the first pass |

## Next

[The plan](../Planning/Selene.md) lists the steps; S.1 cuts a Selene mesh into clusters and culls them on the GPU. [Performance](Performance.md) has the numbers.
