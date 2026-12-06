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
| **A stream of positions for shadows.** Each mesh page keeps its vertices' positions in a buffer of their own, which the depth passes read | shadow passes read 12 bytes a vertex instead of the whole vertex | every mesh's positions are stored twice in video memory |
| **The far cascade kept.** With perspective and two or more cascades, the farthest map is kept from frame to frame, snapped around the camera in steps of 1/16 of its width; each of its 8 by 8 regions keeps a sum of hashes of its casters (mesh, exact placement, section), and only the rectangle around regions whose sum changed is drawn again | on Outpost the far cascade costs about 0.6 of the three near ones together, against 1.4 drawn every frame; shadows stay exact where they change | one more 16 MB map per perspective view at the default size; a moving caster redraws its regions every frame; the whole map is redrawn when the camera steps a cell, the origin moves or the sun turns; the sun is rounded to a tenth of a degree, and a sun that steps more than once a second is not kept |
| **Stable cascades.** Each cascade moves in whole texels and keeps its size as the camera turns | shadow edges do not crawl | some texels are spent on the margin |
| **Flattened far casters.** Casters in front of a cascade are pressed onto its near plane | a cascade only needs to be as deep as what it shows | a huge triangle crossing that plane can stretch its shadow |
| **Casters culled per cascade.** Only casters in a cascade's box are drawn into it; the side toward the sun stays open | far cascades skip what they cannot shadow | casters far toward the sun are drawn into every cascade they cross; the tighter cull against the view's slice waits for R.37 |
| **Casters under a texel skipped.** A mesh narrower than about one texel of a cascade is not drawn into it | pebbles and small props cost nothing in the far cascades | a dense field of small casters loses its shadow far away |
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
| **Change lists.** `Get`, `Find` and `Each` only read; a write goes through `Edit`, so the world knows what changed; each system takes a list of only the entities whose watched components changed. Physics writes a body's transform and velocity only when they changed, and flipbooks touch a sprite only on a new frame, so the lists stay short | a system that keeps copies of components can update only what changed, instead of comparing all of them | every `Edit` costs a little bookkeeping, even when nobody watches; a list lives as long as the world, so only subsystems start them; drawing does not use them yet |
| **World transforms updated only where something changed.** Each update computes the listed entities and everything under them, and the next step restarts the blending of only what moved | 20,000 transforms (2,000 parents with 9 children each) cost 0.4 µs a step when nothing moves and 13 µs when 1% of the parents move, against 1.01 ms for the full pass before | when nearly everything moves, the bookkeeping makes it slower than a full pass: 1.41 ms against 0.97 ms with every parent moving. Debug builds compare the last update of each step with a full one |
| **Subsystems made with their first component.** Each module registers its subsystems; a world makes one only when an entity first uses it | a 2D scene pays nothing for 3D physics | until then the subsystem is not there, so code looks it up where it uses it |
| **A fixed physics step.** Physics steps at a fixed rate, interpolated for drawing | the same history gives the same result | a slow frame runs several steps |
| **Physics sync from change lists.** The world brings world transforms up to date just before the physics; the physics then takes only the entities on its change list (transform, body, collider, wheel changed) and compares each with its copy | the take costs what changed: 20,000 static boxes and 300 falling balls went from 3.3 ms to 0.034 ms a step while falling, and from 3.2 ms to under 0.001 ms at rest, now that wheels are looked at only when listed. The 2D physics does the same: 20,000 static boxes and 300 falling balls went from 2.0 ms to 0.04 ms while falling, and from 1.9 ms to under 0.001 ms at rest; Moon Miner with 2,000 rocks and 3,000 debris, which keep moving, went from 4.2 ms to 4.0 ms a fixed step (median) | a moving body comes back on the list every step, from its own write-back, and its compare finds nothing to do; one more transform update runs before the physics |
| **Bodies changed in place.** A changed setting is set on the body with its own setter; only a new shape, sensor flag or hull scale makes the shapes again, on the same body | a body keeps sleeping, touching, its joints and its id: a resting ball given a new damping is taken once and sleeps on (before, it was destroyed, made again and woke up) | Box3D sets fast turning (wheels) only when it makes a body, so a wheel added or removed, and a height field's new size, still make the body again |
| **Kinematic bodies moved to a target.** A kinematic body whose transform gameplay moves gets the velocity that reaches the new place in one step, then its own velocities back | riders are carried and pushes are correct: a crate on a lift moved 2 cm a step rides along (before, the lift jumped under it) | a jump that should carry nothing needs `bTeleport`; a sleeping body is woken by every move, since Box3D drops a move too slow to wake it, so a slowly moving platform never sleeps |
| **Switched-off bodies disabled.** A switched off entity's body leaves the physics world and comes back as it was | no remake for pooled entities | the body's memory is kept while it is off; disabling is not cheap in Box3D either, so pool by moving out of reach when toggling every frame |
| **Write-back without sorting.** Bodies that the step moved are marked first; a child's place is made relative to its parent's new place, read from the parent's body or kept on it | no depth walk per body and no sort of the moved bodies; with 20,000 bodies the write costs only what moved, under 0.001 ms once all rests | a body under plain entities walks up to the nearest moved body or the root, each time |
| **Contact events only for listeners.** Only the shapes of a body with `FBody3DEvents` ask the physics for touch events; sensors still report every body | the physics neither reports nor tracks the touches nobody hears, and each touch it tracks is found by a walk over the touching pairs, so the saving grows with the number of resting bodies. At 300 balls landing on 20,000 static boxes it is within noise: 0.30 ms a step with no ball listening and with every ball listening (before: 0.30 ms) | `IsTouching`, `GetTouching`, `GetContacts` and the contacts view see only touches with a listener; a body that starts listening has its shapes made again so it hears what it rests on |
| **The job system.** Up to eight worker threads (one fewer than the cores); loading, decoding and the physics' inner work run on them. A thread that waits for one job runs only that job's work | the game thread does not wait for disks or decoders; physics uses every core and stays deterministic; a wait never picks up unrelated work | gameplay itself is single-threaded |

