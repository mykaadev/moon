# Inside Selene

Selene is Moon's virtual geometry: a mesh cut into clusters of triangles, with levels of detail the GPU picks for each cluster. It is built step by step, as [the plan](../Planning/Selene.md) says. This page describes only what is built. To learn it by doing, read [Learning Selene](../Guides/13-LearningSelene.md).

Today that is step S.0, the ground work: a setting that marks a mesh, the library that will cut it, and a culling fix that clusters need.

```text
Rock.glb.meta   [Import] bSelene = true     marks the mesh; nothing reads it until S.1
meshoptimizer   clusters, simplification     linked by the authoring tools only
Cull.slang      Seen |= 1                    one word per mesh, ready for parts that disagree
```

## What is built

| Built | Not yet |
| --- | --- |
| the **Selene** import setting, saved and edited | clusters, cluster pages and cluster culling (S.1) |
| meshoptimizer, tested on a square with a bump | the tree of levels and the error rule per cluster (S.2) |
| the visibility word, safe for many writers, and a test that it is cleared | a Selene view mode: none yet; `show occlusion` shows the word |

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

A value that does not read, such as `bSelene = "yes"`, keeps the asset with the default settings and logs a warning; so does a key with no setting of that name, such as `bSlene`, which the next save drops.

In the editor, open the mesh: the Asset Viewer shows an **Import** section below **Used By**, folded and opened as the other sections are. A change is written to the `.meta` file at once, with no undo. A duplicated mesh keeps its settings.

The cook key hashes the whole `.meta` file with the model's bytes, so a changed setting cooks the mesh again. The key has no Selene builder version yet; S.1 adds one with its cook.

## The clustering library

meshoptimizer v1.3 comes in as five files pinned by hash (`meshoptimizer.h`, `allocator.cpp`, `clusterizer.cpp`, `partition.cpp`, `simplifier.cpp`), as the target `meshoptimizer`. Only Authoring links it, so games carry none of it. Its MIT notice ships in `ThirdPartyNotices.txt`.

The calls the later steps build on, tested on a square of 16 × 16 quads (512 triangles) whose edge lies flat and whose inside rises in a bump:

| Call | Does | The test checks |
| --- | --- | --- |
| `meshopt_buildMeshlets` | cuts triangles into clusters of at most 128 triangles and 255 corners | every cluster has at most 128 triangles and 255 corners; together they keep all 512; the output arrays are sized by the documented bounds, then trimmed |
| `meshopt_partitionClusters` | puts neighbor clusters in groups | it and `meshopt_buildMeshlets` give the same bytes when run twice |
| `meshopt_simplify` with `meshopt_SimplifyLockBorder` | removes triangles until a target count or an error, its outer edges kept | half the triangles or fewer, an error above 0 and at most 0.05, and all 64 border corners still used |

The border is locked because neighbor clusters share those edges: moved on one side only, they would open a crack. The cook must give the same bytes on every machine, so the meshoptimizer files build without `-ffast-math` or `-march`.

## The visibility word

Occlusion culling keeps one word per mesh copy (a primitive): was it seen this frame. The next frame's first pass draws only what was seen ([how it works](Renderer.md#occlusion-culling-in-two-passes)). One thread tests each section of each copy, so several threads write one word:

```text
before the first pass    Seen[this] = 0                     a buffer fill
second pass, a section   in view and not hidden -> InterlockedOr(Seen[this], 1)
                         hidden or out of view  -> no write
next frame               Seen[this] becomes Seen[last]
```

A plain write of 0 or 1 would keep the last thread's answer, by chance. With the OR, any section that is seen marks its copy seen, in any order. Today this changes nothing you can see: all sections of a copy test the same sphere, so they always agree. The one change is a copy in view with no section shown (a gap between levels of detail): it now becomes unseen instead of keeping last frame's word. The OR is ground work for clusters, which each get their own sphere, so the parts of a copy disagree. The word stays one per copy; S.1 needs one per cluster.

A new view or a new scene fills `Seen[last]` with 1: everything counts as seen, and the first frame draws all of it in the first pass.

## Views

There is no Selene view yet. `show occlusion` draws what the first pass drew in blue and what the second pass found in orange. Two tests guard the word:

| Test | Fails when |
| --- | --- |
| golden image `OcclusionWallSeen` (CullingAndLod/OcclusionWall from its Edge Camera, `show occlusion`), all blue | the word is never set: it turns all orange |
| `SandboxGame.OcclusionHides`: a one-second benchmark of OcclusionWall, `Render.Occluded` at least 10,000 (14,097 today) | the word is never cleared: everything once seen stays seen, and `Render.Occluded` falls to 0 |

## Gives and costs

| Gives | Costs |
| --- | --- |
| a mesh is marked once, in its `.meta` file, and keeps today's path until Selene draws it | the setting does nothing yet; its change has no undo |
| clustering and simplification from a tested, widely used library, with no code of our own to keep | five more files to build for the authoring tools |
| the visibility word stays right when a mesh's parts disagree | one buffer fill a frame: `GPU.Culling` stayed 0.012 ms (CrateField) and 0.015 ms (OcclusionWall), `GPU.Meshes.Occlusion` 0.026 and 0.030 ms, GPU frame within its 0.01 ms noise; `Render.Occluded` the same |

## In the code

| Where | What |
| --- | --- |
| `Assets/Public/Meshes/Data/FMeshImportSettings.h` | the import settings of a mesh, with `bSelene` |
| `FAssetMetaFile` | reads and writes `[Import]` in a `.meta` file |
| `FAssetViewer::SaveImport` | saves a change made in the Asset Viewer's Import section |
| `Engine/ThirdParty/ThirdParty.cmake` | fetches meshoptimizer's five files by hash |
| `Authoring/Tests/MeshoptimizerTests.cpp` | cuts, groups and simplifies a square |
| `Cull.slang`, `IsNewlySeen` | sets the visibility word with `InterlockedOr` |
| `FVulkanCulling::PrepareOcclusion` | fills this frame's words with 0 before the first pass |

## Next

[The plan](../Planning/Selene.md) lists the steps; S.1 cuts a Selene mesh into clusters and culls them on the GPU. [Performance](Performance.md) has the numbers.
