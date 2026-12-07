# Virtual geometry: clusters instead of hand-made LODs

**Status: waiting for research (asked 2026-12-07).** The owner asked whether the engine should draw all static meshes as clusters with automatic levels of detail, so that artists stop making LODs, impostors and alpha-cut cards and the engine handles detail by default.

The idea: at import, each mesh is cut into small clusters of about 128 triangles, then simplified again and again into a tree of coarser clusters. At draw time the GPU picks, per cluster, the coarsest version whose error is under a pixel, culls clusters against the view and the depth pyramid, and draws what is left. Tiny triangles are drawn by a compute pass instead of the hardware, and materials are applied once per pixel from a visibility buffer. Pages of clusters stream in as the camera needs them.

The owner's aim (2026-12-07): one engine-wide way to handle geometry detail that clears out code (hand-made LODs, impostors, per-mesh LOD settings) and becomes the base for mesh terrain (G.4) and for splitting large worlds into streamed parts later. It needs its own name; candidates: **Regolith** (the fine grains that make up the Moon's surface), **Mosaic**, **Facets**.

What we already have that it builds on: GPU culling with two passes against a depth pyramid (R.64), LOD by pixel error (R.22), shared mesh pages (R.12), indirect-count draws, cached shadow pages (R.11, R.34).

Questions for the research:

1. Building the cluster tree at import or cook: clustering, simplification with locked borders so neighbours never crack, the error metric; what existing permissive libraries offer (as models, per our rules).
2. Choosing and culling clusters on the GPU: the hierarchy walk, how it joins our two-pass occlusion, the cost per frame.
3. Drawing: hardware triangles only at first, or a compute rasterizer for tiny triangles; a visibility buffer and material passes, against our forward scene pass.
4. What it does not solve, with evidence: thin and dense foliage and grass, alpha-cut materials, meshes that animate or deform (wind, skinning), transparent materials; how the large engines handle each one today.
5. What it needs around it: temporal anti-aliasing (tiny triangles shimmer without it), shadows that scale with it, streaming, memory per million triangles, cook time.
6. How it joins the mesh terrain idea (G.4, Ideas: MeshTerrain), splitting large worlds into cells that stream in and out, and the planets of Phase 7; which code it would let us delete.
7. A plan in steps, each one useful alone: for example cluster culling first, then the LOD tree, then the compute rasterizer; with the Sandbox scenes, benchmarks and views for each.
8. Cost in time against what the samples need, and the honest answer to "does this remove LODs, impostors and alpha cards".
