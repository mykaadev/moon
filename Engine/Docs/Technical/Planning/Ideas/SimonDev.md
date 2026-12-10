# Ideas from SimonDev's videos

**Status: waiting for review. Nothing here is decided.**

These ideas come from the 71 public videos of the SimonDev YouTube channel (youtube.com/@simondev758), read on 2026-12-05. Before any idea becomes a Roadmap row, it goes through the team's usual review:

1. A specialist engineer researches it: the original video, the papers and talks it cites, how proven engines do it, and the current code.
2. Two contrarian reviewers give their opinions, one arguing for less and one on architecture.
3. The owner picks.

Sources are listed at the end, by topic, so a researcher can go back to the videos.

## 1. Culling: drawing less (CUL)

Already have: bounding spheres tested on the GPU, flat arrays instead of trees, no readback from the GPU.

| Code | Idea | Kind | Fits | Size |
|---|---|---|---|---|
| CUL-1 | **Occlusion culling in two passes.** Draw what was visible last frame, build a depth pyramid from it (with reversed depth, "farthest" is the smallest value), then test the rest. No reprojection, so it never breaks on camera cuts or origin shifts | Better way, **already applied** to R.22 | R.22 | M |
| CUL-2 | Boxes as well as spheres in the GPU cull, for long thin meshes (walls, pipes, terrain chunks) | New | R.22 | S |
| CUL-3 | **Culling parts of meshes:** cut meshes into clusters of about 128 triangles and cull each one by view, depth pyramid and facing | New | after R.22 | L |
| CUL-4 | Precomputed visibility between rooms, only if the base interiors get heavy | New | later | L |

## 2. Level of detail and far objects (LOD)

| Code | Idea | Kind | Fits | Size |
|---|---|---|---|---|
| LOD-1 | Pick detail switch points by on-screen triangle size: triangles smaller than a few pixels waste most of the GPU's shading work | Better way | R.22 | S |
| LOD-2 | New chunks and detail levels fade in through a dither pattern instead of popping | New | R.22, R.27 | S |
| LOD-3 | **Impostors:** far rocks and trees drawn as lit pictures | New | 6.10, 7.7 | M–L |
| LOD-4 | Far planets drawn as a perfect ray-traced sphere until the camera comes close | New | 7.3 | M |

## 3. Materials, post effects and decals (REN)

Already have: bloom done the modern way (13-tap downsample, weighted first step, tent upsample), premultiplied blending, tonemapping.

| Code | Idea | Kind | Fits | Size |
|---|---|---|---|---|
| REN-1 | **Color grading** through one 3D lookup image after tonemapping: any grade costs one texture read | New | renderer | S–M |
| REN-2 | **Decals:** a box that projects a texture onto what is behind it (scorch marks, tire tracks, wet patches, bullet holes), faded where surfaces turn away | New | renderer, 6.7 | M |
| REN-3 | Bloom tint and size per level | New | renderer | S |
| REN-4 | Motion blur from a per-pixel velocity image, which later serves temporal anti-aliasing too | New | renderer | M |
| REN-5 | A radial blur and vignette that fade in while boosting | New | 7.5 ship | S |

## 4. Lights and shadows (LIT)

