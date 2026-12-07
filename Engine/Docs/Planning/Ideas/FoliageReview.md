# Foliage: the contrarian review and the choice

**Status: research done (2026-12-07), waiting for the owner's pick.** The specialist's report is [FoliageResearch.md](FoliageResearch.md); the questions are in [Foliage.md](Foliage.md). Below: the two ways forward, then the contrarian review in full.

## The choice

**Option A, lean first (recommended).** Clumps of a few wide opaque blades, modelled in Blender with two levels of detail, placed on a grid that follows the camera, one instanced draw per patch. Density comes from the terrain's grass layer and drops by four each time the distance doubles. Wind is one function shared by C++ and the shaders (owned by a small World subsystem that Atmosphere takes over); bushes and trees sway from their own shape, with no new mesh data. Characters bend grass through a short list of nearby spheres. Cutting stores a time per clump cell, so gameplay and drawing agree and regrowth costs no uploads. No grass shadows; wind is off in the kept far shadow cascade. Sandbox: Field, Crowd (about 50 walkers), Wind, Cut. It fits the stylized look and works without temporal anti-aliasing, which the engine does not have.

**Option B, the full pipeline.** As the report proposes: blades generated on the GPU per chunk, curved blades with 15 and 7 vertices, clumps from a Voronoi pattern, a push texture with trails, baked tree motion in a new vertex stream, larger benchmarks. Closer to large photoreal games; thin blades would shimmer until the engine gets temporal anti-aliasing, and it needs a new vertex stream through import, LOD and shadows.

Either way, these become their own Roadmap rows and are never assumed: temporal anti-aliasing, a particle system (G.2), far impostors for trees. The art director's blade width and density come before any code.

## The contrarian review

Contrarian review of FoliageResearch.md (G.3)

I checked the report's claims against the engine (Engine/Source/Engine/Rendering, Terrain, World). Some claims hold and some do not:
- **Holds:** `vkCmdDrawIndexedIndirectCount` exists (FVulkanSceneDraws.cpp:133). There is a depth pyramid (Hzb.slang, FVulkanCulling.cpp). World-origin shifting exists (MWorldTransforms.cpp, snapped to 1 m).
- **Does not hold:** there is no temporal AA and no MSAA. There is no particle system. There is no impostor system. There is no terrain shader and no terrain streaming: one height image is cut into chunk meshes. FMeshVertex has only position, normal and UV.

## A. Simplicity and cost

**A1. Per-blade Bézier grass is the wrong look and too much work.** The report builds Tsushima's photoreal pipeline: a Bézier per blade, 15/7 vertices, Voronoi clumps, folding blade vertices for short grass. Its own last risk admits Greenhollow "may want fewer, wider blades". Stylized fields are usually modelled clump meshes, instanced, with the wind in the vertex shader. Examples: the [Codrops "fluffiest grass" write-up](https://tympanus.net/codrops/2025/02/04/how-to-make-the-fluffiest-grass-with-three-js/) and the [Godot stylized multimesh grass](https://godotshaders.com/shader/stylized-multimesh-grass-shader/).
- **Alternative:** one clump mesh of 3-7 wide blades, about 20-36 triangles as in Horizon, made in Blender, with two LODs. Drop the Bézier builder, the vertex folding and the Voronoi clumps. Colour variation per clump comes from a hash.

**A2. The stateless compute pass is justified, but should emit clumps, not blades.** A CPU instance per clump does not scale. Roughly 4 clumps/m² out to 30 m is about 11 k instances, and with the far rings it reaches tens of thousands. That is too many entities in MInstanceScene. So generating on the GPU from a hash is right.
- At clump granularity there are 10-20x fewer threads.
- **Cheaper first step:** a ring of fixed grid patches that follows the camera, snapped to the grid. Each patch is one instanced draw. The vertex shader reads the density and cut data and collapses missing clumps to zero area. This needs no compute pass, no count buffer and no new indirect path.
- Promote to the compute generator only when the Foliage/Field benchmark shows wasted vertex work dominating.

**A3. Reuse of the indirect path is overstated.** The existing path draws runs of FDrawCommand over mesh pages. Each instance's slot is written by Cull.slang from MInstanceScene bounding spheres. A buffer of generated blades does not go through that path. It needs its own compute pass, its own instance layout and its own pipeline in the scene pass. Budget it as a new pass, not "existing".

