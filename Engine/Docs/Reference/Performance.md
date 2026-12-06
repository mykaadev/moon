# Performance

Every technique the engine uses to run fast, what it buys, and its catch. A technique that is not on this page is not in the engine. Each system's own page explains how its techniques work. Measure with [Profiling](Profiling.md) before and after any change.

Measured on an RTX 4060 at 1280x720, Development build, before the shared mesh pages and the kept far cascade:

| Scene | GPU frame | CPU render |
| --- | --- | --- |
| a dozen meshes, sun with shadows | 0.38 ms | under 0.5 ms |
| 10,000 crates and pillars over 400 m | 4.76 ms, 2.65 of it shadows | 1.3 ms |
| 5,000 meshes, a quarter of them 23,000 triangles each | 17.8 ms, 12.7 of it shadows | 1.5 ms |

## Drawing

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Instancing.** Every copy of a mesh shares one instance list; meshes are grouped by mesh and material each frame | ten thousand rocks of six kinds are six lists, not ten thousand | the CPU groups, sorts and copies every mesh every frame, even ones that never move: 0.1 to 0.4 µs each |
| **Shared mesh pages and one multi-draw per page.** Meshes are placed together in large GPU pages (a million vertices, four million indices) by a virtual allocator; each page draws every mesh in it with one indirect multi-draw per view and cascade | draws grow with pages, not with distinct meshes: a scene of twenty mesh kinds is a draw or two per view | a page is allocated whole, so the first mesh costs a full page of video memory; a mesh larger than a page gets a page of its own |
| **Culling on the GPU.** A compute pass tests each copy's bounding sphere against the view's six planes and writes only the visible ones into the draw | the CPU never tests visibility; the camera and every shadow cascade are culled in one pass | no occlusion: a rock behind a hill is still drawn; no grouping, so 100,000 copies are 100,000 tests per view |
| **Indirect draws.** The GPU writes how many copies each mesh section has | no read-back of the culling result | one draw record per mesh section per view inside each multi-draw, empty ones included |
| **One material buffer.** Every mesh's materials sit side by side in one GPU buffer; an instance carries a slot into it instead of its material | five images, scales and a cutoff per section with no growth of the instance, which went from 128 to 112 bytes (16 KB less to write per frame for 1,000 meshes; Outpost benchmark frame median 5.88 ms before, 5.89–5.92 ms after: no change) | a fixed size of 16,384 materials (1.3 MB); materials cannot change while running |
| **Bindless images and buffer addresses.** Shaders reach any image by index and any buffer by pointer | no binding work between draws; a new pass reads any image | one table of 4096 images for everything, each view's own images included |
| **Barriers from tracked use.** Every image and buffer remembers its last use; the pass that uses it next asks for exactly the barrier between the two, over every mip and layer | no barrier guessed too wide or forgotten; a pass needs no knowledge of the one before | passes run in the order they are recorded: nothing is reordered and short-lived images do not share memory until the render graph (R.35) |
| **Write-only mapped memory.** Per-frame data is written straight into GPU-visible memory | no copy step | that memory is very slow to read: code must never read back what it wrote (doing so once made 27,000 meshes run at 24 frames per second instead of 123) |
| **Two frames in flight.** The CPU records a frame while the GPU draws the one before | CPU and GPU work side by side | anything the GPU still uses is freed two frames later, not at once |
| **Dynamic rendering.** Passes start and end without render pass objects | less setup code, any target at any time | none |
| **Tool marks tested in a shader.** Debug lines, points and billboards draw after tonemapping and compare with the scene's depth in their shader | exact display colors and no second depth buffer | a mark hidden by the scene still costs its draw |

