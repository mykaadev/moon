# Virtual geometry research: clusters instead of hand-made LODs

**Status: specialist report, 2026-12-07. It answers the eight questions in [VirtualGeometry.md](VirtualGeometry.md). The contrarian review comes next.**

We take techniques only, never code. Every claim links its source. A claim marked *secondary* comes from a search summary or someone else's write-up, not the page itself. A claim marked *guess* is ours. Numbers for Moon come from [Performance.md](../../Reference/Performance.md) and the renderer's own files.

## Short answer

Clusters with an automatic level-of-detail tree are proven for one kind of content: still, opaque, rigid meshes. That is rocks, cliffs, buildings, props and terrain meshes. For those, artists stop making LODs. Everything else still needs its own system: grass and leaves, alpha cut cards, skinned and wind-bent meshes, glass, and the farthest view of thousands of copies. Epic still marks foliage, skinning and translucency experimental in 2025 and 2026. Nanite leans on temporal anti-aliasing, which we lack. The plan starts with cluster culling and the tree, which help alone, and waits on the rest until a sample needs it.

## 1. How it works

**The build.** A mesh is cut into clusters of 128 triangles. Clusters are grouped, the group's triangles are merged and simplified to half, then split again into clusters of 128. This repeats until one cluster is left ([Karis 2021, "Build operations"](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)).

**No cracks.** The outer edges of a group are locked while it is simplified, so neighbours always meet. Groups are chosen differently at each level, so an edge locked at one level is inside a group at the next. Locked edges therefore never pile up detail. The result is a graph where a cluster can have several parents, not a tree ([Karis 2021, "DAG"](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)). Grouping picks clusters that share the most edges, a minimum graph cut, using METIS ([Karis 2021](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)).

**The error rule.** Each cluster stores its own error and its parent group's error. A parent's error is forced to be at least its children's. Then each cluster decides alone: draw me if my parent's error is too big and mine is small enough. No walk of the graph is needed ([Karis 2021, "Hierarchical culling"](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)). Moon's culling already uses this rule per section: each batch carries `LodError` and `NextLodError` and a view takes it when its allowed error lies between them (`Shaders/Cull.slang`).

**Picking clusters fast.** Nanite puts the groups in a tree of boxes keyed by parent error, eight children per node, walked on the GPU by a work queue in one dispatch: 25% faster than a dispatch per level, but relying on scheduling no API promises ([Karis 2021, "Persistent threads"](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)).

**Occlusion.** Pass one tests last frame's pyramid; pass two tests the rest against a pyramid built from pass one ([Karis 2021](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)).

**Drawing.** Clusters whose triangles are shorter than 32 pixels go to a compute rasterizer. It writes depth and a triangle ID packed in one 64-bit value with an atomic max. It was 3x faster than the hardware path on average. Bigger triangles use the hardware rasterizer, which writes the same buffer ([Karis 2021, "Software Rasterization"](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)).

**Materials.** The visibility buffer holds depth and IDs; materials run once per pixel, one full-screen pass per material, using the material ID as depth with an equal test ([Karis 2021, "Material culling"](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)).

**Streaming.** Groups stream in 128 KB pages. A whole group must be loaded before any of its clusters draw, or holes appear ([Karis 2021, "Streaming unit"](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)).

**Costs Epic reported.** "Lumen in the Land of Nanite": 433 million input triangles became 882 million cluster triangles. On disk that was 4.61 GB, 5.6 bytes per cluster triangle, about 10.9 MB per million input triangles; 7.67 GB in memory format. All culling and raster took about 2.5 ms at about 1400p, and materials about 2 ms. Only 25 million triangles were drawn per frame ([Karis 2021, "Results" and "Performance"](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)).

## 2. What the open implementations shipped, and what it cost them

