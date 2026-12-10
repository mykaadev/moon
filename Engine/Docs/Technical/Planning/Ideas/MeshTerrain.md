# Terrain as true 3D meshes

**Status: waiting for research. The owner wants this ("we should have it"), but not before Phase 6.** Roadmap row G.4 (Greenhollow needs it; Phase 7 planets may build on it).

Today's terrain (R.27) is a height map in chunks: one height per point, so no overhangs, caves, tunnels or arches. A newer approach treats terrain as a 3D mesh, sculpted like any model and drawn in small clusters with levels of detail, so it can hold any shape at any scale.

Questions for the research:

1. How the mesh is stored and edited: sculpt layers, booleans, a volume (signed distances) turned into a mesh, or a plain editable mesh.
2. How it is drawn: clusters with levels of detail, and how that fits our two-pass culling (R.22) and cluster culling (Ideas, CUL-3).
3. Materials without UVs (triplanar, layers painted on vertices or in a volume), and the scatter (R.28) on a surface that is no longer a height map.
4. Collision: triangle meshes per cluster against height fields.
5. Planets (7.3): a sphere is a closed 3D mesh, so this may suit planets better than a cube-sphere of height maps.
6. What R.27 keeps: a height map may stay as an import format and as the cheap far level.

Sources to start from:

- Engine 5.8 release notes on Mesh Terrain: https://www.unrealengine.com/en-US/news/unreal-engine-5-8-is-now-available
- The developers' note on how it relates to height-map landscapes: https://forums.unrealengine.com/t/clarification-on-the-direction-of-landscape-vs-mesh-terrain/2737463
- Tests by a developer: https://80.lv/articles/developer-tests-new-landscape-system-in-unreal-engine-5
