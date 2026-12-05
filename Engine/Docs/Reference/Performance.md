# Performance

Every technique the engine uses to run fast, what it buys, and its catch. A technique that is not on this page is not in the engine. Each system's own page explains how its techniques work. Measure with [Profiling](Profiling.md) before and after any change.

Measured on an RTX 4060 at 1280x720, Development build:

| Scene | GPU frame | CPU render |
| --- | --- | --- |
| a dozen meshes, sun with shadows | 0.38 ms | under 0.5 ms |
| 10,000 crates and pillars over 400 m | 4.76 ms, 2.65 of it shadows | 1.3 ms |
| 5,000 meshes, a quarter of them 23,000 triangles each | 17.8 ms, 12.7 of it shadows | 1.5 ms |

## Drawing

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Instancing.** Every copy of a mesh shares one draw; meshes are grouped by mesh and material each frame | ten thousand rocks of six kinds cost six draws per view, not ten thousand | the CPU groups, sorts and copies every mesh every frame, even ones that never move: 0.1 to 0.4 µs each |
| **Culling on the GPU.** A compute pass tests each copy's bounding sphere against the view's six planes and writes only the visible ones into the draw | the CPU never tests visibility; the camera and every shadow cascade are culled in one pass | no occlusion: a rock behind a hill is still drawn; no grouping, so 100,000 copies are 100,000 tests per view |
| **Indirect draws.** The GPU writes how many copies each draw has | no read-back of the culling result | one draw per mesh section per view, so draws grow with distinct meshes times views |
| **Bindless images and buffer addresses.** Shaders reach any image by index and any buffer by pointer | no binding work between draws; a new pass reads any image | one table of 4096 images for everything, each view's own images included |
| **Write-only mapped memory.** Per-frame data is written straight into GPU-visible memory | no copy step | that memory is very slow to read: code must never read back what it wrote (doing so once made 27,000 meshes run at 24 frames per second instead of 123) |
| **Two frames in flight.** The CPU records a frame while the GPU draws the one before | CPU and GPU work side by side | anything the GPU still uses is freed two frames later, not at once |
| **Dynamic rendering.** Passes start and end without render pass objects | less setup code, any target at any time | none |

## Light and shadows

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Cascaded shadow maps.** The view out to the shadow distance is cut into up to four slices, each with its own map, in one atlas image | sharp shadows near the camera and shadows kilometers away | most of the GPU frame in busy scenes: every cascade is redrawn every frame, with every caster's full mesh |
| **Stable cascades.** Each cascade moves in whole texels and keeps its size as the camera turns | shadow edges do not crawl | some texels are spent on the margin |
| **Flattened far casters.** Casters in front of a cascade are pressed onto its near plane | a cascade only needs to be as deep as what it shows | a huge triangle crossing that plane can stretch its shadow |
| **Casters culled per cascade.** Only casters in a cascade's box are drawn into it; the side toward the sun stays open | far cascades skip what they cannot shadow | casters far toward the sun are drawn into every cascade they cross |
| **One shared mip chain for bloom.** Light is halved down seven levels and spread back up | wide glows for a small cost (0.1 to 0.4 ms) | seven images per view |
| **Exposure measured on the GPU.** The average brightness is read from a small image, ignoring the empty sky | no CPU work, no stall | it follows the scene a frame late, by design |
| **Light in physical units with pre-exposure.** Values are scaled by the exposure before they are stored | a 100,000-lux sun and a 0.001-nit sky fit in half-precision images | none in practice |
| **Images per view.** Every view (the game, each editor pane) has its own light, depth, shadow and bloom images | views never wait for each other | memory: the shadow atlas alone is 64 MB per view at the default size |

## Large worlds

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Reversed infinite depth.** Depth 1 is near and 0 is infinitely far | precise depth from centimeters to planets, with no far plane | depth tests and clears are the other way round from the usual |
| **Drawing relative to the camera.** The GPU only sees offsets from the eye | nothing near the camera shakes | the subtraction is still done in single precision, so it relies on the moving origin |
| **A moving origin.** When the view camera goes farther than **Origin Shift Distance**, everything moves back to the origin | single-precision locations stay precise anywhere | one pass over every entity on each shift, which recomputes every world transform; caches holding locations must move too |
| **Double-precision physics.** The 3D physics keeps world positions in doubles | contacts stay exact far out | the engine side converts at the border |