**meshoptimizer (MIT).** It has every build step we need: `meshopt_buildMeshlets` and `meshopt_buildMeshletsFlex` for clusters, `meshopt_partitionClusters` for groups, and `meshopt_simplifyWithAttributes` with `meshopt_SimplifyLockBorder` or per-vertex locks for crack-free simplification. `meshopt_SimplifyPermissive` lets the simplifier cross seams that would otherwise leave it stuck ([meshoptimizer README](https://github.com/zeux/meshoptimizer)). Beside it ships `clusterlod.h`, a single-header MIT example that builds the whole cluster graph plus a box tree over the groups, "for direct use or as a reference" ([clusterlod.h](https://github.com/zeux/meshoptimizer/blob/master/demo/clusterlod.h)). The latest release is v1.3, 2026-09-25 ([releases](https://github.com/zeux/meshoptimizer/releases)). Its author built NVIDIA's 1.64 billion triangle Zorah scene into a graph in about 3 minutes on 16 cores, down from 30 ([zeux 2025](https://zeux.io/2025/09/30/billions-of-triangles-in-minutes/)).

**Bevy (JMS55 and others, Rust, wgpu).** Bevy 0.14 (June 2024) shipped it as experimental after "several months" and several rewrites. It had no compute rasterizer, streaming or compression. 3,092 bunnies took about 2.78 ms of culling and raster on an RTX 3080 ([Bevy 0.14 post](https://jms55.github.io/posts/2024-06-09-virtual-geometry-bevy-0-14/)). Bevy 0.15 (November 2024) added the compute rasterizer for clusters under 64 pixels, 128-triangle clusters, normal-aware simplification and compressed vertices. The bunny scene went from 4.97 ms to 0.93 ms; memory from 10.2 MB to 4.5 MB per bunny. The rasterizer meant rewriting "pretty much the entire" code, and a cluster ID overflow bug cost a week. The author's advice: "DAG building is really, really important" ([Bevy 0.15 post](https://jms55.github.io/posts/2024-11-14-virtual-geometry-bevy-0-15/)). In 0.16 the author stepped back "due to burnout"; culling was the bottleneck ([Bevy 0.16 post](https://jms55.github.io/posts/2025-03-27-virtual-geometry-bevy-0-16)). Other contributors landed tree culling in 0.17 (September 2025): a 1,300-instance scene went from 2.2 ms to 1.3 ms, and 130,000 dragons ran in about 3.5 ms on an RTX 4070 ([Bevy 0.17](https://bevy.org/news/bevy-0-17/)). *Guess:* two years in, it is still experimental, and none of these posts mention streaming.

**Nanite WebGPU (Scthe, MIT).** One author's browser demo: cluster tree, compute rasterizer, billboard impostors for far copies. Missing 64-bit atomics forced 16-bit depth and artifacts. No streaming or shadows; the Jinx model "simplifies poorly", leaving one-pixel triangles ([repo](https://github.com/Scthe/nanite-webgpu)). The author said on Hacker News they had worked on it for over a year (*secondary*, [HN](https://hn.svelte.dev/item/42974461)).

**NVIDIA vk_lod_clusters (Apache-2.0).** Vulkan, cluster LOD with streaming, built with meshoptimizer. Rasterizes with mesh shaders plus a compute rasterizer for small clusters; ray traces with NVIDIA-only extensions. Zorah needs about 35 GB of geometry and must stream ([vk_lod_clusters](https://github.com/nvpro-samples/vk_lod_clusters)).

**Carrot engine (jglrxavpok).** Faceted meshes got stuck in simplification until vertices were welded, which left holes ([jglrxavpok 2024](https://jglrxavpok.github.io/2024/01/19/recreating-nanite-lod-generation.html)).

**Older cluster culling without LOD.**
- *Assassin's Creed Unity / Trials (Ubisoft, SIGGRAPH 2015).* 64-triangle clusters, culled on the GPU by bounds, depth and a precomputed back-face mask. 20 to 40% of camera triangles culled, 30 to 80% of shadow triangles, but "only small overall gain: <10% of geometry rendering" ([Haar and Aaltonen 2015](https://advances.realtimerendering.com/s2015/aaltonenhaar_siggraph2015_combined_final_footer_220dpi.pdf)).
- *Frostbite (EA, GDC 2016;* the brief said Activision, it is EA*).* Cluster and per-triangle culling in compute. 256-triangle clusters were the sweet spot; 64 overloaded the command processor with draws. In one scene 78% of triangles were culled ([Wihlidal 2016](https://www.slideshare.net/gwihlidal/optimizing-the-graphics-pipeline-with-compute-gdc-2016)).
- *Traverse Research.* We found only a mention of their article "Creating a Directed Acyclic Graph from a Mesh" (*secondary*, [jglrxavpok](https://jglrxavpok.github.io/2024/01/19/recreating-nanite-lod-generation.html)); not confirmed.

## 3. Techniques at a glance

| Technique | Gives | Cost | Catch |
|---|---|---|---|
| Cluster culling (frustum, cone, pyramid) | Fewer triangles; 30 to 80% fewer shadow triangles ([2015](https://advances.realtimerendering.com/s2015/aaltonenhaar_siggraph2015_combined_final_footer_220dpi.pdf)) | A cull pass per view; cluster bounds at import | Under 10% overall on its own in that game ([2015](https://advances.realtimerendering.com/s2015/aaltonenhaar_siggraph2015_combined_final_footer_220dpi.pdf)) |
| Cluster LOD graph | No hand-made LODs; drawn triangles follow pixels, not scene size ([Karis](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)) | About 2x triangles stored ([Karis](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)); import time | Quality depends on simplification; stuck meshes ([Bevy 0.15](https://jms55.github.io/posts/2024-11-14-virtual-geometry-bevy-0-15/)) |
| Box tree over groups | Culling cost nearly independent of scene size ([Bevy 0.17](https://bevy.org/news/bevy-0-17/)) | More import data; a GPU tree walk | Persistent-thread walks have no API guarantee ([Karis](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)) |
| Compute rasterizer | 3x hardware for tiny triangles ([Karis](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)) | 64-bit atomics; a rewrite of drawing ([Bevy 0.15](https://jms55.github.io/posts/2024-11-14-virtual-geometry-bevy-0-15/)) | Near-plane clipping, bounds bugs; only opaque |
| Visibility buffer + material pass | Shading once per pixel, no quad waste | A resolve pass; derivatives by hand ([Bevy 0.14](https://jms55.github.io/posts/2024-06-09-virtual-geometry-bevy-0-14/)) | No forward rendering, no MSAA in Nanite ([UE docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine)) |
| Page streaming | Scenes larger than memory | 128 KB pages, whole groups resident ([Karis](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)) | Fast storage recommended ([UE docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine)) |
| Compression | 5.6 bytes per triangle on disk ([Karis](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)) | Encoders and GPU decode | Bevy: 42% less memory, disk unchanged ([Bevy 0.15](https://jms55.github.io/posts/2024-11-14-virtual-geometry-bevy-0-15/)) |

## 4. What it does not solve

**Grass, leaves, hair.** Karis: Nanite is "not great with aggregates"; cost stops following screen size for grass and leaves ([Karis 2021, "Future"](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)). The reasons: no per-triangle culling, and surfaces "riddled with small holes" give overdraw ([Karis 2021](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)). Simplification also thinned Fortnite's tree canopies at range (*secondary*, [Fortnite tech blog](https://www.unrealengine.com/tech-blog/bringing-nanite-to-fortnite-battle-royale-in-chapter-4)). Epic answered with a separate system: Nanite Foliage, experimental in UE 5.7 (released November 2025, [TechPowerUp](https://www.techpowerup.com/342868/unreal-engine-5-7-released-with-new-procedural-content-generation-and-more-features)). It has assemblies of instanced parts, wind through bones, and far "voxels" instead of triangles. It is still experimental in the current docs ([Nanite Foliage](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-foliage)).

**Alpha cut cards.** Unsupported in 2021 ([Karis](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)). UE 5.1 added masked materials through a programmable rasterizer (*secondary*, [Epic 5.1 post](https://www.unrealengine.com/blog/battle-testing-unreal-engine-5-1-s-new-features-on-fortnite-battle-royale-chapter-4)). Epic's own foliage page now says alpha masking "introduces a lot of overdraw" and models leaves as real triangles instead ([Nanite Foliage](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-foliage)). Fortnite found opaque, denser trees usually faster than masked cards (*secondary*, [Fortnite tech blog](https://www.unrealengine.com/tech-blog/bringing-nanite-to-fortnite-battle-royale-in-chapter-4)). So cards go away only by making more geometry, not for free.

**Wind and vertex offsets.** Supported since 5.1, but bounds must cover the worst offset, which loosens culling, and each such material is a separate raster bin ([UE docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine), [Nanite Foliage](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-foliage)).

**Skinned meshes.** Experimental from UE 5.5 (*secondary*, [5.5 preview](https://forums.unrealengine.com/t/unreal-engine-5-5-preview/2048423)). On 2026-08-31 an Epic engineer said morph targets, cloth and the rest are still mostly missing, with progress hoped for by early 2027 ([forum](https://forums.unrealengine.com/t/status-of-skinned-meshes-and-metahuman-and-nanite-support/2835575)). The docs list morph targets as unsupported and skinned meshes without geometry levels of detail ([UE docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine)).

**Transparency.** Not supported in the docs ([UE docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine)); experimental in 5.8 per the same Epic engineer ([forum](https://forums.unrealengine.com/t/status-of-skinned-meshes-and-metahuman-and-nanite-support/2835575)).

**Impostors and far copies.** The graph ends at one 128-triangle cluster, so a far mesh stops getting cheaper. 10 million transforms alone are 457 MB. Nanite drew far copies as 40.5 KB impostors, and Karis says merged proxies "must replace instances at extreme distances" ([Karis 2021, "Tiny instances"](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)). Nanite WebGPU also needed impostors ([repo](https://github.com/Scthe/nanite-webgpu)).

**Low-poly content.** Large triangles make large clusters that cull coarsely ([Karis 2021](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)); *guess:* stylized Greenhollow art gains little.

## 5. What it needs around it

**Temporal anti-aliasing.** Nanite switches between parent and child with no blend. That is invisible only because the error is under a pixel and "TAA sees any difference as aliasing" and smooths it ([Karis 2021, "Seamless LOD"](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)). Its demo ran at about 1400p, upscaled temporally ([Karis 2021](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)). Nanite does not support MSAA ([UE docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine)). Moon has neither; the foliage review already made TAA its own row ([FoliageReview](FoliageReview.md)). *Guess:* without TAA, a 1-pixel error budget gives pixel-sized triangles whose edges and highlights shimmer. Until TAA exists we would run at 2 to 4 pixels of error, which keeps clusters' culling and memory gains but not "pixel-perfect" detail.

**Shadows that scale.** Moon's busy scenes are shadow-bound: 12.7 of 17.8 ms in the 5,000-mesh scene ([Performance](../../Reference/Performance.md)). Nanite pairs with 16k virtual shadow maps that draw only needed pages; it says its fine culling is "hugely helpful" there ([Karis 2021, "Virtual shadow maps"](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)). For us, cluster culling per cascade and per cached region (R.34, R.65, R.38) is the near-term win.

**Memory.** Nanite: about 8.7 bytes per cluster triangle in memory (7.67 GB / 882 M) and 2x triangles stored ([Karis 2021](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)). *Guess* for Moon's current layout (48 bytes a vertex, about half a vertex per triangle, 12 bytes of indices): about 36 bytes a triangle, so about 70 MB per million source triangles with the graph. Compression comes later.

**Cook time.** Not a risk at our sizes. *Guess* from [zeux 2025](https://zeux.io/2025/09/30/billions-of-triangles-in-minutes/): about 9 million triangles a second on 16 cores, so a 1-million-triangle rock builds in well under a second.

**GPU features.** The compute rasterizer needs 64-bit atomics: Vulkan's buffer int64 atomics, or `VK_EXT_shader_image_atomic_int64` for images ([Vulkan docs](https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_shader_image_atomic_int64.html)). Moon enables `shaderInt64` only today. Without mesh shaders, a visibility buffer needs a primitive ID; `gl_PrimitiveID` is slow on NVIDIA and some AMD GPUs, and meshoptimizer offers a provoking-vertex index buffer instead ([meshoptimizer README](https://github.com/zeux/meshoptimizer)).

## 6. How it fits our renderer

- **Culling.** Today one thread tests one section of one copy (`Cull.slang`). Clusters add a second level: cull instances, then the survivors' clusters.
- **Two-pass occlusion.** R.64 keeps a visibility bit per instance and does not reproject, so camera cuts stay correct. Bevy found per-cluster bits break when the level changes and switched to testing last frame's pyramid ([Bevy 0.14](https://jms55.github.io/posts/2024-06-09-virtual-geometry-bevy-0-14/)). *Guess, simplest fit:* keep R.64 as is. Pass one draws every selected cluster of instances seen last frame, untested. Pass two tests clusters of everything else against the new pyramid. Per-cluster occlusion in pass one can come later.
- **Drawing without mesh shaders.** Compute writes the visible clusters; one indirect draw covers them all, and the vertex shader finds each triangle's cluster from a small table. Bevy 0.14 drew this way, one indirect draw with a 4-byte entry per triangle ([Bevy 0.14](https://jms55.github.io/posts/2024-06-09-virtual-geometry-bevy-0-14/)). Our indirect-count runs stay for ordinary meshes.
- **Materials.** Our materials sit in one buffer and textures are bindless; the mesh shader already samples with explicit gradients (`Mesh.slang`, [Performance](../../Reference/Performance.md)). *Guess:* a visibility buffer resolve could then be one full-screen pass, not one per material, if we compute the gradients from barycentrics.
- **Forward pass.** Kept for masked, transparent, skinned and wind meshes, depth-tested against the cluster path's depth.

## 7. Mesh terrain and planets

Mesh terrain (G.4, [MeshTerrain](MeshTerrain.md)) is the best customer: one huge, still, opaque, sculpted mesh. Our question page describes Epic's mesh terrain as drawn in clusters; we have not confirmed that from Epic's own pages (*secondary*, [MeshTerrain](MeshTerrain.md)). *Guess:* cut the terrain into spatial chunks, build a graph per chunk with the chunk's outer edges locked, and rebuild only touched chunks after a sculpt stroke. Edges locked at every level gather dense "cruft" ([Karis 2021](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)), so top levels should merge neighbouring chunks. Collision reads the finest level.

Planets (Phase 7) are the same with doubles: each chunk keeps its own origin (R.62), clusters are floats relative to it. *Guess:* the graph's top levels are the far planet; a whole body seen from orbit is its root clusters; the height-map far level stays as the import format. Real-scale bodies need streaming (VG.7) and a generated, not sculpted, source.

## 8. A plan in steps

Each step is useful alone, has a Sandbox scene (R.72), a benchmark line in the all-benchmarks report, a view mode and a `show` command (optimization views rule). *All estimates are guesses*, in focused weeks.

| Step | What | Useful alone because | Sandbox scene and benchmark | Views | Weeks |
|---|---|---|---|---|---|
| VG.1 | Import cuts big meshes into 128-triangle clusters with bounds and cones (meshoptimizer); compute culls clusters per view and cascade; one indirect draw | Fewer shadow triangles, our bottleneck; tall walls and terrain chunks cull in parts | `Clusters`: a dense cliff wall, crates behind it, low sun. Camera and shadow triangles, cull ms | `show clusters` (colour per cluster), `show clustercull` (culled by frustum, cone, pyramid) | 2-3 |
| VG.2 | Cluster graph at import; levels chosen per cluster with our error rule; `_LODn` stays as a fallback | Artists stop making LODs for still opaque meshes | `ClusterField`: thousands of million-triangle rocks to the horizon. Drawn triangles stay flat as copies grow | `show lod` per cluster level, `show loderror` (projected pixels heat) | 4-6 |
| VG.3 | Box tree over groups, walked level by level (no persistent threads) | Culling cost stops growing with scene size | `ClusterField` x10 copies. Cull ms against cluster count | `show clustertree` (node boxes at a chosen depth) | 2 |
| VG.4 | Cascades and the kept far map cull clusters; redraw regions by cluster | Shadows scale with the graph | `ClusterShadows`: sun sweep over `ClusterField`. Shadow ms, regions redrawn | existing Shadow Regions view gains cluster colours | 2-3 |
| AA.1 | Temporal anti-aliasing with a velocity image (own row, also for foliage) | Every thin edge in every sample | `Shimmer`: fence, wires, dense rocks, slow pan | `show velocity`, history rejection | 3-4 |
| VG.5 | Visibility buffer and one material resolve for cluster meshes | Shading once per pixel when triangles are tiny | `MicroDetail`: scanned-density meshes. Shading ms, quad waste | `show overdraw` (writes per pixel), `show triangles` (ID colours) | 4-6 |
| VG.6 | Compute rasterizer for small clusters | Tiny triangles 3x cheaper ([Karis](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)) | `MicroDetail` at 1 px error. Raster ms hardware vs compute | `show rasterpath` (hardware vs compute) | 3-4 |
| VG.7 | Page streaming and compression | Phase 7 bodies larger than memory | `Planet`: fly from orbit to ground. Resident MB, page requests | `show pages` (resident, requested) | 5-8 |

VG.1 to VG.4 is about 10 to 14 weeks. The whole list is about 25 to 36 weeks. *Guess,* checked against the open projects: Bevy took about two years of mostly one person's spare time to reach tree culling, still without streaming ([Bevy posts](https://jms55.github.io/posts/2025-03-27-virtual-geometry-bevy-0-16)).

**Order against the samples.** Outpost and Greenhollow do not need VG.5 to VG.7. VG.1 helps every sample's shadows now. VG.2 to VG.4 belong with G.4 mesh terrain. VG.5 to VG.7 wait until a measured scene asks for them. AA.1 is needed before any step runs at 1 pixel of error.

## 9. Risks

- **Graph quality.** Every implementer says it is the hard part ([Bevy 0.15](https://jms55.github.io/posts/2024-11-14-virtual-geometry-bevy-0-15/), [Bevy 0.16](https://jms55.github.io/posts/2025-03-27-virtual-geometry-bevy-0-16), [jglrxavpok](https://jglrxavpok.github.io/2024/01/19/recreating-nanite-lod-generation.html)). Taking meshoptimizer as a dependency removes most of it.
- **Two paths forever.** *Guess:* forward and cluster meshes must both work for shadows, picking, views, golden images and the editor, doubling drawing's test surface.
- **No TAA.** Without AA.1 the pixel-error promise does not hold.
- **Undefined GPU behaviour.** Persistent threads have no Vulkan guarantee ([Karis 2021](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)); NVIDIA's sample turns them off on other vendors ([vk_lod_clusters](https://github.com/nvpro-samples/vk_lod_clusters)). We walk level by level.
- **Small gains on our content.** Cluster culling alone gave under 10% in Assassin's Creed Unity ([2015](https://advances.realtimerendering.com/s2015/aaltonenhaar_siggraph2015_combined_final_footer_220dpi.pdf)). Stylized, low-poly art gains little from LOD graphs.
- **License and dependency.** meshoptimizer is MIT ([LICENSE](https://github.com/zeux/meshoptimizer/blob/master/LICENSE.md)) and fits our rules. We would fetch only the needed sources, pinned by hash (`meshoptimizer.h`, `clusterizer.cpp`, `partition.cpp`, `simplifier.cpp`, `allocator.cpp`; [src](https://github.com/zeux/meshoptimizer/tree/master/src)); `partitionClusters` avoids METIS. Our graph builder is our own, modelled on `clusterlod.h`.

## 10. Does this remove LODs, impostors and alpha cards?

- **Hand-made LODs:** yes, for still, opaque, rigid meshes. Not for skinned characters, wind-bent plants, or sprites.
- **Impostors:** no. Far copies stop at a 128-triangle root; Nanite itself kept impostors and merged proxies for extreme distance ([Karis 2021](https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf)).
- **Alpha cards:** no. Only if the art becomes real geometry, which Epic now recommends and builds a separate foliage system for ([Nanite Foliage](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-foliage)). Grass stays its own system (G.3).

## Sources

- Karis, "Nanite: A Deep Dive", SIGGRAPH 2021: https://advances.realtimerendering.com/s2021/Karis_Nanite_SIGGRAPH_Advances_2021_final.pdf
- Epic, Nanite docs (page labelled 5.9): https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine
- Epic, Nanite Foliage docs: https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-foliage
- UE 5.7 release notes (body did not load for us; *secondary* via search): https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-7-release-notes
- Epic forum, skinned and translucency status, 2026-08-31: https://forums.unrealengine.com/t/status-of-skinned-meshes-and-metahuman-and-nanite-support/2835575
- Fortnite Chapter 4 posts (403 for us; *secondary*): https://www.unrealengine.com/tech-blog/bringing-nanite-to-fortnite-battle-royale-in-chapter-4, https://www.unrealengine.com/blog/battle-testing-unreal-engine-5-1-s-new-features-on-fortnite-battle-royale-chapter-4
- meshoptimizer and clusterlod.h: https://github.com/zeux/meshoptimizer
- zeux, "Billions of triangles in minutes": https://zeux.io/2025/09/30/billions-of-triangles-in-minutes/
- JMS55, Bevy 0.14, 0.15, 0.16 posts: https://jms55.github.io/posts/2024-06-09-virtual-geometry-bevy-0-14/, https://jms55.github.io/posts/2024-11-14-virtual-geometry-bevy-0-15/, https://jms55.github.io/posts/2025-03-27-virtual-geometry-bevy-0-16
- Bevy 0.17 release: https://bevy.org/news/bevy-0-17/
- Nanite WebGPU: https://github.com/Scthe/nanite-webgpu
- NVIDIA vk_lod_clusters: https://github.com/nvpro-samples/vk_lod_clusters
- jglrxavpok, "Recreating Nanite: LOD generation": https://jglrxavpok.github.io/2024/01/19/recreating-nanite-lod-generation.html
- Haar and Aaltonen, "GPU-Driven Rendering Pipelines", SIGGRAPH 2015: https://advances.realtimerendering.com/s2015/aaltonenhaar_siggraph2015_combined_final_footer_220dpi.pdf
- Wihlidal, "Optimizing the Graphics Pipeline with Compute", GDC 2016: https://www.slideshare.net/gwihlidal/optimizing-the-graphics-pipeline-with-compute-gdc-2016