## Light and shadows

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Cascaded shadow maps.** The view out to the shadow distance is cut into up to four slices, each with its own map, in one atlas image | sharp shadows near the camera and shadows kilometers away | most of the GPU frame in busy scenes: the near cascades are redrawn every frame |
| **Positions in a stream of their own.** Each mesh page keeps its vertices' positions in one buffer and the rest of each vertex (normal, tangent with its sign, texture point, unpacked floats) in a second; depth passes read the first, lit drawing both | shadow passes read 12 bytes a vertex instead of 48; positions are stored once, so tangents for normal maps cost 4 bytes a vertex (44 to 48 bytes; a page of a million vertices grows from 60 to 64 MB) | lit drawing binds two buffers; 48 bytes a vertex until the attributes are packed (R.47) |
| **The far cascade kept.** With perspective and two or more cascades, the farthest map is kept from frame to frame, snapped around the camera in steps of 1/16 of its width; each of its 8 by 8 regions keeps a sum of hashes of its casters (mesh, exact placement, section), and only the rectangle around regions whose sum changed is drawn again | on Outpost the far cascade costs about 0.6 of the three near ones together, against 1.4 drawn every frame; shadows stay exact where they change | one more 16 MB map per perspective view at the default size; a moving caster redraws its regions every frame; the whole map is redrawn when the camera steps a cell, the origin moves or the sun turns; the sun is rounded to a tenth of a degree, and a sun that steps more than once a second is not kept |
| **Stable cascades.** Each cascade moves in whole texels and keeps its size as the camera turns | shadow edges do not crawl | some texels are spent on the margin |
| **Flattened far casters.** Casters in front of a cascade are pressed onto its near plane | a cascade only needs to be as deep as what it shows | a huge triangle crossing that plane can stretch its shadow |
| **Casters culled per cascade.** Only casters in a cascade's box are drawn into it; the side toward the sun stays open | far cascades skip what they cannot shadow | casters far toward the sun are drawn into every cascade they cross; the tighter cull against the view's slice waits for R.37 |
| **Casters under a texel skipped.** A mesh narrower than about one texel of a cascade is not drawn into it | pebbles and small props cost nothing in the far cascades | a dense field of small casters loses its shadow far away |
| **The sky light as a mean and a change per axis.** Light from all around is three numbers plus a change along each axis per color; a pixel reads it along its normal and its reflection | the sky above and the lit ground below, and metals reflecting the horizon, for about twenty instructions a pixel and no image (Outpost benchmark frame median 5.88 ms before and after) | no shadowing of the sky; one ground color for the whole scene; two even halves only, until the atmosphere fills the same numbers |
| **Point and spot lights culled on the CPU, 32 per view.** Each view keeps the lights whose reach (a ball, or the tight ball around a spot's cone) meets it, nearest the eye first, and hands them to the shader with its constants | per-pixel cost bounded by 32 lights; lights out of view cost nothing on the GPU | every lit pixel walks the whole list, near its lights or not: a 1280×720 view all lit by 8 lights rendered in 0.30–0.32 ms against 0.15–0.16 ms with none, and by 32 in 0.74 ms (R.45's light grid fixes this). Choosing them is cheap: picking 32 of 1,000 lights takes 0.009 ms and of 10,000 0.07 ms on one core, but it allocates and sorts every frame, and lamps inside meshes are gathered again each frame |
| **Lights end at their range.** Light fades out as (1 − (d/r)⁴)² before the range, and a pixel beyond it skips the light | the culling above is exact, and a short range is cheap | not physical near the edge: a light with a short range dims sooner than the inverse square says |
| **The nearest lights win.** Past 32, the lights farthest from the eye are dropped, ties by the order drawn | a bounded cost that is the same every frame | a far light can pop on or off as lights come and go; `Render.Lights.Dropped` counts them |
| **One shared mip chain for bloom.** Light is halved down seven levels and spread back up | wide glows for a small cost (0.1 to 0.4 ms) | seven images per view size |
| **Exposure measured on the GPU.** The average brightness is read from a small image, ignoring the empty sky | no CPU work, no stall | it follows the scene a frame late, by design |
| **Light in physical units with pre-exposure.** Values are scaled by the exposure before they are stored | a 100,000-lux sun and a 0.001-nit sky fit in half-precision images | none in practice |
| **Images shared between views.** Views of one size (the game, each editor pane) share their short-lived light, depth and bloom images, and every view shares one shadow atlas; a view keeps only its exposure and its far cascade's map | memory grows with the panes only by what each must keep; the atlas is 64 MB once, not per view | a size no view drew last frame gives its images back at once, so resizing a pane remakes them each frame of the drag; a view's own state lasts about two seconds unused |

## Large worlds

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Reversed infinite depth.** Depth 1 is near and 0 is infinitely far | precise depth from centimeters to planets, with no far plane | depth tests and clears are the other way round from the usual |
| **Drawing relative to the camera.** The GPU only sees offsets from the eye | nothing near the camera shakes | the subtraction is still done in single precision, so it relies on the moving origin |
| **A moving origin.** When the view camera goes farther than **Origin Shift Distance**, everything moves back to the origin | single-precision locations stay precise anywhere | one pass over every entity on each shift, which recomputes every world transform and redraws the kept far cascade; caches holding locations must move too |
| **Double-precision physics.** The 3D physics keeps world positions in doubles | contacts stay exact far out | the engine side converts at the border |

