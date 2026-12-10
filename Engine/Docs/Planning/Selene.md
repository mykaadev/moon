# Selene: the plan

Selene is Moon's virtual geometry: meshes cut into small clusters of triangles, kept in a tree of levels of detail, and chosen cluster by cluster on the GPU each frame. Artists import a dense mesh, and the engine draws only the detail each pixel can show.

**Status:** the owner chose the full system on 2026-12-10 (Option B in [the review](Ideas/VirtualGeometryReview.md)). S.0, the ground work, is built. This page is the plan the teams build from. Each step writes its part of a reference page, Inside Selene ([`Reference/Selene.md`](../Reference/Selene.md), started by S.0), and adds exercises in [Learning Selene](../Guides/13-LearningSelene.md) when it lands.

The research is in [VirtualGeometryResearch.md](Ideas/VirtualGeometryResearch.md), the contrarian review in [VirtualGeometryReview.md](Ideas/VirtualGeometryReview.md). The review's correctness points (B1 to B8) are part of this plan, not optional.

## What it is for

| Selene does | Selene does not |
| --- | --- |
| Opaque meshes: rocks, cliffs, buildings, props, mesh terrain | Transparency: glass, water, particles (a pixel shows several surfaces) |
| Cut-outs, moving vertices (wind), displacement and skinned meshes, as features (S.9 to S.12) | 2D sprites |
| Levels of detail made at import, with no hand-made `_LODn` nodes | The farthest view of thousands of copies: impostors stay |
| Culling in small parts: a tall wall or a terrain chunk culls by cluster | |
| Crisp shadows that redraw only what changed: virtual shadow maps (S.4) | |
| Meshes larger than memory, streamed in pages | |

The aim (owner, 2026-12-10): one system for nearly all geometry, crisp when possible, and **update only what is needed**: only the clusters each view sees, only the shadow pages that changed.

A mesh opts in with its import setting **Selene**. Transparent and tiny meshes keep today's path. Both paths draw into the same depth and the same views.

## The idea in four pictures

**1. Clusters.** The import cuts the mesh into clusters of up to 128 triangles. Each cluster keeps a bounding sphere and a cone of the directions its triangles face.

```text
  mesh (40,000 triangles)  ->  320 clusters of <= 128 triangles
```

**2. The tree of levels.** Clusters are grouped by the edges they share. Each group is merged, simplified to half its triangles with its outer edges locked, and cut again into clusters. This repeats until one cluster is left. A cluster can have parents in two groups, so the result is a graph, not a strict tree.

```text
  level 0   [c][c][c][c][c][c][c][c]     full detail
  level 1     [c]   [c]   [c]   [c]      half
  level 2        [c]         [c]         quarter
  level 3              [c]               root
```

**3. One rule, no walk.** Each cluster stores its own error and its parent group's error, both in centimeters, and both projected to pixels from the same sphere. A view draws a cluster when its own error is small enough and its parent's is too big:

```text
  draw  =  ProjectedError(Cluster) <= r.LodError  <  ProjectedError(Parent)
```

Parents are always at least as wrong as their children, so exactly one level covers each part of the mesh, with no holes and no overlap. This is the same rule `IsLevelShown` in `Cull.slang` uses for whole meshes today, moved down to clusters.

**4. Drawing.** Compute shaders cull clusters and write the visible list. One indirect draw per view draws every visible cluster of every Selene mesh. Later steps add a visibility buffer and a compute rasterizer for clusters of tiny triangles.

## Rules for every step