## World and game code

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Components in packed arrays.** Each component type is one tightly packed array, so a pass over every entity with a component reads memory in order | iterating thousands of entities is fast | reaching one component of one entity is a lookup; prefer passes over loops of lookups |
| **Tick groups.** Work runs in fixed groups (gameplay, physics, late) in a known order | no ordering bugs, simple to reason about | gameplay runs on one thread |
| **Change lists.** A write goes through `Edit`, so the world knows what changed; each system takes a list of only the entities whose watched components changed | a system that keeps copies of components can update only what changed, instead of comparing all of them | every `Edit` costs a little bookkeeping, even when nobody watches; a write that skips `Edit` is missed |
| **World transforms updated only where something changed.** Each update computes the listed entities and everything under them, and the next step restarts the blending of only what moved | 20,000 transforms (2,000 parents with 9 children each) cost 0.4 µs a step when nothing moves and 13 µs when 1% of the parents move, against 1.01 ms for the full pass before | when nearly everything moves, the bookkeeping makes it slower than a full pass: 1.41 ms against 0.97 ms with every parent moving. Debug builds compare each update with a full one |
| **A fixed physics step.** Physics steps at a fixed rate, interpolated for drawing | the same history gives the same result | a slow frame runs several steps |
| **Physics sync by comparison.** Each step compares every body's settings and transform with a copy from the last step | correct, and simple | its cost grows with every body, moving or not; a changed setting rebuilds the body |
| **The job system.** Up to eight worker threads (one fewer than the cores); loading, decoding and the physics' inner work run on them | the game thread does not wait for disks or decoders; physics uses every core and stays deterministic | gameplay itself is single-threaded |

## Assets

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Loading on workers.** A mesh or image starts loading the first time it is seen, on a worker | no hitch when something new appears | it draws a few frames later; the physics reads a mesh on the game thread when nothing asked for it before |
| **One CPU copy of each mesh.** The asset loader reads a model's triangles once and shares them with drawing, physics and the editor | no second read for collision or picking | the copy stays until a scene loads: 8.1 MB for Outpost's 149,500-triangle terrain |
| **A tree of boxes per mesh.** A ray tests only the triangles in the boxes it crosses | a ray into Outpost's terrain takes 1.9 µs instead of 1,650 µs | built on the worker at each load (46 ms for the terrain), and nearly doubles the CPU copy: 3.9 of the terrain's 8.1 MB |
| **Simplified convex hulls.** A hull keeps at most 40 corners, halved until the physics accepts it | fast, reliable collision for rocks and props | hulls of detailed meshes are rounder than the mesh |
| **Mipmaps made in linear light, read with 16× anisotropic filtering.** A model's base color images get every smaller size; far ground reads a small one | no shimmer at a distance, and fewer memory reads: Outpost's benchmark frame went from 8.8–9.0 ms to 8.0–8.2 ms (median, two runs each) | a third more texture memory; the sizes are made on the CPU at each load, on a worker; light goes back to sRGB through a 4096-step table instead of a power per channel, which took a 2048×2048 image from 74 ms to 34–40 ms (best of five runs) |

## Builds

| Technique | What it buys | The catch |
| --- | --- | --- |
| **Shipping builds leave the developer tools out**: the console, debug drawing and Insights' capture | smaller, faster games | anything that needs a console command cannot be tested in Shipping |

## Seeing them

Each technique gets a view that shows it at work, in the viewport's view menu beside **Lit**, **Unlit** and **Wireframe**, and as a `show` command in a game. Today there are **Wireframe**, the physics' debug shapes and the light views (`show exposure`, `show probe`); views of draws, culling, levels of detail, mip levels, cascades and cached shadows come with the work that is under way.

## Next

[Profiling](Profiling.md) shows where a frame's time goes. [Rendering in 3D](Rendering3D.md) explains the settings above.