## Assets

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Loading on workers.** A mesh or image starts loading the first time it is seen, on a worker; a drawn model's data and images are read in one job | no hitch when something new appears; one read and one error path per model | it draws a few frames later; the physics waits for a mesh that nothing asked for before |
| **One CPU copy of each mesh.** The asset loader reads a model's triangles once and shares them with drawing, physics and the editor; a holder keeps the copy it built from and rebuilds when the loader's copy differs | no second read for collision or picking, and a changed file reaches hulls and picking with no callbacks | the copy stays until a scene loads: 8.1 MB for Outpost's 149,500-triangle terrain |
| **Only the full mesh in video memory.** Simpler levels of detail stay in the CPU copy | no video memory for levels nothing draws yet | far meshes draw at full detail until level-of-detail drawing |
| **A tree of boxes per mesh.** A ray tests only the triangles in the boxes it crosses | a ray into Outpost's terrain takes 1.9 µs instead of 1,650 µs | built on the worker at each load (46 ms for the terrain), and nearly doubles the CPU copy: 3.9 of the terrain's 8.1 MB |
| **Collision made per mesh, on workers.** A physics step that meets new Mesh colliders reads their meshes side by side, makes each mesh's pieces, hull or triangles on a worker of its own, and waits once; every body using the mesh shares the result | no collision built mesh after mesh on the game thread, and 20,000 rocks of one mesh build it once. Building once: the habitat's triangles 9.7–14 ms, the hangar's 3.6 ms, a light mast's 2.0 ms, side by side instead of one after another. Outpost's first step stays 22–26 ms (22 ms before): its mesh work is 4–6 ms (`Physics3D.Cook`); the rest is the terrain's height field, 19 ms on the game thread | built again on every run until built collision is saved; a collider spawned later makes its step wait for its own mesh; height fields are still read and built on the game thread |
| **New mesh copies noticed by a count.** The asset loader counts every mesh that gets new data; the physics looks for meshes with a new copy only when the count moved since its last look | a take costs one compare instead of one loader lookup per mesh ever collided, every fixed step and editor frame | while meshes stream in, every take that follows a read still looks at all of them |
| **Mass once per body.** A body's shapes are made without updating its mass; the mass and rotational inertia are summed once, after the last shape, and checked against single precision first | a body of N collision pieces sums its mass once instead of N times; a huge dynamic body is made lighter instead of stopping the game in an assertion. Not measurable on today's content, whose bodies have 1 to 3 pieces; Outpost's content check, which stopped at the dynamic terrain before, runs in about 0.2 s | the check sums the inertia a second time, in double precision, for each dynamic body made or changed |
| **Triangle collision for static meshes.** A static Mesh collider whose art gives no collision pieces collides on the mesh's own triangles, welded so neighbors share edges | the exact shape: no air between a mast's legs, a hollow hangar a rover drives into. Outpost's fixed steps, with its scattered rocks, props and buildings on triangles, stay 0.11–0.13 ms a frame against 0.13–0.18 ms with every static mesh on hulls (`-Benchmark=15`, two runs each, on a busy machine): a static shape costs only when something touches it | costs more to build than a hull (the habitat: 9.7–14 ms for its triangles against 1.3–1.8 ms for a hull) and more per contact; static bodies only; the triangles are a second copy of the mesh, in meters |
| **Simplified convex hulls.** A hull keeps at most 40 corners, halved until the physics accepts it | fast, reliable collision for rocks and props | hulls of detailed meshes are rounder than the mesh |
| **Mipmaps made in linear light, sRGB formats, 16× anisotropic filtering.** A model's base color images get every smaller size; the texture unit decodes sRGB before filtering; far ground reads a small size | no shimmer at a distance, no decode in the shader, and fewer memory reads: Outpost's benchmark frame went from 8.8–9.0 ms to 8.0–8.2 ms (median, two runs each) | a third more texture memory; the sizes are made on the CPU at each load, on a worker; light goes back to sRGB through a 4096-step table instead of a power per channel, which took a 2048×2048 image from 74 ms to 34–40 ms (best of five runs) |