**A4. Baked tree motion needs a new vertex stream.** "The Blender export bakes two vertex weights plus a per-branch phase" means many changes, because FMeshVertex has no colour or extra attribute:
- glTF import
- FMeshData
- mesh pages
- the LOD simplifier, which must keep the attributes
- the shadow pipeline, which binds only positions (`bPositions`)

**Alternative:** compute it in the shader from object-space position:
- bend = (z/height)²
- branch sway from the horizontal distance to the instance's axis
- leaf flutter from a hash of the position

That needs zero new data, and stylized bushes and trees read fine with it. Baked weights can come later, for one hero tree if needed.

**A5. Regrowth as a mask that "rises slowly" means uploads forever.** Every touched chunk changes every tick.
- **Alternative:** store the cut time per cell. The shader computes regrowth from now − cut time. Upload only when a cut happens.
- Saves store the timestamps.

**A6. The push texture is fine but can be smaller in v1.** The game has one player, a few enemies and some arrows. A uniform list of about 16-32 nearest spheres read by the clump vertex shader costs under 0.1 ms (the report's own secondary source) and has no snapping, ping-pong or decay pass.
- The trail ("stays down, then stands up") is the only thing the texture adds.
- Build the texture when the trail is wanted for art, not by default.
- If it is built anyway, 256² over 64 m is fine.

**A7. The benchmarks are oversized for the game.** 1 000 walkers plus 200 projectiles is not this game. 1 km² "at three densities" tests a range the art will not use.
- Keep: Field (with the art director's density), Crowd (about 50 interactors), Wind and Cut.
- Forest with 20 000 trees can wait until impostors exist.

**A8. Simplify the data.** The terrain already has up to four material layers and a LayerWeights image (TerrainComponents.h:65-73).
- Grass density in v1 = the weight of the "grass" layer, times one global grass-height value.
- Use one map for the whole terrain, like the height image. "Streams with the terrain chunk" assumes streaming that does not exist.
- A separate painted kind/height map can wait until there are several grass kinds.

## B. Correctness and risk

**B1. The density falloff is wrong.** "Density halves in rings as distance doubles" does not match the Tsushima source the report cites (tiles double, three of four blades dropped, so density ÷4). A ring's area grows 4x when distance doubles, so halving density makes each ring hold twice as many blades as the one before.
- Example: 50/m² inside 16 m, out to 256 m. Halving gives 40 k, 60 k, 120 k, 240 k, 480 k, about 940 k total. Quartering gives about 160 k.
- Use ÷4 per doubling so each ring costs the same, or bound the far ring.

**B2. The thin-blade aliasing risk is worse than "open question".** We have neither temporal AA nor MSAA. Alpha-to-coverage needs MSAA ([Unity docs](https://docs.unity3d.com/Manual/writing-shader-alpha-to-mask.html), [Wikipedia](https://en.wikipedia.org/wiki/Alpha_to_coverage)), so the usual fixes are all unavailable. Thin Bézier blades will crawl.
- This is the strongest argument for A1: fewer, wider, opaque, geometric blades.
- AMD's trick also helps: widen the remaining blades as density falls ([GPUOpen](https://gpuopen.com/learn/mesh_shaders/mesh_shaders-procedural_grass_rendering/)).
- No alpha-tested flower cards near the camera. Use small opaque meshes.
- Adding TAA is a separate roadmap row, not a G.3 assumption.

**B3. The occlusion risk is misdescribed.** The report says grass "may lag a frame". Our pyramid is rebuilt every frame from the depth of pass 1, before pass 2 (FVulkanCulling::RecordSecondPass), so it is not a frame late.
- The real constraint is ordering: the grass generator must run between pass 1 and pass 2.
- On fast turns the pyramid has holes, so culling is weaker but never wrong.
- Since occlusion helps grass only a little, skip it in v1. Frustum, distance and the terrain behind hills are the cases that matter; add the pyramid test later with a `show grasscull` count.

**B4. The cached-shadow claim is wrong in both directions.** Only the farthest cascade is kept between frames, by regions, with moving casters drawn over it (VulkanSceneTypes.h, bCacheFar and bDrawMoving). The near cascades are redrawn whole every frame. So animated casters near the camera invalidate nothing; they only cost draw time.
- **The real bug:** wind animation inside the kept cascade's still draw. Each redrawn region would capture a different pose, and region seams would show.
- **Rule:** the vertex wind is off in the still-caster draw of the kept cascade, and on only in the shared cascades.
- Grass casting nothing in v1 is right for the stylized look. Use a root-to-tip colour ramp as fake AO instead of self-shadowing.

**B5. "Far impostors are reused as they are" is false.** The engine has no impostors. Trees beyond the last LOD need either a new system or a longer last LOD with a cull distance. Say which, and price it.

**B6. "Spawns clippings" has nothing to spawn into.** There is no particle system.
- **v1:** the CPU cut spawns a few pooled mesh entities (leaf bits with simple ballistics), or just a dust puff.
- GPU particles are their own row.

**B7. The cut mask and the GPU blades will disagree.** Hashed blades sampling a 25 cm mask with filtering give stair-stepped, blurry cut edges, and the CPU never knows which blades exist.
- **Alternative:** one bit or one timestamp per clump cell, at the generator's grid resolution. CPU gameplay (drops, hiding, saves) and GPU visuals then read the same cell, with no filtering (nearest).
- This is how a Zelda-like reads anyway: whole tufts vanish.
- Upload latency of one or two frames is fine if the cut uses a short pop-and-puff.

**B8. "Same answer on CPU and GPU" is not achievable bit for bit.** In Vulkan, `sin` and `cos` are only accurate to about 2⁻¹¹ absolute error ([Vulkan spec, precision of SPIR-V operations](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#spirvenv-precision-operation)), and compilers fuse multiply-adds.
- Write "close enough for visuals". Gameplay (cloth, sound, deterministic replays) reads only the CPU result.
- Use integer hashes for noise, not sin-based hashes.

**B9. Origin shifts and time.**
- Blade or clump hashes must be keyed on the absolute integer cell: the shader gets the origin as an integer cell offset taken from the double origin. Otherwise every 1 m shift re-rolls the field unless the cell size divides 100 cm.
- Wind noise must use origin-relative coordinates wrapped to a tile, and wrapped time. Float time drifts after hours.
- The push texture must shift its contents by the origin offset (4 texels per metre at 25 cm).

**B10. Frame-rate dependence.** Push decay "toward zero" per frame differs at 30 and 144 fps. Decay with exp(−dt/τ) and stamp with dt. The report flags this as visual-only, but it is a one-line fix.

**B11. Hiding in grass.** Reading the CPU density maps works. For a stylized adventure, authored hide volumes are often clearer for the player. Decide this in the game design, not the renderer.

**B12. The numbers.** 83 k blades and 2.5 ms are secondary and unverified, and Jahrmann's figures are from a 2017 laptop GPU at 1024×768. Neither should set our budget. Agreed with the report: the benchmark sets it. Write the budget down first, e.g. grass at most 1.5 ms at 1080p on the target GPU.

## Verdict

**Keep**
- One analytic wind function in C++ and Slang, owned by a small World subsystem that 6.7 takes over later, with scrolled gusts and `show wind`.
- GPU generation from a hash with an indirect count, once A2's first step is outgrown.
- Distance rings with fade-into-ground.
- Grass does not cast shadows in v1.
- Horizon's split of still casters far and animated casters near, with B4's rule.
- The debug views.
- The skip list: mesh shaders, per-blade physics, Pivot Painter, a fluid grid, vorticles, bone springs.

**Cut from v1**
- Bézier blades, 15/7-vertex LOD, vertex folding, Voronoi clumps.
- Baked tree vertex weights.
- The push texture (start with a sphere list).
- Regrowth as a changing mask.
- Clippings from the grass pass.
- Per-chunk grass kind and height maps.
- The 1 000-walker, 1 km² and 20 000-tree benchmarks.
- Occlusion tests for grass.

**Change**
- Make the art director's density and blade width an input before any code.
- Clumps on a camera-snapped grid, keyed on absolute cells.
- Density ÷4 per distance doubling.
- Cut data per clump cell, stored as timestamps.
- Tree sway from object-space position.
- Density from the terrain's grass-layer weight.
- Grass culling placed between occlusion pass 1 and pass 2.
- Wind off in the kept shadow cascade.
- Decay by dt.
- Hashes and noise relative to the origin.
- List the missing systems (impostors, particles, AA) as their own rows and do not assume them.