- **Each step is useful alone** and lands complete: code, tests, a Sandbox scene with a benchmark, a view mode, docs, exercises.
- **One set of views.** The cluster path draws through the same fragment entry points as `Mesh.slang` (lit and `FragmentDebug`). Every view mode, the selection outline, wireframe, frozen culling and golden images work on Selene meshes from the step they arrive in. A view that cannot work yet is listed in Backlog.md.
- **The CPU keeps the source mesh.** Picking, collision and the editor read the full mesh and its box tree. The cluster data lives on the GPU only.
- **Deterministic cook.** The builder gives the same bytes for the same input, on any thread count. Its version is part of the cook key.
- **Clusters stay in mesh space.** Origin shifts (R.62) need nothing new.
- **Built for the features from the start.** The core leaves room for S.9 to S.12 so nothing is rebuilt later: clusters are drawn in **raster bins**, one per kind of material work (opaque, cut-out, moving vertices, displaced, skinned), each its own indirect draw and pipeline; a cluster's bounds can grow by a material's declared maximum offset; the vertex step can run material code. S.1 builds the opaque bin only, through this shape.
- **Update only what is needed.** Nothing is drawn again unless it changed or newly shows: clusters are culled per view, shadow pages are kept until a caster in them moves.
- **Performance is measured, not guessed.** Each step records its numbers in [Performance](../Reference/Performance.md) with what it gives and what it costs.
- **No other engine's name** in code or docs.

## The steps

Estimates are focused weeks and are guesses. The review expects more.

### S.0: Ground work (about 1 week)

- Re-measure the header table of Performance.md on today's build (review A1), so later steps compare against today, not old numbers.
- meshoptimizer comes in as a pinned dependency: only the files needed (`meshoptimizer.h`, `clusterizer.cpp`, `partition.cpp`, `simplifier.cpp`, `allocator.cpp`, `spatialorder.cpp` if used), fetched by hash, its MIT notice shipped. Our own code sits on top.
- The import's **Selene** setting on meshes, saved in the `.meta` file, off by default.
- Fix the visibility-bit race first (review B2): `IsNewlySeen` sets `Seen` with an atomic OR on a buffer cleared each frame, and the out-of-view branch stops writing 0. Today's meshes must draw the same; a test proves it.

### S.1: Clusters (2 to 3 weeks)