## Builds

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Shipping builds leave the developer tools out**: the console, debug drawing and Insights' capture | smaller, faster games | anything that needs a console command cannot be tested in Shipping |
| **A fast linker and thin static libraries.** Development and Debug link with mold, else lld; static libraries list their objects instead of copying them | a game relinks in under a second instead of about five; Outpost's libraries went from 523 MB to 2.7 MB | Shipping keeps the default, slower linker; a thin library is useless without the object files beside it |
| **ccache** when installed | a clean rebuild of unchanged files is a cache read | none |

## Seeing them

Each technique has a view that shows it at work, in the viewport's **Show** menu and as a `show` command in a game ([Views](Rendering3D.md#views)), and an Insights counter where a number helps:

| Technique | View | Counter |
| --- | --- | --- |
| Mesh pages, multi-draws, indirect draws | `show draws`, `show instances` | `Render.GpuDraws`, `Render.Meshes`, the `Render.Instances` zone |
| Culling on the GPU | `show culling.freeze` | `Render.VisibleInstances`; `Render.Meshes` minus it is what culling dropped |
| Cascades | `show cascades` | `Render.CascadesDrawn`, the `GPU.Shadows.0` to `GPU.Shadows.3` zones |
| The kept far cascade | `show shadow.regions` | `Render.ShadowRegionsDrawn`, 0 while nothing under the kept map changes; `r.ShadowCache false` draws every cascade every frame, to compare |
| Mipmaps | `show mips` | none |
| Change lists and world transforms | `show moved` | `World.TransformsChanged`, the `World.Transforms` zone; Debug builds check the last update of each step against a full one |
| Overdraw | `show complexity` | none |
| Physics sync | `show moved` for the moved transforms it takes | `Physics3D.Taken` and `Physics2D.Taken` (0 for a world at rest), the `Physics3D.Take`, `Physics3D.Step`, `Physics3D.Write` zones and their `Physics2D` twins |
| Collision per mesh and triangle collision | `show colliders`: authored pieces in full, made triangles (at most 2,000 a mesh) or hulls dimmer | `Physics3D.Shapes`, the `Physics3D.Cook` zone (0 once every mesh is made) |
| Sleeping bodies | the Sleeping Bodies overlay waits (R.44) | `Physics2D.AwakeBodies`, `Physics3D.AwakeBodies` |
| Loading and the box trees | none | the `Gltf.Load`, `Gltf.LoadImages`, `Images.MakeMips` and `Meshes.Finish` zones on the workers, and `Editor.TraceMeshes` for the editor's rays |

The views themselves:

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Views in pipelines of their own.** A view mode draws meshes through the mesh shader's debug entry point, never through the lit one | views cost nothing while they are off: Outpost's benchmark frame took 5.90 and 6.18 ms before them and 6.00 ms twice after (median, 30 seconds a run), within the noise of a shared machine | three more mesh pipelines and a second sprite pipeline are built at start |
| **Wireframe on the GPU.** The meshes draw again as lines, filled by the GPU, tested only against each other | no CPU walk over the triangles: 3,000 frames of the Sandbox editor took 1.84 s against 1.78 s Lit, where the old CPU lines took 2.24 s against 1.81 s | the lines' width and look vary between GPUs; the device must offer non-solid fill; with no filled depth first, back edges show through every surface |
| **Counting what the camera sees.** Each wave of culling threads adds its kept instances to a counter in GPU memory with one atomic add; four bytes are copied out after culling and read two frames late | the number culling dropped, with no wait on the GPU and no atomic across the bus per instance: Outpost's benchmark frame took 6.67 and 6.40 ms with one add per instance into read-back memory, and 6.25 and 6.11 ms after (average, 30 seconds a run); with 10,000 more crates, 20.26 and 20.38 ms against 20.22 and 20.54 ms, within the noise of a shared machine | one add per wave and a small copy each frame; the GPU must offer wave ballots; Shipping makes no counter and culling skips the count |

## Next

[Profiling](Profiling.md) shows where a frame's time goes. [Rendering in 3D](Rendering3D.md) explains the settings above.