## World and game code

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Components in packed arrays.** Each component type is one tightly packed array, so a pass over every entity with a component reads memory in order | iterating thousands of entities is fast | reaching one component of one entity is a lookup; prefer passes over loops of lookups |
| **Tick groups.** Work runs in fixed groups (gameplay, physics, late) in a known order | no ordering bugs, simple to reason about | gameplay runs on one thread |
| **Change lists.** `Get`, `Find` and `Each` only read; a write goes through `Edit`, so the world knows what changed; each system takes a list of only the entities whose watched components changed. Physics writes a body's transform and velocity only when they changed, and flipbooks touch a sprite only on a new frame, so the lists stay short | a system that keeps copies of components can update only what changed, instead of comparing all of them | every `Edit` costs a little bookkeeping, even when nobody watches; a list lives as long as the world, so only subsystems start them; physics and drawing do not use them yet |
| **World transforms updated only where something changed.** Each update computes the listed entities and everything under them, and the next step restarts the blending of only what moved | 20,000 transforms (2,000 parents with 9 children each) cost 0.4 µs a step when nothing moves and 13 µs when 1% of the parents move, against 1.01 ms for the full pass before | when nearly everything moves, the bookkeeping makes it slower than a full pass: 1.41 ms against 0.97 ms with every parent moving. Debug builds compare each update with a full one |
| **Subsystems made with their first component.** Each module registers its subsystems; a world makes one only when an entity first uses it | a 2D scene pays nothing for 3D physics | until then the subsystem is not there, so code looks it up where it uses it |
| **A fixed physics step.** Physics steps at a fixed rate, interpolated for drawing | the same history gives the same result | a slow frame runs several steps |
| **Physics sync by comparison.** Each step compares every body's settings and transform with a copy from the last step | correct, and simple | its cost grows with every body, moving or not; a changed setting rebuilds the body |
| **The job system.** Up to eight worker threads (one fewer than the cores); loading, decoding and the physics' inner work run on them. A thread that waits for one job runs only that job's work | the game thread does not wait for disks or decoders; physics uses every core and stays deterministic; a wait never picks up unrelated work | gameplay itself is single-threaded |

## Assets

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Loading on workers.** A mesh or image starts loading the first time it is seen, on a worker; a drawn model's data and images are read in one job | no hitch when something new appears; one read and one error path per model | it draws a few frames later; the physics waits for a mesh that nothing asked for before |
| **One CPU copy of each mesh.** The asset loader reads a model's triangles once and shares them with drawing, physics and the editor; a holder keeps the copy it built from and rebuilds when the loader's copy differs | no second read for collision or picking, and a changed file reaches hulls and picking with no callbacks | the copy stays until a scene loads: 8.1 MB for Outpost's 149,500-triangle terrain |
| **Only the full mesh in video memory.** Simpler levels of detail stay in the CPU copy | no video memory for levels nothing draws yet | far meshes draw at full detail until level-of-detail drawing |
| **A tree of boxes per mesh.** A ray tests only the triangles in the boxes it crosses | a ray into Outpost's terrain takes 1.9 µs instead of 1,650 µs | built on the worker at each load (46 ms for the terrain), and nearly doubles the CPU copy: 3.9 of the terrain's 8.1 MB |
| **Simplified convex hulls.** A hull keeps at most 40 corners, halved until the physics accepts it | fast, reliable collision for rocks and props | hulls of detailed meshes are rounder than the mesh |
| **Mipmaps made in linear light, sRGB formats, 16× anisotropic filtering.** A model's base color images get every smaller size; the texture unit decodes sRGB before filtering; far ground reads a small size | no shimmer at a distance, no decode in the shader, and fewer memory reads: Outpost's benchmark frame went from 8.8–9.0 ms to 8.0–8.2 ms (median, two runs each) | a third more texture memory; the sizes are made on the CPU at each load, on a worker; light goes back to sRGB through a 4096-step table instead of a power per channel, which took a 2048×2048 image from 74 ms to 34–40 ms (best of five runs) |

