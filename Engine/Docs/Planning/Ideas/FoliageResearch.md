# Foliage research: wind and interaction

**Status: specialist report, 2026-12-07, for row G.3. It answers the six questions in [Foliage.md](Foliage.md). The contrarian reviews come next.**

We take techniques only, never code. Every claim links its source. A claim marked *secondary* comes from someone else's summary, not the talk itself. A claim marked *guess* is ours.

## 1. How each source does it

### Prismatiscape (Unreal plugin by PrismaticaDev)

- It is a "locally-bound global shader interaction system" for Unreal 5.3+. It is built on Niagara 2D grids and runtime virtual textures, and it covers wind, water, surfaces and foliage. ([Fab](https://fab.com/s/24041a5e6e51))
- Drag-and-drop components draw themselves into the simulation. It ships a pivot-painting script for interactive foliage. ([Fab](https://fab.com/s/24041a5e6e51)) A search summary of its Gumroad page adds small and large plant kinds, wind on particles and cloth, and a need for the Niagara Fluids plugin; that page did not render for us. ([Gumroad](https://prismaticadev.gumroad.com/l/axvvm))
- No public documentation exists. The demo video is [here](https://youtu.be/OgXrpMdpkHA); we could not read its content.
- *Guess:* "locally bound" means a grid that follows the player. Interactors stamp into it, and the grid's result is written to a texture that foliage samples. The fluid plugin suggests the wind grid is a small 2D fluid solve. We found no numbers on resolution, recovery or cutting.

### Ghost of Tsushima grass (Eric Wohllaib, GDC 2021)

- Official abstract: blades are generated on the GPU, each with its own procedural look and animation, to fill acres within memory and speed limits. ([GDC Vault](https://gdcvault.com/play/1027214/contactUs))
- The world is split into render tiles. Each tile carries a height map, a grass type map and a grass height map. *Secondary:* tile 512 x 512. ([GDL recap deck](https://projet.liris.cnrs.fr/origami/topics/gdl/gdl_talk_49/GDL26.03_2025.pdf))
- A compute shader turns each thread into a grid point plus random jitter. It culls by distance, frustum and occlusion, reads type and height, and drops points with no grass. It writes one record per surviving blade: position, facing, height, width, tilt, bend, hash, clump data. ([GDL deck](https://projet.liris.cnrs.fr/origami/topics/gdl/gdl_talk_49/GDL26.03_2025.pdf), [Tiger Abrodi](https://tigerabrodi.blog/grass-in-ghost-of-tsushima))
- Clumps come from a procedural Voronoi pattern. Each clump shares height, facing and color, and blades lean toward or away from its center. ([Cain Rademan](https://cainrademan.github.io/Unity-Grass/))
- The vertex shader builds each blade as a cubic Bézier curve. High LOD has 15 vertices, low LOD 7. Positions blend near the switch to hide the pop. Short grass folds one blade's vertices into two blades. ([GDL deck](https://projet.liris.cnrs.fr/origami/topics/gdl/gdl_talk_49/GDL26.03_2025.pdf), [Tiger Abrodi](https://tigerabrodi.blog/grass-in-ghost-of-tsushima))
- Far tiles double in size with the same blade count, so three of four blades drop at each step. Beyond that, an artist texture on the terrain replaces the grass. ([Tiger Abrodi](https://tigerabrodi.blog/grass-in-ghost-of-tsushima), [gist.ly summary](https://gist.ly/youtube-summarizer/procedural-grass-systems-in-ghost-of-tsushima-achieving-art-direction))
- Wind: scrolling 2D Perlin noise sets strength, curl noise bends direction, a per-blade sine with a hashed phase adds bobbing. The same noise is sampled on CPU and GPU. ([GDL deck](https://projet.liris.cnrs.fr/origami/topics/gdl/gdl_talk_49/GDL26.03_2025.pdf), [gist.ly](https://gist.ly/youtube-summarizer/procedural-grass-systems-in-ghost-of-tsushima-achieving-art-direction))
- Shadows: full grass shadows were too costly. Terrain is raised to grass height and writes a dithered depth into the shadow map, and screen-space shadows add the fine detail. ([GDL deck](https://projet.liris.cnrs.fr/origami/topics/gdl/gdl_talk_49/GDL26.03_2025.pdf))
- Gameplay: grass height is copied to CPU textures to build physics data, so stealth grass is known to gameplay. ([gist.ly](https://gist.ly/youtube-summarizer/procedural-grass-systems-in-ghost-of-tsushima-achieving-art-direction))
- Numbers, *secondary and unverified:* 1 M blades considered, 83 k drawn, 2.5 ms on PS4. ([GDL deck](https://projet.liris.cnrs.fr/origami/topics/gdl/gdl_talk_49/GDL26.03_2025.pdf))

### Ghost of Tsushima wind (Bill Rockenbeck, GDC 2021) and Ghost of Yōtei

- The wind model is a vector, plus noise, plus "vorticles", plus displacement. ([slides](https://media.gdcvault.com/GDC+2021/Rockenbeck-Bill-Blowing+from+the+West.pdf))
- The grass pipeline: grass kind params, terrain height map and grass map feed a grass compute pass. It writes a blade list and an indirect count, then one indirect draw. ([slides](https://media.gdcvault.com/GDC+2021/Rockenbeck-Bill-Blowing+from+the+West.pdf))
- Vorticles are sphere-like emitters (position, radius, direction) in one world-wide array. A reader sums every vorticle's effect; brute force still works with hundreds. Foliage has inputs for local disturbances such as footfalls. ([Game Developer](https://gamedeveloper.com/design/using-vorticles-to-simulate-wind-in-i-ghost-of-tsushima-i-))
- Ghost of Yōtei (2025): weapon sweeps are drawn into a "cut buffer". Cuttable plants sample it and spawn particles above the cut. Grass deforms with wind and character motion. ([PlayStation Blog](https://blog.playstation.com/?p=411201))

### Horizon Zero Dawn vegetation (Gilbert Sanders, GDC 2018) and placement (Jaap van Muijden, GDC 2017)

From the primary slides ([vegetation PDF](https://media.gdcvault.com/gdc2018/presentations/gilbert_sanders_between_tech_and.pdf)):

- All motion comes from one global wind force field. It is a compute shader of about 150 µs, local around the camera, with up to four spring settings: trees, plants, grasses, special (banners, tarps).
- Trees have three levels of motion. Whole-tree bend scales with height. Branch motion scales with distance to the trunk. Leaf motion scales with distance to the branch. These values are baked into the mesh, with baked AO.
- A tree samples the wind once at its center. The force's length drives a tiny 16 x 16 x 16 noise texture for leaves.
- Grass meshes have 3 LODs: 20-36, 10-18, and 10-18 triangles with a cheaper shader. Grass adds two sine motions: a large one phased by object center, a small one phased by vertex position.
- For far LOD they shrink the animation and push grass down into the ground with distance.
- Alpha: a cheap depth-only pass first, then shading with depth-equal, so there is no overdraw in shading.
- Tree LODs: about 10 000, 2 600, 1 200, then 200 + a fading 12-triangle billboard, then the billboard alone.
- Shadows use separate caster meshes: an animated, alpha-tested caster near, and a non-animated, opaque, lower one further out. Cascade 0 covers 8 m and cascade 1 covers 80 m.

Placement ([placement PDF](https://www.guerrilla-games.com/media/News/Files/GDC2017_VanMuijden_GPUBasedProceduralPlacementInHorizonZeroDawn.pdf)): density maps per layer, discretized on the GPU by a dither pattern. 500+ asset types, 100 000+ objects, about 250 µs average GPU load. Painted and generated world data costs about 4 MB per km²; maps are 0.5-2 m per texel.

### Jahrmann and Wimmer, "Responsive Real-Time Grass Rendering" (2017) and AMD's mesh-shader grass

- Each blade is a quadratic Bézier with its own physics state. Recovery, gravity, wind and sphere collisions move the tip each frame. ([paper](https://www.cg.tuwien.ac.at/research/publications/2017/JAHRMANN-2017-RRTG/JAHRMANN-2017-RRTG-draft.pdf))
- A per-blade "force map" stores the bend and a collision strength. That strength fades over time, so trampled grass stays down, then stands up again. ([paper](https://www.cg.tuwien.ac.at/research/publications/2017/JAHRMANN-2017-RRTG/JAHRMANN-2017-RRTG-draft.pdf))
- Per-blade culling: orientation (edge-on blades), frustum, distance (one in n dropped by blade index) and occlusion. ([paper](https://www.cg.tuwien.ac.at/research/publications/2017/JAHRMANN-2017-RRTG/JAHRMANN-2017-RRTG-draft.pdf))
- Numbers on a GTX 780M at 1024 x 768: 43 128 blades drawn of 168 333 visible-patch blades; physics 0.55 ms, culling 1.40 ms, drawing 2.06 ms. Collisions cost about 0.5 ms with 183 spheres. In a 500 k-blade scene, culling took 6.8 ms. ([paper](https://www.cg.tuwien.ac.at/research/publications/2017/JAHRMANN-2017-RRTG/JAHRMANN-2017-RRTG-draft.pdf))
- AMD builds on it with mesh shaders: one thread group per patch, up to 32 blades of 8 vertices each. The blade count falls with distance, the last blade's width fades by the fraction, and the remaining blades get wider. No timings are given. ([GPUOpen](https://gpuopen.com/learn/mesh_shaders/mesh_shaders-procedural_grass_rendering/))

### Unreal: Landscape Grass, Pivot Painter 2, Dynamic Wind

- Landscape Grass sets density in instances per 10 m², with start and end cull distances that fade instances. A cluster fully past the end distance is not drawn. ([Python API](https://docs.unrealengine.com/5.1/en-US/PythonAPI/class/GrassVariety.html))
- Pivot Painter 2 bakes each element's pivot, X axis, parent index and size into textures. The wind function runs the same code once per hierarchy level, four levels, up to 30 000 elements. Gusts and turbulence come from a separate texture. ([Epic docs](https://dev.epicgames.com/documentation/unreal-engine/pivot-painter-tool-2.0-in-unreal-engine))
- Dynamic Wind (experimental, for Nanite foliage) simulates bones on the GPU. Each bone is a spring with sway plus flutter. Plants touched only by global wind share one simulation per wind direction. A plant near a force or push capsule gets its own simulation, up to 256 per mesh, and returns to the shared one after 3 s. ([Epic docs](https://dev.epicgames.com/documentation/unreal-engine/dynamic-wind-for-nanite-foliage-in-unreal-engine))

### SpeedTree wind

- Games mode has three motions: shared sway of the whole tree (slowest), one or two branch levels (cost grows per level), and ripple of leaves along their normals from noise. ([SpeedTree Games wind](https://docs.unity.com/en-us/speedtree-modeler/10/wind-games))
- Gusts have strength, variance and frequency. Trees approach a new strength over a response time. A CPU state manager computes the values and the vertex shader applies them. ([Games wind](https://docs.unity.com/en-us/speedtree-modeler/10/wind-games), [Runtime SDK](https://docs.unity3d.com/speedtree-runtime-sdk/manual/wind-overview.html))

### Interactive grass write-ups

- Render target trails: hidden particles behind the player are captured top-down into a texture of push directions. Grass bends along it. Particle lifetime (5 s in the tutorial) sets how long the trail lasts. A per-actor sphere list is simpler but scales badly with many actors. ([Kodeco](https://www.kodeco.com/6314-creating-interactive-grass-in-unreal-engine-4))
- Persistent trails ping-pong two targets. The capture must snap to whole texels as it follows the player, or the trail blurs. ([Kodeco snow trails](https://www.kodeco.com/5760-creating-snow-trails-in-unreal-engine-4))
- *Secondary:* Red Dead Redemption 2 uses a 4096² trail map over 48 m for mud and ages it with a blur each frame. A uniform array of nearby players costs under 0.1 ms in one browser meadow. ([csarko.sh](https://csarko.sh/research/grass-and-trail-realism))

### Zelda and Genshin

We found no credible technical breakdown of grass in *Breath of the Wild*, *Tears of the Kingdom* or *Genshin Impact*. Community posts guess at low-poly blade meshes and sine wind. ([ResetEra](https://www.resetera.com/threads/zelda-breath-of-the-wild-the-technical-analysis.8197), [Unreal forum](https://forums.unrealengine.com/t/botw-grass-style/437647)) We treat them as art references only.

## 2. Comparison

| Technique | How it works | Cost | Catch |
|---|---|---|---|
| Blades built on the GPU, stateless (Tsushima) | Compute makes blade records per tile, vertex shader builds Bézier blades | *Secondary:* 83 k blades, 2.5 ms PS4 | Grass only; no memory of trampling; far field needs a texture |
| Blades with per-blade physics (Jahrmann) | Stored tip state, springs, sphere collisions | 0.5 ms physics + 1.4 ms culling for ~170 k blades (2017 laptop GPU) | Memory per blade; state must stream with tiles |
| Mesh-shader patches (AMD) | One workgroup per patch, blade count by distance | Not published | Needs mesh shaders on every target; our draws are indirect vertex draws today |
| Instanced grass meshes (Horizon) | 20-36 triangle clumps, three LODs | Not published per pass | Less control per blade; alpha overdraw needs a depth pass |
| Global wind field (Horizon) | Compute field around camera, springs by category | ~150 µs | Field resolution unknown |
| Analytic wind + vorticles (Tsushima) | Vector + scrolling noise; sphere emitters summed | "Small fraction" of PS4 compute | Brute-force sum limits count |
| Baked motion levels (Horizon, SpeedTree) | Bend by height, branch by trunk distance, leaf flutter | Vertex math only | Needs baked data per vertex |
| Pivot Painter hierarchies | Pivots and parents in textures, 4 levels | Four passes of wind math per vertex | Authoring tool needed |
| Bone springs (Unreal Dynamic Wind) | GPU springs per bone, shared sims, promotion near forces | Budget of 256 own sims per mesh | Experimental; skinned instances |
| Push texture around camera | Interactors stamp; texture decays; grass reads it | One small texture pass | Must snap to texels; range limited |
| Sphere list | Grass loops over nearby spheres | Under 0.1 ms for a few (secondary) | Cost grows per interactor; no trail |
| Cut buffer (Yōtei) | Weapon sweeps drawn into a buffer, plants sample it | Not published | Gameplay needs it on the CPU too |

## 3. Recommendation for Moon

The simplest design that fits our renderer is Tsushima's stateless GPU grass, Horizon's baked motion for plants and trees, one analytic wind shared by all, and a decaying push texture. Every piece is small and stands alone.

**Grass blades.**
- One compute pass per frame over the terrain chunks near the camera. Each thread hashes its grid cell into one blade. No blade is stored in memory.
- It reads the chunk's grass maps, then culls by frustum, distance and the depth pyramid we already build for R.64. Survivors go into a blade buffer with an indirect count, drawn by our existing `vkCmdDrawIndexedIndirectCount` path.
- Blade LOD uses R.22's rule: the blade's width projected to pixels picks 15 or 7 vertices. Density halves in rings as distance doubles. Past the last ring, the terrain shader tints toward the grass top color. Far grass shrinks into the ground, as Horizon does, so the edge does not pop.
- Clumps come from a hashed Voronoi cell, as in Tsushima. Flowers use the same pass as another blade kind with a small card or mesh.
- Mesh shaders come later, if profiling shows the vertex path is the limit.

**Bushes and trees.**
- These are ordinary scattered instances (R.28). Culling (R.64), LOD by pixel error (R.22) and far impostors are reused as they are.
- Motion follows Horizon's three levels. Bend scales with height. Branch sway scales with distance to the trunk. Leaf flutter is noise along the normal. The Blender export bakes these as two vertex weights (trunk distance, branch distance) plus a per-branch phase.
- Each instance samples the wind once at its center. Pivot Painter hierarchies are skipped.

**One wind for everything.**
- One analytic wind function, written once in C++ and once in Slang, gives the same answer on CPU and GPU. Its inputs are direction, speed, gust strength, gust scale, turbulence and time.
- Gusts are noise scrolled along the wind direction, so a gust front visibly crosses the field. A second, faster noise adds flutter.
- The CPU side serves cloth, particles, sound and gameplay. The GPU side serves grass, plants and trees.
- Phase 6.7 owns the wind state: weather sets direction and strength, and Atmosphere's clouds read the same function. G.3 builds only the function and a debug panel to set it. *Guess:* if 6.7 is not built yet, the wind state lives in a small World subsystem that 6.7 later takes over.
- Local wind sources (explosions, a swing) wait. Later they can be a short sphere list like vorticles, summed into the same function.

**Interaction: push texture.**
- A camera-centered texture covers about 64 m at 256² (25 cm per texel); *guess*, to be tuned in the benchmark. It holds a push direction and strength per texel.
- Each frame a small compute pass does three things. It shifts the texture when the camera crosses a texel, snapping to whole texels. It fades every texel toward zero, which is the recovery. It stamps a capsule or sphere for every character, enemy and projectile from a GPU list.
- Grass reads one texel at its root and bends its tip away. Bushes read it at their center.
- This is stateless for grass, so the cost does not grow with blade count. The cost grows with interactors, but only in one small pass.
- Per-blade physics (Jahrmann) is skipped: it needs per-blade memory, and the fading texture already gives "stays down, then stands up".

**Cutting and regrowth.**
- Cut grass is gameplay: drops, hiding and saves need it. So a cut mask per terrain chunk lives on the CPU, in world space (25 cm per texel), and is uploaded when it changes.
- Sword sweeps write into it on the CPU, deterministically. The grass pass scales blade height by it and spawns clippings, as Yōtei's cut buffer does.
- Regrowth raises the mask slowly over game time. Only touched chunks store a mask.

**Placement and data per chunk.**
- Painted maps per chunk: grass kind (8 bits) and height or density (8 bits), at 0.5 m per texel. That is 16 KB for a 64 m chunk. Horizon's whole world data, by comparison, was about 4 MB per km².
- The maps are painted in the editor and stream with the terrain chunk. The scatter tool (R.28) gains a "read density map" rule for bushes and flowers.

**Shadows.**
- Grass receives shadows but does not cast into the cascades at first. Animated casters would invalidate our cached shadow pages every frame.
- Later, Tsushima's trick: raise the terrain caster to grass height with a dither, plus a short screen-space contact shadow.
- Bushes and trees cast with a still, opaque caster in the far, cached cascade, and an animated caster only in the near cascade, as Horizon does.

**Skip at first.** Mesh shaders. Per-blade physics. Pivot Painter. A wind fluid grid. Vorticles. Grass on surfaces other than terrain. Grass casting shadows. Bone-spring trees.

## 4. Sandbox scenes, benchmarks and views

Each scene goes in a Sandbox Foliage folder with a benchmark in the all-benchmarks report.

- **Foliage/Field:** 1 km² of grass at three densities. Records blades tested, blades drawn, compute ms, draw ms, and the push-pass ms.
- **Foliage/Crowd:** 1 000 walkers and 200 projectiles cross the field. Records push-pass ms against interactor count.
- **Foliage/Wind:** a strong gust front crosses grass, bushes and trees. Sliders for direction, speed, gust and turbulence. Records wind cost per plant kind.
- **Foliage/Cut:** a scripted sword sweeps rows, then time is sped up for regrowth. Records mask upload size and time.
- **Foliage/Forest:** 20 000 scattered trees and bushes with LODs and impostors. Records shadow cost with still against animated casters.

Debug views, one per optimization (editor view menu plus `show` in games):

- `show wind`: arrows over the ground colored by speed, so a gust is seen moving.
- `show grasspush`: the push texture over the ground, direction as hue, strength as brightness.
- `show grassdensity`: blades per m² as a heat map, LOD rings colored.
- `show grasscull`: blades colored by why they were dropped (frustum, distance, occlusion, cut).
- `show grasscut`: the cut mask and regrowth level.

## 5. Open questions and risks

- **Tsushima numbers.** The 83 k blades and 2.5 ms come from a third-party recap, not the slides. Our own benchmark must set the budget.
- **Thin-blade aliasing.** Thin blades shimmer far away. Tsushima and Horizon lean on temporal anti-aliasing ([Horizon slides](https://media.gdcvault.com/gdc2018/presentations/gilbert_sanders_between_tech_and.pdf)). Open question: do we have it?
- **Cached shadows.** Any animated caster in a cached page forces a redraw. We need a rule for which casters may move.
- **Occlusion.** R.64's pyramid is built after pass 1. Grass culled against it may lag a frame on fast turns. A recap calls occlusion only a marginal gain for grass ([Tiger Abrodi](https://tigerabrodi.blog/grass-in-ghost-of-tsushima)), so it may be skipped.
- **Origin shift.** The push texture and wind noise must shift with the world origin, or grass will jump.
- **Gameplay truth.** Pushes are visual only and may differ per frame rate. Hiding in grass must read the CPU maps, as Tsushima does.
- **Alpha cards.** Flower cards cause overdraw. Horizon's depth-only pass is the fix if it shows up.
- **Prismatiscape internals** are unknown. We have only store text.
- **Stylized art.** Greenhollow's look may want fewer, wider blades than Tsushima's. The art director should set density before we tune.