| Code | Idea | Kind | Fits | Size |
|---|---|---|---|---|
| LIT-1 | **Many lights through one 3D grid of cells** over the view (clustered lighting), the **same grid** the fog uses in 6.5 | Better way | R.19, 6.5 | M |
| LIT-2 | Ground-truth ambient occlusion (GTAO) as the method for 6.11 | Better way | 6.11 | — |
| LIT-3 | Softer shadow edges: the cached far cascade can be blurred once when it is cached (variance shadows); catch: light leaks | New | shadows | M |
| LIT-4 | Rectangle area lights (light panels in the hangar and cockpit) | New | lights | M |
| LIT-5 | **Radiance cascades:** cheap, noise-free bounce light. Simple in 2D (Moon Miner's 2D lights); experimental in 3D (6.12) | New | 2D lights, 6.12 | M / L |

## 5. Sky, atmosphere, fog and clouds (SKY)

| Code | Idea | Kind | Fits | Size |
|---|---|---|---|---|
| SKY-1 | **Height fog from an exact formula** (about one exp per pixel) for the low quality level and beyond the fog grid's range; clamp near the horizon | Better way | 6.5 | S |
| SKY-2 | Drifting fog banks: self-warped noise, scrolled over time, scales fog near the camera | New | 6.5 | S |
| SKY-3 | Fog tinted toward the sun color by view angle, fading differently per color | Better way | 6.5 | S |
| SKY-4 | **The standard cloud recipe:** light fading, a second march toward the sun, forward and back glow, dark edges, several scattering layers. Noise baked on the GPU at startup; big steps until inside a cloud; half resolution spread over frames | Better way | 6.6 | — |
| SKY-5 | **Cheap cloud layer without marching:** opacity from the thickness of a box along the ray | Better way | 6.6 | S |
| SKY-6 | **Cheap far atmosphere:** rim glow, haze and backlight for planets too far away for the full sky | New | 7.3 | S–M |
| SKY-7 | Fog and sky change when the camera is inside a volume (under water, in a dust storm) | New | 6.5 | S |
| SKY-8 | Stars from a hash per sky cell, twinkling with noise over time | Better way | 6.4 | S |

## 6. Terrain and planets (TER)

| Code | Idea | Kind | Fits | Size |
|---|---|---|---|---|
| TER-1 | **One height function** used by the mesh, the collision and the scatter, so a rock sits where collision says the ground is | Better way | R.27 | S |
| TER-2 | Detail levels from a quadtree rebuilt around the camera. Compare with what exists, build only what's new, swap when ready (no holes), reuse old chunks | Better way | R.27, 7.3 | M |
| TER-3 | Chunks in a ring around the player, built nearest first, old ones removed only when the builder is idle | Better way | R.27, 7.3 | S |
| TER-4 | **Crack fixes:** hanging skirts first, stitching edges later. Normals taken from the height data, not the mesh, so there are no light lines at borders | Better way | R.27, 7.3 | S |
| TER-5 | **Materials in a texture array:** each spot blends its own 4 layers. Unlimited materials at the same cost, instead of a fixed 2–4 layers | Better way | R.27 | S |
| TER-6 | **Triplanar texturing** (no stretching on cliffs and spheres), **anti-tiling** (no visible repeats), **height blending** (grass shows between stones) | New | R.27, 7.3 | S |
| TER-7 | **Planets as a cube-sphere:** 6 quadtrees; noise sampled in 3D on the sphere (no seams between faces); detail measured in world space; a cell-size correction | Better way | 7.3 | S–M |
| TER-8 | **Chunks built around their own center in doubles;** texture coordinates wrapped per chunk on the CPU, so textures don't swim at planet scale | Better way | 7.3 | S |
| TER-9 | **Freezable LOD camera:** stop the detail where it is and fly away to look at it. This is 7.3's view mode | Better way | 7.3 | S |
| TER-10 | **Moon craters:** one per grid cell by hash, sizes by a power law, a rim and a bowl, agreeing across chunk borders | New | 7.3 | S–M |
| TER-11 | Earth-like materials from temperature × moisture (latitude, altitude, noise) through one editable lookup image | Better way | 7.3 | S–M |
| TER-12 | Low-frequency color variation over large ground, to hide repeats on spheres that have no big color image | New | 7.3 | S |

## 7. Procedural generation (GEN)

| Code | Idea | Kind | Fits | Size |
|---|---|---|---|---|
| GEN-1 | **One noise library** that gives identical results in C++ and shaders (gradient, cellular, layered, warped), seeded and deterministic. Needed by clouds, planets and scatter | New | before Phase 6 | S–M |
| GEN-2 | Scatter seeded per grid cell, so placements are the same every time a place streams in | Better way | R.28 | S |
| GEN-3 | **Grass with no stored mesh:** a GPU pass writes millions of blades per terrain tile (about 1.5 ms); shaped, bent by wind, thickened when seen edge-on | New | terrain | M |
| GEN-4 | Plants from rewrite rules (L-systems), written out as prefabs for the scatter tool | New | later | M |
| GEN-5 | Generators written with an explicit stack instead of recursion, plus a view that steps through them | New | R.5 | S |

## 8. Performance practice (PERF)

| Code | Idea | Kind | Fits | Size |
|---|---|---|---|---|
| PERF-1 | **Budgets per system** (for example "shadows ≤ 3 ms"): Insights marks the zone that goes over, and the benchmark lists it | New | Insights | S |
| PERF-2 | **Caps on catch-up work** (shadow regions, mesh uploads, origin shifts per frame), so a burst never spikes one frame; each cap gets a counter | New | engine | S–M |
| PERF-3 | **Vertex compression** in the cook step: smaller normals, tangents, positions and UVs. Halves memory and the shadow stream | New | R.31 | M |
| PERF-4 | **Allocation counts per system** each frame, including inside physics and Vulkan, shown in Insights | New | Insights | S–M |
| PERF-5 | Job system: cut work into many more batches than workers; check physical against logical cores; an "idle workers" view | New | jobs | S |
| PERF-6 | Rules for the Performance page: estimate the fastest possible time first; keep the brute-force version as the test baseline; state the real size each number was measured at | New | docs | S |

## 9. Memory and data structures (MEM)

Already have: packed component arrays, passes in memory order.

| Code | Idea | Kind | Fits | Size |
|---|---|---|---|---|
| MEM-1 | **A faster, ordered `TMap`:** entries side by side in insertion order, with a hash index beside them. Faster than the node-based map it wraps today, and its **order is fixed**, which deterministic replays need | New | Core | M |
| MEM-2 | **Per-worker scratch memory** cleared every frame, for temporary arrays in systems and jobs | New | Core | M |
| MEM-3 | **A spatial grid for "what's near me?"** without physics (pickups, AI, sound culling): flat cells, linked by index, updated only from what moved, with a view of how full each cell is | New | World | M |
| MEM-4 | A pool for gameplay objects that churn (bullets), only if Moon Miner shows churn | New | samples | S |

## 10. Math and determinism (MATH)

| Code | Idea | Kind | Fits | Size |
|---|---|---|---|---|
| MATH-1 | `FMath::Damp`, the frame-rate-independent smoothing three classes write by hand, plus `SmoothStep` and log-space zoom (even zoom and speed changes) | New | Core | S |
| MATH-2 | A relative float compare: ours is absolute, which breaks at large values | New | Core | S |
| MATH-3 | **Pinned float rules:** no fast-math, no fused multiply-add, the same rounding mode on every thread, so results match on Linux and Windows | New | build | S |
| MATH-4 | Our own sin/cos/exp, if replays must match across platforms bit for bit | New | Core | M |
| MATH-5 | Color blending in a perceptual color space (OKLab) for UI gradients | New | UI | S |

## 11. Gameplay, cameras and controllers (GAME)

Already have: the chase camera with smoothing, labels over 3D objects, physics drawn between fixed steps.

| Code | Idea | Kind | Fits | Size |
|---|---|---|---|---|
| GAME-1 | **Controllers take intents, not keys:** AI drives the same character by writing the same input actions | New | rule + input | S |
| GAME-2 | Chase camera that swings wide on turns and pulls in on braking, following the stick | New | 7.5 | S |
| GAME-3 | **Space dust:** particles around the ship that stream past, the only sense of speed in empty space | New | 7.5 | S |
| GAME-4 | Head bob that finishes its half-step when you stop; each step triggers a footstep sound | New | 7.5 | S |
| GAME-5 | A capsule character controller (walk, jump, sprint) for a 3D game template | New | template | M |

## 12. AI and navigation (AI), for later

| Code | Idea | Kind | Fits | Size |
|---|---|---|---|---|
| AI-1 | Path searches behind a manager that caps how many run at once | Later | navigation | S |
| AI-2 | Steering ships (seek, wander, avoid, fire inside a cone) and **flocks of thousands** as a stress test, on the spatial grid | New | 7.7 | M |

## 13. Audio (AUD)

| Code | Idea | Kind | Fits | Size |
|---|---|---|---|---|
| AUD-1 | **3D sound:** a listener on the camera, distance falloff, cones. Our audio is 2D only today | New | Audio, Outpost | M |
| AUD-2 | A voices and spectrum view in Insights | New | Insights | S |

## 14. Particles and animation, for later

| Code | Idea | Kind | Fits | Size |
|---|---|---|---|---|
| FX-1 | Particles fade where they meet surfaces (soft particles) | Later | particles | S |
| FX-2 | One blend mode for fire and smoke together, sorted, with no popping | Later | particles | S |
| FX-3 | Size, alpha and color as curves over a particle's life; one shared particle budget, given first to what's near | Later | particles | — |
| FX-4 | One wind field read by grass, trees, particles and clouds | Better way | 6.7 | S |
| ANI-1 | Animation clips as assets separate from the mesh, played through a blender; crossfades matched by phase | Later | animation | — |

## 15. How we work with agents (WORK)

From *AI Coding Works. That's the Problem*.

| Code | Idea | Size |
|---|---|---|
| WORK-1 | **Review is the bottleneck:** reviewers get small, bounded changes, with a cap on how many wait for review | S |
| WORK-2 | **The owner keeps the architecture:** each pass ends with a short note on what changed in the architecture and the public headers, so you keep understanding the engine instead of it becoming a black box | S |

---

## Skipped

Nothing transferable: the beginner three.js tutorials (cameras, lights, shadows, shaders, post effects), the 5-minute website demos, the Chrome dinosaur and eyeball shorts, Big-O and A* basics, minimax for turn-based games, and the JavaScript speed and garbage-collection specifics.

---

## Sources by topic

Videos are at youtube.com/watch?v=ID.

| Topic | Videos (ID: title) |
|---|---|
| CUL, LOD | CHYxjpYep_M: How Games Have Worked for 30 Years to Do Less Work · hf27qsQPRLQ: When Optimisations Work, But for the Wrong Reasons · CMFjgWQCGC8: How Quake Failed their way to Success · phbaxNPJxss: Most Optimization Advice Misses the REAL Problem |
| REN, LIT | ml-5OGZC7vE: Bloom · ZSTgk7JT668: Decals · 3so7xdZHKxw: Radiance Cascades · 3DMZETkPieI: FPS Game · Ms1vvo45Wi8: 3D Engine in 1 Day · AUF15I3sy6s: Shadows · T6PhV4Hz0u4: Lighting · 6z4ePR7YYa8: Dynamic Programming |
| SKY | Qj_tK_mdRcA: Clouds · k1zGz55EqfU: Fog · JMUtQcJE2Pw: Atmospheric Scattering · sChQCdbLdHE: The ONE Texture Every Game NEEDS · MQt0exToUEY: Even Better Minecraft |
| TER | hHGshzIXFWY: Heightmap · U9q-jM3-Phc: Perlin Noise · YO_A5w_fxRQ: Quadtree and LOD · HIYs7Hoq2yQ: Planetary LOD · rNuDkDhadfU: Texturing · a1L7k35EHIc: Threading · qYdcynW94vM: Floating Origins · 8bRS9RRWfSs: Logarithmic Depth · sXFxfqGPR-c: Gaps and Stitching · DPZ4eB0kT1Y: Biomes · MQt0exToUEY: Even Better Minecraft · IptkgFOoci0: 3D MMORPG |
| GEN | sChQCdbLdHE: Noise texture · bp7REZBV4P4: Grass · feNVBEPXAcE: L-Systems · JPQb6M31oc4: Maze Generation · BNZtUB7yhX4: Ray Marching · gRGtk8oF9hI: Coding Minecraft |
| PERF, MEM | phbaxNPJxss · hf27qsQPRLQ · 247cXLkYt2M: Cache Locality · sx4IIQL0x7c: Spatial Hash Grids · oewDaISQpw0: Faster Spatial Hash Grids · 34ky600VTN0: Linked Lists vs Arrays · S5NY1fqisSY: Hash Tables · gCzOhZ_LUps: Big-O · pQPqhZRUz3U: Threading · easvMCCBFkQ: Cost of GC · WLwTlC1R2sY: JavaScript vs C++ |
| MATH | eRVRioN4GwA: Math for Game Developers · Oo89kOv9pVk: Floating Point Comparisons · YJB1QnEmlTs: Lerp, Smoothstep and Shaping Functions · kkMt4lrJzs8: How Sine is Computed |
| GAME, AI | UuNPHOJ_V5o: Third Person Camera · EkPfhzIbp2g: Character Controller · oqKzxPMLWxo: First Person Camera · XkvH7z4GxHM: Star Wars Starfighter · SBfZAVzbhCg: 3D RPG · 0M8cxx0FQlY: 3D Game · kuy17LVDESk: AI Agents · LltugBg4dtk: Boids · K8asVZmpek8: A* · 4KyYjERkmPg: Minimax |
| AUD, FX, ANI | 1S7ke6F8sV4: 3D Audio · OFqENgtqRAY: Particle System · arn_3WzCJQ8: Soft Particles · AxopC4yW4uY: Blending · 8n_v1aJmLmc: Loading Models |
| WORK | 2dTENijF30c: AI Coding Works. That's the Problem |

About a third of the videos were read from their descriptions and the author's published source code (github.com/simondevyoutube), because YouTube refused the transcripts: Fog, Even Better Minecraft, Star Wars, FPS, RPG, 3D Engine in 1 Day, First Person Camera, Simple Physics, Coding Minecraft, 3D Game, JavaScript vs C++, and the beginner tutorials. A researcher should watch those first.