## Builds

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Shipping builds leave the developer tools out**: the console, debug drawing and Insights' capture | smaller, faster games | anything that needs a console command cannot be tested in Shipping |
| **A fast linker and thin static libraries.** Development and Debug link with mold, else lld; static libraries list their objects instead of copying them | a game relinks in under a second instead of about five; Outpost's libraries went from 523 MB to 2.7 MB | Shipping keeps the default, slower linker; a thin library is useless without the object files beside it |
| **Material images read only when set.** Each of the normal, metal-roughness, occlusion and emissive reads is skipped when the material has no such image; the coordinate's change across the pixel is taken once for all of them | a material with only a color pays for one image read, as before (LightReference frame median 0.333–0.336 ms before, 0.332–0.335 ms after: no change) | a branch per image, which pixels of different materials in one draw may take apart |
| **Cut-outs in their own pipeline.** Materials with an alpha cutoff draw with a shader that may drop pixels; every other mesh draws with one that never does, and cut-outs come after them | opaque pixels keep the GPU's early depth test, so hidden ones are never shaded; `Render.MaskedDraws` counts the cut-out draws. Outpost's 8-second benchmark at 1280×720, two runs: `GPU.Meshes` median 0.71–0.72 ms as it is, 0.82–0.83 ms with every material drawn as a cut-out (GPU frame 1.93–1.94 against 2.07 ms) | cut-out pixels are shaded before the depth test under overdraw; a cut-out adds a pipeline switch, and its batches split from the rest |
| **Back faces culled for one-sided materials.** glTF's `doubleSided` sets the cull mode per run of draws, and mirrored instances flip which way front faces wind | one-sided surfaces skip their hidden half, and a one-sided card seen from behind vanishes, as glTF asks. The speed gain is small where depth already hides back faces: Outpost's benchmark at 1280×720, two runs, read `GPU.Meshes` 0.71–0.72 ms as authored (mostly two-sided, as Blender exports by default) and 0.73–0.74 ms with every material forced one-sided, so no gain there | two-sided materials pay in full; mirrored instances and each face setting split batches, a little more CPU sorting and a few more draw calls in the lit passes; batches sort by page before state, so the shadow pass, which ignores the state, still draws each page in one call, and culls nothing |
| **ccache** when installed | a clean rebuild of unchanged files is a cache read | none |

## Seeing them

Each technique gets a view that shows it at work, in the viewport's view menu beside **Lit**, **Unlit** and **Wireframe**, and as a `show` command in a game. Today there are **Wireframe**, the physics' debug shapes and the light views (`show exposure`, `show probe`, `show lights`).

Until then, Insights shows the rest as counters and zones:

| Technique | What shows it |
| --- | --- |
| Mesh pages, multi-draws, indirect draws | `Render.GpuDraws`, `Render.Meshes`, the `Render.Instances` zone |
| Cascades and the kept far cascade | `Render.CascadesDrawn`, `Render.ShadowRegionsDrawn` (0 while nothing under the kept maps changes), the `GPU.Shadows.0` to `GPU.Shadows.3` zones; `r.ShadowCache false` in the console draws every cascade every frame, to compare |
| The sky light | `show probe` on surfaces facing up, down and sideways; the Sandbox's SkyLight golden-image test checks them in nits |
| Material images | `show probe` on a surface; the Sandbox's MaterialProbes and NormalMap golden-image tests check roughness, metalness and occlusion images, cells and normal images in nits |
| Cut-outs and culled faces | `Render.MaskedDraws`; the Sandbox's Fence golden-image test checks a fence's slats and gaps, a culled one-sided card, a two-sided back and a mirrored row in nits |
| Point and spot lights | `show lights` draws each light's reach; `Render.Lights.Visible` and `Render.Lights.Dropped`; the Sandbox's LocalLights golden-image test checks lamps at 1 m and 2 m, a range that ends and spots inside and outside their cones in nits |
| Change lists and world transforms | `World.TransformsChanged`, the `World.Transforms` zone; Debug builds check each update against a full one |
| Loading and the box trees | the `Gltf.Load`, `Gltf.LoadImages`, `Images.MakeMips` and `Meshes.Finish` zones on the workers, and `Editor.TraceMeshes` for the editor's rays |

The views of draws and instances, culling, levels of detail, mip levels, cascades, regions redrawn, instances uploaded and entities changed wait for one way to add views across the engine (R.36).

## Next

[Profiling](Profiling.md) shows where a frame's time goes. [Rendering in 3D](Rendering3D.md) explains the settings above.