- The import cuts Selene meshes into clusters of up to 128 triangles (`meshopt_buildMeshlets`), with a sphere and a cone each (`meshopt_computeMeshletBounds`). The cook writes them beside the mesh data.
- A cluster page layout on the GPU: cluster records, their vertices and their local triangle indices. Shared mesh pages stay for ordinary meshes.
- Two-level culling: instances first (today's pass), then a compute pass over the clusters of instances that survived, testing frustum, cone (back faces) and the depth pyramid, per view and per shadow cascade.
- One indirect draw per view: each draw instance is one visible cluster, 128 × 3 vertices; the vertex shader finds the cluster in the visible list and drops triangles past its count.
- `show clusters` (a color per cluster) and `show clustercull` (culled by frustum, cone or pyramid in three colors).
- Sandbox scene **Selene/Clusters**: a dense cliff wall with crates behind it under a low sun. Benchmark: camera and shadow triangles, cull ms, against the same mesh without Selene.
- Only the cook builds clusters, so meshoptimizer stays out of games. A Selene mesh loaded with no cooked file draws the old way, with a warning once.
- The visibility word is one per primitive today. Clusters need one per cluster of each drawn instance, with their own size, clear and remake rules; the per-primitive fill and the `bLastCleared` remake do not carry over. A test with clusters of one mesh that disagree (one hidden, one seen) proves the atomic OR, which today's meshes cannot show.
- The cook key gains a Selene builder version, with the pinned meshoptimizer commit in it, and hashes the parsed import settings rather than the `.meta` file's bytes, so line endings or key order do not cook again.
- A changed `.meta` file reloads the mesh, so the Selene toggle shows at once; the GPU pages of the old mesh are freed only after the frames that use them.
- The Selene/Clusters benchmark is the dense-mesh baseline, measured without Selene before the cluster path lands.

### S.2: The tree of levels (4 to 6 weeks)

- Our own builder, modeled on the published cluster-LOD method: group clusters by shared edges (`meshopt_partitionClusters`), simplify each group to half with locked borders (`meshopt_simplifyWithAttributes`), re-cluster, repeat to one root.
- Each cluster stores its sphere, its error, its parent group's sphere and error. Errors are forced to grow toward the root, and parent spheres enclose their children (review B1).
- The cull applies the rule above per cluster. Whole-mesh shortcuts such as `Lod <= 1 → always shown` do not apply to Selene meshes.
- **The cut test** (review B1): a CPU test walks every cut of a built graph at error values sampled across the range and checks that each triangle of the source surface is covered exactly once.
- The import drops hand-made `_LODn` for Selene meshes and keeps them as the fallback when Selene is off.
- `show lod` colors each cluster by its level; `show loderror` heats each cluster by its projected error.
- Sandbox scene **Selene/ClusterField**: thousands of copies of a million-triangle rock to the horizon. Benchmark: drawn triangles stay flat as copies grow.

### S.3: The box tree (about 2 weeks)

- A tree of boxes over the groups, eight children per node, keyed by parent error. Compute walks it one level per dispatch; no persistent threads, since Vulkan does not promise their scheduling.
- Culling cost then grows with what is seen, not with the scene.
- `show clustertree` draws the node boxes at a chosen depth.
- Benchmark: **ClusterField** at ten times the copies; cull ms against cluster count.

### S.4: Virtual shadow maps (5 to 7 weeks)

Shadows as crisp as the screen needs, drawn only where they changed. They replace the sun's cascades for every caster, Selene or not; the cascades and the kept far cascade go once these match them on every Sandbox and sample scene (no two shadow systems).

- **One huge shadow map per light, in pages.** The sun's map is a set of clipmap levels around the camera, each a 16384 × 16384 virtual texture cut into 128 × 128 pages. Only pages that some visible pixel needs get real memory, from a shared physical pool.
- **Marking.** After depth, a compute pass reads each visible pixel, picks the clipmap level whose texel matches the pixel's size on screen, and marks the page it falls in. So near ground gets fine pages and far ground coarse ones: crisp where you look.
- **Kept pages.** A page that was drawn and whose casters did not move is kept from frame to frame. A moving caster, or a cluster whose cut changed, invalidates only the pages its bounds touch. A still scene draws almost no shadow pages after its first frames. Clipmap levels move in whole pages as the camera moves, so kept pages stay valid.
- **Drawing pages.** Clusters are culled against each page that needs drawing, with the **camera's** per-cluster error so a mesh's shadow has the shape it shows (review B3); ordinary meshes draw into the same pages.
- **Filtering:** a small filter over the page texels, and a contact-hardening blur later if wanted.
- Views: `show shadow.pages` (cached, drawn this frame, not resident), `show shadow.levels` (the clipmap level each pixel reads), `show shadow.invalidated` (pages a moving caster dirtied).
- Sandbox scenes **Selene/ClusterShadows** (a sun sweep over ClusterField) and **Selene/MovingShadows** (a few moving crates over a still cliff: only their pages redraw). Benchmark: shadow ms, pages drawn a frame, physical pool use.
- Point and spot lights use the same pages later (a cube of virtual maps for a point light): row S.13.

### S.5: Temporal anti-aliasing (3 to 4 weeks)

- A velocity image from every path: Selene, ordinary meshes, skinned meshes, wind, part entities. Jittered projection, history with rejection.
- The jitter stays out of the projections that pick levels and test occlusion (review B4).
- Off for orthographic views, so Moon Miner's 2D stays crisp. Golden images render enough frames to converge.
- With it, `r.LodError` can drop toward 1 pixel without shimmer.
- `show velocity` and a history-rejection view. Sandbox scene **Selene/Shimmer**: fence, wires, dense rocks, a slow pan.

### S.6: The visibility buffer (4 to 6 weeks)

- Selene meshes write depth and a cluster-and-triangle id instead of colors. One full-screen pass then shades each pixel once, finding its triangle, its barycentrics and their gradients, and reading the material table and bindless textures it already has.
- The forward pass stays for every non-Selene mesh, tested against the same depth.
- Every view mode reads the same `FDebugPixel` from the resolve. Wireframe uses barycentrics.
- `show overdraw` and `show triangles`. Sandbox scene **Selene/MicroDetail**: meshes of scanned density. Benchmark: shading ms against the forward path.

### S.7: The compute rasterizer (3 to 4 weeks)

- Clusters whose triangles are smaller than a set number of pixels draw in compute: depth and id packed in 64 bits, written with an atomic max. Larger ones stay on the hardware rasterizer, into the same image.
- Needs `VK_EXT_shader_image_atomic_int64` (or 64-bit buffer atomics). Without it, everything draws on the hardware path; the device check says so in the log.
- `show rasterpath` (hardware or compute). Benchmark: **MicroDetail** at 1 pixel of error, raster ms of both paths.

### S.8: Streaming (5 to 8 weeks)

- Groups stream in fixed pages. A group draws only when all its pages are in, else its parent draws, so no holes appear.
- The GPU writes requests for missing pages, the CPU loads them on worker threads, the root levels of every mesh stay resident.
- Compression of positions and attributes in pages.
- `show pages` (resident, requested, evicted). Sandbox scene **Selene/Planet**: fly from orbit to the ground. Benchmark: resident MB, requests a second.
- Phase 7's bodies and G.4 mesh terrain build on this step.

### S.9: Cut-outs on clusters (1 to 2 weeks)

- Clusters of cut-out materials go to their own raster bin, which runs the alpha test while writing depth or the visibility buffer, and into shadow pages.
- Fences and leaf cards become Selene meshes. `show rasterbins` colors each cluster by its bin.

### S.10: Moving vertices (2 to 3 weeks)

- A material may move its vertices (wind, a wobble, a flag) with code in its surface shader, and declares the largest distance it moves them.
- Clusters of such materials go to the moving-vertices bin: their bounds grow by that distance, the vertex step runs the material's code, and they count as moving casters, so they invalidate only their own shadow pages.
- Wind-bent plants become Selene meshes. Sandbox scene **Selene/Wind**.

### S.11: Displacement (3 to 5 weeks)

- **First, baked:** a height image applied at import makes the mesh denser before the tree of levels is built. It costs nothing at runtime, and the levels simplify it away with distance.
- **Then, at runtime:** near clusters of displaced materials are split in compute into small triangles, about one a pixel, and moved by the height image each frame. Detail that changes at runtime or is too dense to store.
- Bounds grow by the largest height. Sandbox scene **Selene/Displacement**: a rock face from a coarse mesh and a height image.

### S.12: Skinned clusters (3 to 4 weeks)

- Skinned meshes cut into clusters; each cluster's bounds come from the bones it uses, posed each frame; the vertex step skins it.
- Levels of detail still apply: the error is measured in the bind pose and scaled with the bones.
- Characters become Selene meshes. Sandbox scene **Selene/Crowd**: many walking figures.

### S.13: Virtual shadow maps for point and spot lights (2 to 3 weeks)

- The same pages for local lights: a spot light one virtual map, a point light six. Lights far away or small on screen get coarse pages or none.

## After Selene

- **G.4 mesh terrain:** terrain cut into chunks, a graph per chunk with its outer edges locked, top levels merged across chunks, only touched chunks rebuilt after a sculpt stroke.
- **Phase 7 bodies:** chunks with their own origins, clusters in floats relative to them, the far planet as root clusters.

## Risks

| Risk | What we do |
| --- | --- |
| Graph quality is the hard part | meshoptimizer does the simplifying; the cut test checks every build |
| Two drawing paths forever | the same fragment code and views; a Selene twin of each golden image |
| Virtual shadow maps replace a shadow system that works | they ship beside the cascades until they match them on every scene; then the cascades go |
| Features make the core complex | raster bins keep each feature in its own pipeline; S.1 builds the bin shape with one bin |
| Shimmer without anti-aliasing | `r.LodError` stays at 2 pixels for Selene until S.5 |
| Small gains on low-poly art | each step is measured on its own scene; the Selene setting stays off for small meshes |
| GPU features missing on a device | each step that needs one has a fallback and says so in the log |
| Long project, one team | each step lands whole and is useful alone; the owner tests between steps |
