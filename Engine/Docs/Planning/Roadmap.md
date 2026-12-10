# Roadmap

✅ done · ⬜ to do · ➖ not needed

Game first: the engine grows out of Moon Miner, and Moon Miner grows until it uses every part of the engine.

### Phase 1: Foundations

| # | Feature | Needs | Engine | Editor | Moon Miner | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1.1 | Toolchain, window, input, logging, math, engine-owned core types | ➖ | ✅ | ➖ | ✅ | ✅ | ✅ |
| 1.2 | Standalone engine, game projects, templates, the Launcher | 1.1 | ✅ | ➖ | ✅ | ✅ | ✅ |
| 1.3 | UI layer on ImGui: style, widgets, docking, saved layouts | 1.1 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 1.4 | World: entities, components, behaviors, subsystems, tick groups | 1.1 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 1.5 | Input actions, settings in layers, the console | 1.1 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 1.6 | Reflection (`MPROPERTY`), TOML, scenes with one file per object | 1.4 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 1.7 | Commands, undo, the palette, `<Project>CLI` | 1.6 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 1.8 | Prefabs: instances, overrides, nesting, scenes in scenes | 1.6 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 1.9 | The editor: viewport, Outliner, Details, Content Browser, Play | 1.7 | ➖ | ✅ | ✅ | ✅ | ✅ |
| 1.10 | 2D physics on Box2D, audio, flipbooks, game UI from data, tweens | 1.4 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 1.11 | Job system, texture loading on workers, render snapshot | 1.4 | ✅ | ➖ | ✅ | ✅ | ✅ |
| 1.12 | Insights capture, trace files, debug drawing | 1.3 | ✅ | ✅ | ✅ | ✅ | ✅ |

### Phase 2: Finish behaviors

| # | Feature | Needs | Engine | Editor | Moon Miner | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 2.1 | Behaviors on entities, with their life | 1.6 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 2.2 | Behavior blocks in Details: Enabled in the header, components first, Behaviors in **Add** | 2.1 | ➖ | ✅ | ➖ | ✅ | ✅ |
| 2.3 | `OnValidate` | 2.1 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 2.4 | Subsystem settings in World and Project Settings | 1.6 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 2.5 | Behaviors read input | 1.5 | ✅ | ➖ | ✅ | ✅ | ✅ |
| 2.6 | Touch events on bodies, unbound automatically | 1.10 | ✅ | ➖ | ✅ | ✅ | ✅ |
| 2.7 | References to behaviors; two of one type on an entity | 2.1 | ✅ | ✅ | ✅ | ✅ | ✅ |

### Phase 3: Moon Miner on behaviors

| # | Feature | Needs | Engine | Editor | Moon Miner | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 3.1 | Ship, rocks, debris and base as behaviors; the run as a subsystem | 2.6 | ➖ | ➖ | ✅ | ✅ | ✅ |
| 3.2 | The run spawns from prefabs; tuning on behavior properties | 3.1 | ✅ | ➖ | ✅ | ✅ | ✅ |
| 3.3 | `TAssetRef<T>`; behaviors play their own sounds; loops pause with the world | 3.1 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 3.4 | Rules, cheats, volumes, colors and key hints in data | 2.4 | ✅ | ➖ | ✅ | ✅ | ✅ |

### Phase 4: Close half-built systems

| # | Feature | Needs | Engine | Editor | Moon Miner | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 4.1 | Id map, children index, undo by `FEntityId` | 1.7 | ✅ | ✅ | ➖ | ✅ | ✅ |
| 4.2 | Copies through reflection: instances, paste, duplicate, prefab create | 4.1 | ✅ | ✅ | ➖ | ✅ | ✅ |
| 4.3 | Editor per-frame costs: Outliner, Instances | 4.1 | ➖ | ✅ | ➖ | ✅ | ✅ |
| 4.4 | The scene's plane everywhere; bodies under parents; side view | 1.10 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 4.5 | One camera type for 2D and 3D views | 4.4 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 4.6 | Game UI on the UI layer: scaling, mouse | 1.3 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 4.7 | Flipbooks play while editing; prefab Simulate; fake view modes removed | 1.8 | ✅ | ✅ | ➖ | ✅ | ✅ |
| 4.8 | Save games in slots; Moon Miner's best score | 1.6 | ✅ | ➖ | ✅ | ✅ | ✅ |
| 4.9 | Insights viewer: sessions, channels, live link, counters, log | 1.12 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 4.10 | Drag preview: the dragged asset shows in the view under the mouse | 1.9 | ➖ | ✅ | ➖ | ✅ | ✅ |
| 4.11 | Build gaps: `Build.bat --target`, third-party headers as `SYSTEM`, reconfigure after a move | 1.2 | ✅ | ➖ | ➖ | ➖ | ✅ |
| 4.12 | Debug text in the world, timed shapes | 1.12 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 4.13 | Benchmark mode: thousands of rocks and debris in Moon Miner, scripted, measured, from the command line | 4.12 | ✅ | ➖ | ✅ | ✅ | ✅ |
| 4.14 | Exit check: every engine feature has a use in Moon Miner | 4.13 | ➖ | ➖ | ✅ | ✅ | ✅ |

### Phase 5: 3D renderer and 3D physics

The engine draws and simulates in 3D, for thousands of things at once and at the size of planets, and measures every pass on the GPU.

| # | Feature | Needs | Engine | Editor | Samples | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 5.1 | Our own Vulkan renderer (volk, VMA): frames in flight, GPU timings of every pass in Insights, debug labels; sprites, text and the UI move onto it | 4.5 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 5.2 | Shaders in Slang, compiled to SPIR-V when building, reloaded while running | 5.1 | ✅ | ➖ | ➖ | ✅ | ✅ |
| 5.3 | Light in physical units: lux and nits, a camera with exposure (EV100), auto exposure, AgX and PBR Neutral tonemapping, SDR output | 5.2 | ✅ | ✅ | ➖ | ✅ | ✅ |
| 5.4 | Static meshes from glTF, physically based materials, a sun and ambient light, depth | 5.3 | ✅ | ✅ | ➖ | ✅ | ✅ |
| 5.5 | Bindless resources, indirect and instanced drawing, GPU culling, for thousands of meshes | 5.4 | ✅ | ➖ | ➖ | ✅ | ✅ |
| 5.6 | Large worlds: positions in double precision, drawing relative to the camera, reversed depth | 5.4 | ✅ | ✅ | ➖ | ✅ | ✅ |
| 5.7 | 3D physics on Box3D, in its own module: bodies, colliders, touch events, in large worlds | 5.6 | ✅ | ✅ | ➖ | ✅ | ✅ |
| 5.8 | The 3D editor view: perspective navigation, 3D gizmos, picking meshes | 5.4 | ➖ | ✅ | ➖ | ✅ | ✅ |
| 5.9 | Shadows from the sun over long distances, bloom | 5.5 | ✅ | ➖ | ➖ | ✅ | ✅ |
| 5.10 | Tools to test light: false-color exposure, a brightness probe in nits and EV, a reference scene, golden-image tests | 5.3 | ✅ | ✅ | ➖ | ✅ | ✅ |

### Before Phase 6: the reviews

Everything the teams who built Phase 5 and Outpost asked for in their [reviews](Reviews/README.md), done before Atmosphere. Each field has its own engineer; contrarian reviewers argue over every design and every change, for simplicity first. When the debate moves or reshapes a request, it gets a row of its own here. Wave 1 lays foundations, wave 2 builds on them, wave 3 rebuilds Outpost on the result, wave 4 documents everything.

| # | Feature | Wave | Engine | Editor | Samples | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| R.1 | Change tracking in the world: change lists of the components that changed, and world transforms updated only where something moved; physics and rendering read them in R.24 and R.21 | 1 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.2 | Reflection: lists of structs, edit conditions, units; a warning when a scene file names a field that does not exist | 1 | ✅ | ✅ | ➖ | ✅ | ✅ |
| R.3 | Typed game settings in an asset that the project names | 1 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.4 | Modules register their own components, debug categories and subsystems; a scene runs only the subsystems it uses | 1 | ✅ | ➖ | ✅ | ✅ | ✅ |
| R.5 | Procedural components run in the edit world, so a scatter shows in the editor | 1 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.6 | Assets below the renderer: glTF and images read without the Engine module; mesh data kept once on the CPU with a bounding volume tree; loaded on workers, shared and counted | 1 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.7 | glTF import, fuller: node tree with names and sockets, tangents, correct normals under scale, sections merged by material, collision and LOD nodes, an import report in the asset browser | 1 | ✅ | ✅ | ➖ | ✅ | ✅ |
| R.8 | Textures: mipmaps, sRGB formats, anisotropic filtering, 16-bit images read for the CPU, large images (block compression moved to R.31; 16-bit images on the GPU wait for the terrain in R.27) | 1 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.9 | A small render graph: barriers, layouts and short-lived images derived from what each pass reads and writes; views of one scene share its shadow map; pipelines know their shader files. Built as barriers from each resource's tracked last use and scratch images shared by size; the graph that reorders passes moved to R.35 | 1 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.10 | Depth-tested 3D lines, points and screen-facing quads in the renderer, with an on-top option. Tests: the Sandbox's LocalLightsReach golden image, whose reach lines fail it when drawn over the cards; a frame test of a gameplay line's and point's size and on-top choice | 1 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.11 | Cheaper shadows: far cascades cached, casters smaller than a texel skipped. The far cascade is kept and redrawn by region (`r.ShadowCache`); culling against the box swept toward the sun moved to R.37 | 1 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.12 | Shared mesh buffers and one multi-draw per view | 1 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.13 | Render settings shared by components and views instead of copied; a scene draws without meshes; a warning for a second sun; trace scopes inside Present | 1 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.14 | The editor viewport split into libraries; the view camera keeps its state private; a pane captures input while flying or dragging. Tests: the view camera's limits, lens and projection, the mouse held only while flying, orbiting or panning in perspective, piloting handed back to its pane | 1 | ➖ | ✅ | ➖ | ✅ | ⬜ |
| R.15 | Editor feel: orbit around the point under the mouse, smooth framing, rotate drags that sum angles, a saved fly speed, placing on the ground, the view saved as a scene camera. Tests: orbiting off the middle, smooth framing, unwrapped ring angles, the fly speed's steps, limits and save mark, the floor picked under a box, a camera written from the view under a moved and turned parent with its lens lines | 1 | ➖ | ✅ | ➖ | ✅ | ⬜ |
| R.16 | Game code gets the 3D view: the last camera view, HUD widgets anchored to world points, lines in the UI painter; a free camera, exposure switch and probe readout in the engine | 1 | ✅ | ➖ | ✅ | ✅ | ✅ |
| R.17 | Faster iteration: only what changed relinks, test folders found at build time. Tests: `Engine.BuildCheck` fails when the static libraries are not thin archives | 1 | ✅ | ➖ | ✅ | ✅ | ✅ |
| R.18 | The full glTF material: normal, occlusion-roughness-metal and emissive images, alpha mask; a per-instance tint and number | 2 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.19 | Point and spot lights, also placed from glTF nodes. In candela with a range; 32 per view, nearest first; no shadows yet (R.47); every pixel walks the list until the light grid (R.48) | 2 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.20 | A hemisphere sky light: different light from the sky and from the ground. One sky light per scene with a Ground Color, lit by the sun; light from all around as a mean and a change per axis; golden-image tests check pixels in nits with probes | 2 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.21 | Instances kept on the GPU and updated from change tracking. Contract: split today's 128-byte instance (world 4×4, tint and emissive scale, sphere, material slot, cell, flags, batch, lasting number, padding) into a primitive record (about 80 B, a 3×4 world) and a 16 B section record (material slot, cell, flags, batch); mesh lights stay resident with their instances. Built: a 96 B primitive (3×4 world, sphere, tint, emissive, lasting number, flags, cell, upload frame) and a 16 B section (primitive, batch, material, level); cell and flags stay on the primitive; the `show uploaded` view | 2 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.49 | Cut-outs finished: holes in their shadows (a masked shadow pipeline; a caster showing another cell, or turning cut out, is reported as a changed caster where it stands, so the kept far cascade redraws its region; a golden test changes a still caster's cell) and mipmaps that keep a cut-out's coverage, keyed by image, color space and cutoff (moved out of R.18) | 2 | ✅ | ➖ | ✅ | ✅ | ✅ |
| R.22 | Levels of detail for meshes and shadow casters, chosen in GPU culling. Built with R.27: every level uploaded, each run's levels sections of their own, a level picked by its error projected to pixels (`r.LodError`, one rule for meshes and terrain; a screen-size rule with `r.LodBias` built beside it was dropped for it); the cascades drawn each frame use the camera's level, the kept far cascade's still casters one texel of error, at most the depth bias; the Levels of Detail view (`show lod`) and `Render.Triangles`; Sandbox spheres with _LOD1/_LOD2 and the -Crates/-Spheres stress placement. Occlusion culling moved to R.64 | 2 | ✅ | ➖ | ✅ | ✅ | ✅ |
| R.23 | Collision from the art: meshes carry their collision, built on workers. Built as the `Mesh` collider shape: the art's `COL_` pieces placed by their nodes, else the triangles of a static mesh or one hull, made once per mesh on workers before the step that needs it; Outpost's props and hangar collide from their art. Hand-made shape lists moved to R.41, saving built collision to R.31 | 2 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.24 | Physics on change tracking: bodies updated in place; shapes edited without unused fields; collision layers; more joints; full contacts; scale on every shape. Built as a take of only what changed in 3D and 2D, settings set in place, kinematic targets, switched-off bodies disabled, layers by name for casts and overlaps, Joint 3D (fixed, hinge), touches from the deepest manifold for listeners only, and scale on every 3D shape. In the editor, Joint 3D, Layer and scale are set in Details. 2D on par moved to R.40, layers that ignore each other and a layer list to pick from to R.42, more joints to R.43 | 2 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.25 | Physics tested against every sample mesh and height field: `FPhysics3DContentCheck`, run by the Outpost and Sandbox tests | 2 | ✅ | ➖ | ✅ | ✅ | ✅ |
| R.26 | Editor: grid, badges, dots, selection and debug shapes drawn in the scene with depth (the gizmo stays on the canvas: R.53); an asset viewer (`asset.view`) with the open scene's light and an import report; the art's collision and the made triangles drawn by `FPhysics3DDebug::AddMeshCollision` from the mesh's data, with no physics world; Lighting and Complexity views (built by R.36) | 2 | ✅ | ✅ | ➖ | ✅ | ✅ |
| R.27 | Terrain: a height map in chunks with levels of detail, material layers blended by a splat map, a large color image, holes; collision from the same data. Built: `FTerrainComponent` with chunks as ordinary meshes (skirts, levels chosen in GPU culling), hole areas, a holed height field collider, a layered mesh material (up to four image-asset layers, a weights image, a color map) in the one mesh shader, and the `areas` overlay; Outpost's ground is a terrain. Sculpting and painting moved to R.59, morphing between levels to R.60, streaming to R.62 | 2 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.28 | A scatter tool with rules: density, slope, distance. Built: `FScatterComponent` (density per square meter, Slope and Noise rules, mesh kinds), placed by `MScatter` over the terrain under it in hashed cells of the terrain's space, thinned by every Clear area (the distance rule), kept away from holes, and diffed with the meshes already placed by cell key; `scatter.Density` replaces Outpost's `-Rocks`; Outpost's rock scatter moved into the engine. Instance lists for 100,000+ moved to R.61; more rules, shapes and grounds to R.63 | 2 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.31 | A cook step for shipped content, with block-compressed textures (moved out of R.8: compression needs a place to store its results); also the 3D physics' built collision (hulls, triangles, height fields), saved with a format and version stamp and built again on a mismatch. Normal images as BC5, two channels, since the mesh shader already rebuilds the third; until then, two- and one-channel images as RG8 and R8; the cook also stores the cut-out mipmaps that keep coverage. Built as `asset.cook` in the CLI and the editor console: each `.glb` read once into `.mesh` and `.images` files named by a hash of the model, its `.meta` and the cook's own version, images as BC7; every configuration looks them up the same way and reads the source when they are missing. Built collision moved to R.68, BC5, RG8 and R8 to R.69, cut-out mipmaps are R.49; shipping folders, standalone textures and the build hook moved to R.67, a GPU test of the upload to R.70; golden tests and benchmarks read sources (`-NoCooked`) | 2 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.32 | Moving parts from glTF: a mesh's named nodes drawn and moved on their own, for wheels that steer, a dish that turns, a hatch that opens (moved out of R.7). Built as `PART_` nodes whose corners are stored in their own space, drawn by an entity whose Static Mesh names the part, `mesh.addparts` and a part list in Details; Outpost's comms dish sweeps; the `parts` view. A repeated piece, such as the rover's wheels, stays a model of its own; collision and hulls of parts moved to R.66 | 2 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.33 | The mouse captured while flying or dragging in a view: hidden and held in place (moved out of R.14) | 2 | ✅ | ✅ | ➖ | ✅ | ✅ |
| R.34 | Still and moving shadows apart: the cached sun map keeps casters that stand still; casters that moved lately draw every frame over a copy of it; the Shadow Regions view shows both. Casting is the instance's flags bit 0. Built: moving lately is flags bit 3, set by the renderer's copy when a mesh is placed somewhere else within 8 frames of its last move; the kept map is copied into the far cascade's tile of the shared map each frame, so the mesh pass reads one map; `Render.ShadowMovingCasters` and the `GPU.Shadows.Copy` zone; Sandbox's `-Moving` meshes are spread over the field | 2 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.36 | One way, across the engine, to add a view: any module registers an overlay (shapes drawn over the picture, as debug categories do today) and the renderer registers view modes (the picture replaced, such as levels of detail by color), each with a name, a group and a legend; the viewport's menus, the `show` command and the settings list them all without code of their own. Then the views that show the optimizations at work, in the view menu beside Lit, Unlit and Wireframe and as `show` commands in a game: draws and instances by color, culled and occluded bounds, the culling frozen to look around it, levels of detail by color, mip levels, shadow cascades, shadow regions redrawn this frame, instances uploaded this frame, entities changed this step, sleeping bodies, triangle density and overdraw. Every later optimization ships with its view; R.27 added the `lod` mode and R.28 the `areas` overlay. The views that need systems not built yet moved to R.44; modes from modules outside the renderer moved to R.45; the physics views moved to R.46; the material and light views moved to R.51 | 2 | ✅ | ✅ | ➖ | ✅ | ✅ |
| R.37 | Shadow casters culled against each cascade's slice of the view swept toward the sun (moved out of R.11), with the slice before it, since a pixel reads a cascade only up to its split distance; the kept far cascade keeps its box. A draw count per run of draws, so empty cascades issue nothing; the Cascade Volumes view and `Render.ShadowDraws`. Casting is the instance's flags bit 0 | 2 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.76 | The Sandbox becomes the engine's test bench: one folder per feature (rendering, lights, shadows, materials, culling and LOD, terrain and scatter, physics 2D and 3D, audio, input, UI, world and change tracking, assets and cooking, views), each with scenes that show the feature alone and push it hard; every scene has a benchmark run and its golden image where the picture matters, a menu in the game to jump between them, and one command that runs every benchmark and writes a report to compare runs; every new feature from now on is built and benchmarked here, never inside a sample game. Built: 23 scenes in 14 folders, scene menu, `-BenchmarkScenes` report, goldens for the scenes whose picture was stable; cooking moved to R.92, the other goldens to R.93, a wait for every kind of asset to R.94 | R.36 | ➖ | ➖ | ✅ | ✅ | ✅ |
| R.29 | Outpost rebuilt on all of it: art with full materials, LODs (its art has none yet; R.22 is proven on the Sandbox's spheres), collision and moving parts; every workaround removed; new reports. The light mast and hangar lamps come from light nodes in their glTF files; the OutpostLook golden test is accepted again once the new look is checked. Full materials for the vehicles and rocks moved to R.90, tuning the collapse for hard surfaces to R.91 | 3 | ✅ | ➖ | ✅ | ✅ | ✅ |
| R.64 | Occlusion culling in two passes (moved out of R.22): each view keeps a visibility bit per instance; pass 1 draws what is in the frustum and was seen last frame, a depth pyramid is built from it with the nearest-to-far rule of reversed depth, pass 2 tests the rest and writes every bit; no reprojection, so camera cuts and origin shifts stay correct; views without perspective skip it. `r.OcclusionCulling`, its default set by measuring; the Occlusion view and `Render.Occluded`. Built: visibility is a word per primitive in two buffers each view swaps, the pyramid a buffer kept by the view (so frozen culling keeps it) rather than with the shared images, and a copy's box is tested against at most four pyramid texels; on by default (5,000 meshes: 573k to 247k camera triangles); Sandbox `-Wall` hides 1,505 of 1,512; Outpost's numbers come with the last step's full run | 2 | ✅ | ➖ | ✅ | ✅ | ✅ |
| R.66 | Collision of parts: the `COL_` shapes under a `PART_` node move with the entity that draws the part, and a part entity's hull or triangles come from its own sections, in its own space; a body's pieces, hull and triangles leave its parts out. Built as collision kept per mesh and part, the part named by the entity's Static Mesh (moved out of R.32) | 2 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.71 | One folder per engine module: `Source/Runtime` became `Source/Engine`, with Authoring and ProjectBuild moved in (their clashing folders renamed `AssetImport` and `SceneEditing`); the big Engine module split into Platform (with a new `MWindow`), Input, Audio, Rendering (with the render assets, was the asset manager, and every shader in `Rendering/Shaders`), GameUI and Application; flipbooks moved into World; the asset registry owns file changes and each module loads its own asset type (`MAudio::LoadSound`, `MFlipbookLibrary`, `FInputActionFile::Load`); the renderer lost its physics dependency, the application adding collider shapes through `FPhysicsShapes::AddToFrame` (one type beyond the plan, because the editor viewport builds frames too); the three friend declarations of the application gone. The single event loop stays in the application until R.72 | 2 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.72 | The cleanup pass, before the tech docs: 11 groups, each one engineer and one contrarian reviewer; the root `.clang-format` checked against the standard and applied; libraries read and write data and UI only displays it; engine types over std, ImGui, SDL and toml++ (Core reads TOML, and toml++ leaves Input, GameUI, Authoring, the Launcher and the others; `MProcess.h` loses its SDL type); every function and member commented; dead code deleted; `MApplication.cpp` under 500 lines, with `InitializeSettings` and `Run` split and the SDL event loop moved into Input, which hands window events back; order: Application, then Core, then the groups that drop toml++, the editor last | 2 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.73 | Modules that find themselves: the build adds every module folder of the engine and of a project, and writes each program's list of linked modules; each module's startup class (`MModule`: `RegisterTypes`, `Startup`, `Shutdown`) registers its types and subsystems, in dependency order, so neither the application nor a game names a module | 2 | ✅ | ➖ | ✅ | ✅ | ✅ |
| R.74 | The Vulkan device split by job: the mesh pages, the material block and texture residency leave `MVulkanDevice` for a mesh and material store of its own, which the renderer asks for placements; the device keeps the instance, memory, the texture array and deferred release (moved out of the Vulkan cleanup review, which split the device's files but not its job). Built as `MVulkanAssetStore`; the device's release queue also runs a function, which gives a mesh's space back. Tests: mesh placement and material slots through the store, a texture listed from upload to release | 2 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.75 | Geometry types for the renderer: a small `FPlane` with `GetDistance`, and `TStaticArray` with brace initialization, in place of the raw `float[N][4]` planes, `FVector[8]` corners, sun steps and quad corners in public signatures (`FRenderViews::GetCullPlanes`, `FShadowCascades` slices and caster planes, `MRenderer::AddQuad`, `FMatrix44::GetViewPlanes`, `FLightCulling`) and the hand-written plane sums in the tests (moved out of the Rendering cleanup review: it reaches Core math and the GPU layouts) | 3 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.77 | One way to pass an error up: a Core macro that returns a `TResult`'s error to the caller, in place of the four-line `if (X.IsError()) return X.GetError();` block (about 140 of them in Assets and Authoring alone); decided before more modules are cleaned | 3 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.78 | A Core binary reader and writer: the reflection-driven `Write`/`Read`/`HashLayout` templates of the cooked file move out of Assets into Core, beside the TOML and JSON readers, so other binary files can use them | 3 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.80 | One drawing surface for the UI: `SUICanvas` and `SUIPainter` both offer filled boxes, images, text and the mouse, with boxes given as corners in one and as position and size in the other; they become one class (moved out of the UI and launcher cleanup review: both have many callers in tools and games). Done: `SUICanvas` alone, made at the cursor from an id or over a window area from a place and an `EUICanvasLayer`; every box is its `Min` and `Max` corners, and `Image` takes a tint and a turn; every caller in tools, the engine, MoonMiner and Outpost moved | 3 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.81 | The dock tree code leaves the UI context: building a layout into dock nodes and capturing the dock nodes back into a layout become a private library that works on dock-node ids, so `MUIContext` keeps only its state (moved out of the UI and launcher cleanup review: the code reads many context members and wants its own tests) | 3 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.82 | The project names the engine reserves come from the build: the engine's module and program targets and the registered third-party libraries, written by the build instead of a hand-kept list (moved out of the UI and launcher cleanup review: a project build adds its own modules to the same list, so only engine targets may count) | 3 | ✅ | ➖ | ➖ | ✅ | ✅ |
| R.83 | The `.input` reader on reflected structs: contexts, actions and bindings read by `FPropertyText::Read`, which already refuses unknown keys and values of the wrong kind, in place of the hand-written table walk of `FInputActionFile` (moved out of the games cleanup review: it reshapes the input file reader) | 3 | ✅ | ✅ | ✅ | ✅ | ✅ |
| R.84 | One game draw for the window and the editor's play view: build the frame, add the physics shapes, freeze culling, clear, camera, meshes, the game's backdrop and sprites, its own drawing, then debug, in one library function both call; the editor's mesh rules, its light probe and its empty camera passed in as options (moved out of the editor viewport review). Built: the editor clears its world renderer's mesh rules before the call; the game draw never hides anything | 2 | ✅ | ✅ | ➖ | ✅ | ✅ |
| R.85 | The editor's restart session and view bookmarks as reflected data: open prefabs and the selection as lists, each bookmark a struct of scene, slot and pose, each pane's view a struct of layout, active pane and poses, read and written by the settings' TOML instead of text joined with `;` and `\|`; capture and restore in the session library instead of the editor class (moved out of the editor viewport review). Built: the bookmarks in a file of their own beside the session's, since the settings hold single values | 2 | ➖ | ✅ | ➖ | ✅ | ✅ |
| R.86 | Editor panels in one list: a small base with `Start`, `Stop` and the tab registration, the panels made, started, stopped and destroyed by walking one array, typed pointers kept only for the viewport, the content browser and the asset viewer (moved out of the editor viewport review) | 2 | ➖ | ✅ | ➖ | ✅ | ✅ |
| R.87 | Builds out of the editor class: the build state and the compiler-line reading in an editor build data and library, the build task handing out whole lines, and the problems cache (refreshed once a second) in the Problems panel's own data (moved out of the editor viewport review). Built: `FProblemsData`, held by the editor beside its other tool data, since the Outliner reads it too | 2 | ➖ | ✅ | ➖ | ✅ | ✅ |
| R.88 | One current pane in the viewport: the view and picture size read from the pane itself through one accessor, so the copies of the current pane's camera and size, and the special cases they force, go (moved out of the editor viewport review; about a hundred uses of the view change). Built: `FViewportData::GetPane()`; the data always holds one pane, and choosing a pane only sets its index | 2 | ➖ | ✅ | ➖ | ✅ | ✅ |
| R.89 | Built: game settings through the engine. `MApplication::FindGameSettingsStruct`, `ReadGameSettings` and `WriteGameSettings` take the settings file's asset id, and the `asset.create` command makes a new data asset from text (the new `.meta`, the rescan and the change notice; a taken name gets `_2`, which the notice names). Project Settings reads, writes and creates the game settings file only through them, shows the file's own read error, and keeps just its text draft (moved out of the editor-panels cleanup review) | 2 | ✅ | ✅ | ➖ | ✅ | ✅ |
| R.90 | Outpost's vehicles, props and rocks on the full material: roughness and metal, and normal images baked by the vehicle and ground scripts as the structures' are (moved out of R.29, whose vehicles and rocks still bake base color only). Built: the vehicles and props bake roughness and metal and a normal image of crinkles, weave and cell lines (their chipped edges stay in color, roughness and metal: the chips' mask is ray traced, and a bump of it speckles); the rocks bake a normal image from their detailed sculpt and keep one roughness, which varies too little to need an image; a test checks every Outpost model's images and tangents; the decals' panel lines as grooves moved to R.95 | 3 | ➖ | ➖ | ✅ | ✅ | ✅ |
| R.91 | Tune the collapse ratio for Outpost's hard-surface structures and vehicles: a half and a quarter of the triangles bends thin parts first, so the hangar keeps its full level from the Start Camera (moved out of R.29). Built: every level is made piece by piece, each loose piece collapsed as far as one shared deviation allows; the hangar's levels stray 3.2 and 7.4 cm and it draws its half level from the Start Camera; a test holds every Outpost model's levels to their share and the hangar's errors under 5 and 10 cm | 3 | ➖ | ➖ | ✅ | ✅ | ✅ |
| R.92 | Cooking in the test bench: an Assets scene whose benchmark times loading the Sandbox's content from its sources and from cooked files, and the cook itself, in the report (moved out of R.76: a scene measures frames, while a cook and a cold load run before the first one) | R.76, R.31 | ✅ | ➖ | ✅ | ✅ | ✅ |
| R.93 | Golden images for the test bench scenes still without one: `CullingAndLod/OcclusionWall` from an angle where the field shows past the wall's edge (a wrong cull shows as missing crates), `Views/ViewTour` at fixed frames, `Rendering/SphereField`; `Physics2D/BouncingCrates` widened to about 9,600 cm with walls that show, or a check that counts bodies outside the walls; the stress goldens' 1% tolerance brought to 0.5% or explained; `Physics3D/CrateStacks`, `Assets/MeshSwap` and `World/Churn` get one or say in their notes why not (moved out of R.76). Built: goldens for all of them, Assets/Loading too, and the view tour at three views; a golden holds the game's clock while its first assets load, so every run captures the same moment; the walls of BouncingCrates show; every stress golden at 0.5% | R.76 | ✅ | ➖ | ✅ | ✅ | ✅ |
| R.94 | Built: one engine-wide question, `MApplication::IsLoading()`: the renderer's assets, terrain chunks built in jobs, subsystems not started yet and the client's own worlds (the editor's open scenes, between plays), asked by one wait at the start of a benchmark or a golden-image test and again before a saved frame, with the game's clock held. Sounds and prefabs are left out: both load at once (moved out of R.76) | R.76 | ✅ | ✅ | ➖ | ✅ | ✅ |
| R.95 | The vehicles' and props' stencils and printed panel lines as grooves in their normal images, as the structures' panel seams are: a height read from each decal's alpha in the vehicles' bake (moved out of R.90, which bakes them into the color only) | R.90 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |
| R.96 | Tests for the pieces of R.89, R.92 and R.94 that need a whole program to reach: `WriteGameSettings` round trip and its errors on a project folder, `MTerrain::IsLoading` while chunks build, the editor's `IsLoading` false during Play, the test bench's cook only with `Assets/Loading`, and a project build's own modules left out of the reserved names (moved out of the R.82–R.94 reviews) | R.89, R.92, R.94 | ⬜ | ⬜ | ➖ | ⬜ | ➖ |
| R.97 | Goldens that check what their scenes are for: `Assets/Loading`'s models laid out to fill the frame, so each covers more than the limit; `Views/ViewTour` at a view where two sphere levels show and at a frame where copies are hidden; `CullingAndLod/OcclusionWall` showing more of the field; or probes that count drawn copies and levels. Also the run-to-run spread of each golden on the Windows build (moved out of the R.93 reviews, which reworded the notes to what the pictures guard today) | R.93 | ⬜ | ➖ | ➖ | ⬜ | ➖ |
| R.98 | Command-file pictures checked, not only saved: each `Tests/Editor` picture compared with a stored golden picture (size, not blank, within a tolerance), so a test sees a wrong viewport and not only a failed line | 8.10 | ➖ | ➖ | ➖ | ⬜ | ⬜ |
| R.99 | The Outliner's row model kept between frames: gathered again only when the shown world's entities, names, parents or folders, the search, the filters or the folds change, which needs a structure-change count on the world; measured on the `EditorScale` bench with `show outliner` (moved out of UX 1.2, which built the flat line model gathered each frame; with UX 4.2) | UX 4.2 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| R.100 | What the UX 1.9 menu cuts leave for later: a child made from the Outliner's + ▾ under the selection (Create Child ▸ went), a New Folder… item in Move to Folder ▸ that names the folder in place (the typed field stays until then), the palette's right column (title, description, the inputs field and Run) folded into one list once typed console lines replace the inputs field, the Outliner and Content Browser filters written as tokens in the search (the filter buttons and their menus stay until then), and the Content Browser's side pane gone (with its mesh lines, which the Asset Viewer's facts column shows again) once inline rename, Move To ▸ in the asset menu, the delete dialog and the rich tile tooltip take its jobs (its GUID lines and folder counts went; `asset.copyid` copies an id) | UX 4.4 | ➖ | ➖ | ➖ | ⬜ | ⬜ |
| R.101 | The Asset Viewer's facts column drawn with the Details grid's read-only rows at the side column's 380 px, so one property widget shows everywhere, and its Asset section (Type, Folder) kept or cut by the board first (moved out of UX 1.5, which drew the column with its own canvas table at 300 px) | UX 2.1 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| R.102 | What UX 1.10 left of the navigation disc board: the views' keys are the number row (`7`, `Ctrl 7`...), where the board shows the number pad (`Num 7`), which needs number pad key names in the shortcut parser and a choice for keyboards without one; and the view control and corner labels show the view alone, not `Top · Lit`, until the view mode moves into the view menu. The rest of the board's view menu (its MODE section, Cameras ▸, Bookmarks ▸, Fly Speed, Field of View and PANES, with the Lit/Unlit pills leaving the toolbar) is UX 5.7's | UX 1.10 | ➖ | ➖ | ➖ | ⬜ | ⬜ |
| R.103 | What UX 1.11 left of the selection outline: sprites in the outline's mask, selected and hovered, so they lose their accent edges; a hover look for lights, cameras and other badges; the hovered entity found from an id read back from the mask or a GPU pick under the mouse, instead of a CPU trace each time the mouse moves; Show ▸ Bounds dashed (5 4) as the boards draw it, here and in the Asset Viewer; and the outline while the game plays, drawn into the editor's own frame of the play view, replacing the accent ring a click in the playing game now makes | UX 1.11 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| R.104 | What the color pass (UI language 7.3) leaves: the palette finds only commands, so its asset and entity rows (asset icons in the kind color, entity icons in `FEntityIcons` colors, no context text) come with the palette search over assets and entities; the lines between document tabs and dock tabs; distinct entity icons per kind (mesh, camera, sun, sky light, terrain; the camera still shows the Scene icon) from a larger icon font subset; folder tiles in the Content Browser (amber icon on an amber tint, no type line); a viewport check against the Editor3D and PrefabEditor3D boards once the selection outline lands; route entities in `#7FD1B9` (a route component lives in a project, so a component needs a way to declare its icon color, such as an `IconColor` meta); new hues from the board owner for Data or `Folder` and for lights or `FolderCurrent`, which share values, and whether Mesh `#9FB8D8` needs more saturation (Outpost's tiles read grey); a Details test for the nothing-selected page, which needs an editor the unit tests cannot build yet. Done in the pass: kind colors as style tokens, one entity kind for icon, color, Type column and filter, asset fields, document tabs, the pilot strip and selected badges in kind color | UL 7.3 | ➖ | ➖ | ➖ | ⬜ | ⬜ |
| R.105 | The prefab tab's strip over the viewport (Browse to Asset, Collision, Pivot) folded into the viewport's Show menu and the Ctrl B shortcut, as the prefab editor board has no strip | UX 1.1 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| R.30 | Documentation of every system: how it works inside, with guides that lead to it; every technique on the Performance page explained where it lives (how it works, a picture, what it buys, its catch, how to see it in Insights), the Performance page linking to each | 4 | ➖ | ➖ | ➖ | ➖ | ⬜ |

Left to later phases: the image-based sky light (6.3), the Earth's clouds and night lights (6.8), shadows for far terrain (7.1). Entities keep float locations near a moving origin, as 5.6 decided.

### Modules: one shape (owner, 2026-12-10)

Every module owns its feature and adds it through one hook, as [Modules](../Reference/Modules.md) describes; then each missing tool window is built in the module that owns its data. One agent slot builds tools from M.7 on. Tool rows T.1-T.24 and their order are in the migration plan; each closes the 8.x row named with it. The full plan with every track, its files and exit test: [Modules/Migration.md](Modules/Migration.md); the answers to its two reviews: [Modules/ReviewAnswers.md](Modules/ReviewAnswers.md).

| # | Feature | Needs | Engine | Editor | Samples | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| M.1 | Baselines: Moon Miner golden images and scripted run, the missing view-mode and collider goldens, the editor command-file reports saved | — | ➖ | ➖ | ⬜ | ⬜ | ➖ |
| M.2 | Module base in Core: `MModule` with the `Register` hook, `MRegistries`, `FName`, frozen registries, duplicate checks, `MCommands` and the panel registry in the registries, module classes for every engine module | — | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| M.3 | Window events: UI and Input listen to the window; Input stops pumping events for UI | M.2 | ⬜ | ➖ | ➖ | ⬜ | ⬜ |
| M.4 | UI vocabulary: icon and hue names, panel desc fields, layout presets as files, frozen panel ids | M.2 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| M.5 | Editor modules (`KIND Editor`) and EditorFramework; `Developer/` folders out of Shipping | M.2 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| M.6 | One hook: services as session subsystems, host frame phases, the startup order; old hooks and `FModuleContext` deleted | M.2, M.3 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| M.7 | Panels from the registry: the Window menu from panel descs, `MEditor` split | M.4, M.5, M.6 | ➖ | ⬜ | ➖ | ⬜ | ⬜ |
| M.8 | Settings as reflected structs, registered by their owners | M.6 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| M.9 | Debug drawing in one path; view modes registered by Rendering | M.1, M.6 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| M.10 | Developer panels to their owners | M.7 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| M.11 | Asset kinds registered by their owners; `EAssetType` deleted; unknown kinds round-trip | M.7, M.8 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| M.12 | Console over one command registry; commands to their owners | M.7, M.11 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| M.13 | Generic reflection markers and property options | M.5, M.7 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| M.14 | Frame gatherers; one frame builder for game and editor | M.9 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| M.15 | Asset change notices and typed reads | M.11 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| M.16 | Documents for any asset kind | M.11 | ➖ | ⬜ | ➖ | ⬜ | ⬜ |
| M.17 | Asset editors in their owners' editor modules | M.15 | ➖ | ⬜ | ➖ | ⬜ | ⬜ |
| M.18 | Kind tools (import settings, new assets, cook), references, a stable cook key | M.15 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| M.19 | Content checks and component rules registered by owners | M.11 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| M.20 | Sprites module: sprites, flipbooks, their sort and gatherer | M.14, M.17 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| M.21 | Render components out of World; scene format steps; Rendering areas | M.12, M.18, M.19, M.20 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| M.22 | Component editors: icons, badges, bounds, Place Here, Details, by owners | M.13, M.21 | ➖ | ⬜ | ➖ | ⬜ | ⬜ |
| M.23 | Editor shell cleanup: no kind or component code left in the program | M.16, M.17, M.22 | ➖ | ⬜ | ➖ | ⬜ | ⬜ |

### Selene: virtual geometry (owner, 2026-12-10, before the rest of Phase 8)

The full plan, with what each step builds, its Sandbox scene, benchmark and views, is [Selene](Selene.md). The workbook [Learning Selene](../Guides/13-LearningSelene.md) gains exercises with each step.

| # | Feature | Needs | Engine | Editor | Samples | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| S.0 | Ground work: Performance.md's table measured again; meshoptimizer as a pinned dependency; the **Selene** import setting; occlusion's `Seen` set with an atomic OR on a cleared buffer, with tests that it is set and cleared | R.64 | ✅ | ✅ | ➖ | ✅ | ✅ |
| S.1 | Clusters of up to 128 triangles with spheres and cones; cluster pages; instances then clusters culled per view and cascade; one indirect draw; `show clusters`, `show clustercull`; Sandbox Selene/Clusters, the dense-mesh baseline; a visibility word per cluster; the builder version in the cook key; a mesh reloaded when its `.meta` file changes | S.0 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| S.2 | The tree of levels built at import; the error rule per cluster; the cut test; `_LODn` kept as the fallback; `show lod` per cluster, `show loderror`; Sandbox Selene/ClusterField | S.1 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| S.3 | A box tree over the groups, walked one level per dispatch; `show clustertree` | S.2 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| S.4 | Virtual shadow maps for the sun: clipmap levels of 16k pages, pages marked by what the camera sees, kept until a caster in them moves, clusters culled per page with the camera's error; they replace the cascades and the kept far cascade (R.65 folds in) once they match them; `show shadow.pages`, `show shadow.levels`, `show shadow.invalidated`; Sandbox Selene/ClusterShadows and Selene/MovingShadows | S.3 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| S.5 | Temporal anti-aliasing with velocity from every path, off for orthographic views; `show velocity`; Sandbox Selene/Shimmer | S.1 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| S.6 | A visibility buffer and one material resolve for Selene meshes; `show overdraw`, `show triangles`; Sandbox Selene/MicroDetail | S.4 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| S.7 | A compute rasterizer for clusters of tiny triangles, with a hardware fallback; `show rasterpath` | S.6 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| S.8 | Streaming in pages, compression; `show pages`; Sandbox Selene/Planet | S.3 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| S.9 | Cut-outs on clusters: their own raster bin with the alpha test, in depth, the visibility buffer and shadow pages; `show rasterbins` | S.6 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| S.10 | Moving vertices (wind): material vertex code with a declared largest offset, grown bounds, only their shadow pages redrawn; Sandbox Selene/Wind | S.9 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| S.11 | Displacement: baked at import first, then split into pixel-sized triangles at runtime near the camera; Sandbox Selene/Displacement | S.10 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| S.12 | Skinned clusters: bounds from their bones, skinned in the vertex step; Sandbox Selene/Crowd | S.10 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| S.13 | Virtual shadow maps for point and spot lights | S.4 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |

### Phase 8: Editor (comes first, before Phase 6)

Moved ahead of Atmosphere and Greenhollow on 2026-12-06: the teams that build them, people and agents alike, work faster with a fuller editor. Rows 8.9 and 8.10 let agents and tests drive the editor the way a person does.

| # | Feature | Needs | Engine | Editor | Samples | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 8.1 | Several scenes open in tabs | 1.9 | ➖ | ⬜ | ➖ | ⬜ | ⬜ |
| 8.2 | Autosave and crash recovery | 1.9 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 8.3 | Sprite editor: sheets and slicing | 1.10 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 8.4 | Input actions editor with a live test | 1.5 | ➖ | ⬜ | ⬜ | ⬜ | ⬜ |
| 8.5 | Import settings and reimport | 1.9 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 8.6 | Reference viewer, from an index of references | 1.6 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 8.7 | Curve editor, tilemap editor, HUD designer, data asset editor, material editor | 1.9 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 8.8 | Menu extension points, background tasks with progress | 1.3 | ✅ | ✅ | ➖ | ✅ | ✅ |
| 8.9 | Editor commands: every editor action (open a scene, create an entity, add a component, set a property, place a prefab, save, undo, take a picture of the viewport or a panel) is a named command with undo, run from the console, a command file or the command line (painting terrain moved to R.59, with the terrain tool) | 1.3 | ✅ | ✅ | ➖ | ✅ | ✅ |
| 8.10 | The editor runs hidden for tests and scripts: open a project, run a command file, write pictures and a report, exit with a result | 8.9 | ✅ | ✅ | ➖ | ✅ | ✅ |
| 8.11 | Shaders you write and plug in anywhere, materials as their values (owner, 2026-12-09). **A shader** is a Slang code asset with a kind: Surface (on meshes) or Post Process (on the picture); later Decal and UI. The user writes one function and the engine wraps it into every pass it needs (depth, shadows, lit, picking, the debug views), so a custom surface casts shadows, culls and batches like the built-in one. The function reads a small input (world and object position, the object's up and its motion, normal, UV, time, camera, a few per-entity values) and fills a small output (base color, normal, roughness, metallic, emissive, opacity, a vertex offset). Parameters and switches are declared in the code with `[Group]` `[Range]` `[Color]` `[Switch]` notes, read by the editor. A shader can import another shader's functions, so a wobble or a noise is written once and used everywhere. The engine's lit surface and its post effects are shaders of the same kind, so they are examples to copy. **A material** gives a shader its values; it names a shader or a parent material and overrides only what it changes, to any depth. Surface materials go on meshes; post-process materials go in the scene's post-process list (in World Settings: ordered, each with a weight and on/off). **Cost:** changing a value never costs a draw (the GPU material table, bindless textures, GPU-built draws); a shader or a switch costs a pipeline, a post-process material a full-screen pass; the editors show it next to the switch and in the list, and `show materials` lists shaders, variants and materials. **Preview:** the shader editor and the material editor both preview live on a sphere, cube, plane, cylinder or any mesh, under a studio or the scene's light; a post-process shader previews on the open scene's picture; all reload on save. The example: a liquid-in-a-bottle surface that stays level from the object's up and sloshes from its motion. A node graph that writes shader code is a later row, after research | 5.2 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 8.12 | UI Inspector (owner, 2026-12-09): find any piece of UI with the mouse, in the editor and in games. Window › UI Inspector or `ui.inspect`; Pick (Ctrl Shift C) highlights the widget under the mouse with its box and padding, a click freezes it, Esc ends. A tree shows its path (window › panel › row › button) with each widget's kind, id, box, state (hovered, active, disabled, focused) and the style tokens it used (colors, font, spacing, rounding), which can be changed live to try a look. Open Code takes you to the file and line that drew it, in the code editor chosen in Editor Preferences. Widgets record where they were drawn only while the inspector is open, so it costs nothing when closed. `ui.inspect --at x,y` writes the same as a report for tests and scripts | 8.9 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |

### Phase 6: Atmosphere

Atmosphere is the engine's sky and weather system, a module of its own: time of day, the sky and its light, fog, clouds, wind and weather. It is built and benchmarked in the Sandbox's Atmosphere folder: a valley with rocks, trees and water, seen through a whole day and every kind of weather, from the ground, from inside the clouds and from orbit, at each quality level. Greenhollow and Outpost then use it as it is.

| # | Feature | Needs | Engine | Editor | Samples | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 6.1 | Time of day, date and place: the sun and the moon move across the sky, the moon has its phases | 5.4 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 6.2 | A physical sky, from the ground to orbit: light scattered by air, haze and ozone, sunrise and sunset colors, from tables computed on the GPU | 6.1 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| 6.3 | The sky lights the world: sun and moon lights take their color from the air, the sky gives ambient light (it fills the scene's sky and ground colors with the light an up- and a down-facing surface receive, over π; a first-order projection needs scaling first) | 6.2 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| 6.4 | Night: stars, the Milky Way, the moon's disc | 6.1 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| R.35 | A deferred render graph: passes declared up front and reordered, short-lived images sharing memory, async compute, for fog cells and clouds (moved out of R.9) | 6.2 | ⬜ | ➖ | ➖ | ⬜ | ⬜ |
| 6.5 | Distance haze, height fog, and light shafts in a grid of fog cells | 6.2, R.35 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| 6.6 | Volumetric clouds you can fly through and above, with their shadows on the ground; a cheap cloud layer for low quality | 6.3 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| 6.7 | Weather: clear, cloudy, overcast, fog, rain, storm, snow, with smooth changes; wind; rain and snow falling; wet and snowy ground; lightning | 6.6 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 6.8 | Planets and presets as assets: Earth-like, thin and red, no air at all | 6.2 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 6.9 | The editor: scrub the time of day, pick the weather, edit presets in Details; quality levels; views of the sky tables and the cloud and fog density | 6.7 | ➖ | ⬜ | ➖ | ⬜ | ⬜ |
| 6.10 | The Sandbox's Atmosphere scenes (the valley, inside the clouds, orbit, a storm), each with its benchmark | 6.9 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |

Proposed, not yet placed: the owner asked to keep these in mind after seeing Outpost, where shadowed sides and crevices read flat.

| # | Feature | Needs | Engine | Editor | Samples | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 6.11 | Ambient occlusion: corners, crevices and the ground under objects darken | 5.9 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| 6.12 | Bounce light: sunlit ground and walls light what faces them, so shadowed sides take the color around them | 6.3 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 6.13 | Reflections: glossy and metal surfaces show what is around them | 6.3 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |

### When needed

Rows the review teams cut out of their work, each with the reason it waits. None blocks Phase 6; each is picked up when a phase or a sample needs it.

| # | Feature | Wave | Engine | Editor | Samples | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| R.47 | Shadows from point and spot lights: a few lights per view, chosen by how much they light the view, draw into tiles of a shadow atlas, a point light as six faces; casters that stand still are kept between frames | 2 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| R.48 | A light grid per view, shared later with the fog's cells: 64-pixel tiles by 32 slices of depth, each cell a mask of the lights that reach it, spots by the tight ball around their cone; each pixel walks only its cell's lights, so a view can hold more than 32. Ships with a Light Complexity view. Before 6.5 | 2 | ⬜ | ➖ | ➖ | ⬜ | ⬜ |
| R.50 | Packed vertex attributes: an octahedral normal and an snorm8 tangent, 48 to 28 bytes a vertex, measured on its own (moved out of R.18) | 2 | ⬜ | ➖ | ➖ | ⬜ | ⬜ |
| R.59 | Terrain editing in the editor: sculpting heights, painting layer weights and holes, saved back to the images (moved out of R.27); each brush stroke a command with undo, such as `terrain.sculpt` and `terrain.paint`, so command files and agents paint too (moved out of 8.9: the editor has no terrain tool yet) | 2 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| R.60 | Morphing between a terrain chunk's levels of detail, so a level change does not pop (moved out of R.27) | 2 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| R.61 | Scatter as one static instance list per mesh kind, for 100,000 meshes and more, reusing the diff by cell key (moved out of R.28; needs R.21) | 2 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| R.62 | Terrain chunks and scatter cells streamed by distance; planet chunks placed from double coordinates as roots, reaching the renderer only as world components or generated meshes (a Phase 7 prerequisite) | 2 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| R.63 | Scatter and terrain extensions (moved out of R.27 and R.28): Height, Terrain Layer and distance-to-a-point rules; mesh grounds sampled through their box tree; box and other area shapes; layers blended by height; a physical material per cell from the strongest layer; skipping layers whose weight is 0, if fragment time shows it matters | 2 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| R.39 | Only what changed relinks, should links grow slow again: the game as a shared library in Development builds on Linux (moved out of R.17: lld and thin libraries brought a relink under a second, and a shared library would make Linux build differently from Windows) | 2 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| R.40 | 2D physics on par with 3D: bodies changed in place, switched-off bodies kept, layers, queries, joints, contact points in the middle of the touch, scale on shapes (moved out of R.24: the 2D physics takes only what changed, and still makes a body again on any setting change) | 3 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| R.41 | A hand-made list of shapes on one collider, and child colliders joining a moving parent's body (so a kinematic child no longer trails it by a step), if still wanted after R.29 (moved out of R.23) | 3 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| R.42 | Collision layers that ignore each other, named in the project settings and picked from a list in Details (moved out of R.24: layers are free names today, and every layer meets every other) | 3 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| R.43 | More 3D joints: slider, ball, distance and springs, a readout of a joint's angle or position, break forces, settings changed in place, and Wheel 3D as a type of Joint 3D (moved out of R.24: Joint 3D has Fixed and Hinge) | 3 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| R.44 | Views that wait for their systems: triangle density, and culled and occluded bounds from a GPU list of culled instances (R.22); frozen culling that keeps the visible lists and freezes occlusion and level-of-detail choice too (R.21, R.22); terrain's view cases (R.27) and the Phase 6 passes in the views; the Sleeping Bodies overlay (R.24); any component changed this step; a view mode per editor pane (moved out of R.36) | 2 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| R.45 | View modes from modules outside the renderer: a module (physics, a game) registers a mode that colors meshes by its own data, without a renderer enum value, shader case or table row of its own (moved out of R.36) | 2 | ⬜ | ➖ | ➖ | ⬜ | ⬜ |
| R.46 | Physics views: a Collision view mode colored by layer, with made hulls and triangle shapes marked, and a contact points overlay; the bodies that listen for touches, switched-off (disabled) bodies, and kinematic bodies swept to a target this step, each marked (moved out of R.36: a mode colored by physics data waits for modes from modules outside the renderer, R.45) | 2 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| R.51 | Material and light views (moved out of R.36, needed by R.18 and R.19): a Material group with a Two-Sided view (one-sided, two-sided and cut-out materials by color, mirrored instances marked); the Light Ranges overlay marks what light culling chose, the lights kept in the range color and those out of view or over the 32-light budget dimmed; Light Complexity once the light grid (R.48) is built. R.49 needs two more: cut-out casters marked in `show cascades`, and cut-out pixels by mip level to check the coverage its mipmaps keep | 2 | ⬜ | ➖ | ➖ | ⬜ | ⬜ |
| R.53 | The gizmo drawn as renderer shapes: depth among its own parts, ring backs dimmed, when needed (moved out of R.26: it is always on top, so the canvas draws it the same) | 2 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| R.54 | `asset.picture`: a headless picture of an asset, through the normal import into a temporary folder and a renderer capture of a target (submit, wait, read back), then made asynchronous (moved out of R.26) | 3 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| R.55 | A level-of-detail preview in the asset viewer, once the renderer draws levels of detail (R.29) (moved out of R.26) | 3 | ➖ | ⬜ | ➖ | ⬜ | ⬜ |
| R.56 | Badges culled by count, the nearest N, with an All Badges view, if `Render.Shapes` on Outpost shows a need (moved out of R.26) | 3 | ➖ | ⬜ | ➖ | ⬜ | ⬜ |
| R.57 | A played game that holds the mouse in the editor: refused while another panel has the focus, and a Play command that frees it, added with the first game that asks (moved out of R.33: no game holds the mouse yet) | 3 | ➖ | ⬜ | ➖ | ⬜ | ⬜ |
| R.58 | One collision drawer for the game and the asset viewer: the viewer shows a mesh through a physics world of its own, so it draws the hull a dynamic body really builds and height fields too, with the drawer the game uses (moved out of R.26: the viewer draws the art's pieces and the triangles from the mesh data alone) | 3 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| R.52 | Mouse motion as an action input, so a game binds mouse look like a stick, and the Free Camera turns with the held mouse (moved out of R.33: the engine reads the motion, actions do not yet) | 2 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| R.65 | Near cascades kept too, with the same split of still and moving casters as the far one (from R.34) | 2 | ⬜ | ➖ | ➖ | ⬜ | ⬜ |
| R.67 | Packaging: a Shipping folder with the executable and the cooked data and no sources, cooked from `Build.sh` and the launcher; a manifest of what it holds, stale files cleaned; standalone textures cooked per file, if measured to be worth it (moved out of R.31) | 2 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| R.68 | The 3D physics' built collision (hulls, triangles, height fields) cooked beside the mesh data, with a format and version stamp, built again on a mismatch (moved out of R.31) | 2 | ⬜ | ➖ | ➖ | ⬜ | ⬜ |
| R.69 | Normal images cooked as BC5, two channels, the third rebuilt in the shader, their smaller sizes renormalized; two- and one-channel images as RG8 and R8; the `.images` file then keeps one entry per image and role (moved out of R.31) | 2 | ⬜ | ➖ | ➖ | ⬜ | ⬜ |
| R.70 | A GPU test of block-compressed images: a 6x5 BC7 image with its smaller sizes (2x2, 1x1) uploaded, drawn and compared with its RGBA8 picture within a tolerance, through a renderer test that draws without a game (moved out of R.31) | 2 | ⬜ | ➖ | ➖ | ⬜ | ➖ |
| R.79 | Physics and terrain cleanup, the moves left from its review: `FPhysics3DContentCheck` (used only by game tests) moves to Authoring or test support; the box, sphere, capsule, circle and line builders of `FPhysics3DDebug` move to the World's debug drawing, so the editor's bounds boxes stop depending on Physics3D. Done: the check is in Authoring, linked by Sandbox's and Outpost's tests through the new `TEST_DEPS`; the builders are the World's `FDebugLines` | R.72 | ✅ | ➖ | ➖ | ✅ | ✅ |

### Phase 7: Outpost goes to space

Outpost grows from a base on the Moon into our own solar system at real scale. The ship leaves the hangar, climbs to orbit, crosses to another world and lands on it. Nothing about the solar system lives in code: a tool run once reads public data on the Sun, planets and moons and writes each body as its own prefab, and the solar system as a scene of their instances on their orbits. A world is edited once in its prefab; its instances can be placed anywhere, with overrides. Outpost stays the example, the sandbox and the benchmark, at every scale from the ground to between worlds.

| # | Feature | Needs | Engine | Editor | Samples | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 7.1 | Bodies and orbits as components: a body's radius, mass and spin, and an orbit's elements around its parent, moved for the world's date by one shared routine | 5.6 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 7.2 | The import tool: run once, reads public orbital and physical data (license checked first) and writes one prefab per body (the Sun, the planets, their major moons: size, mass, spin, look) and a scene that places their instances, each with its orbit around its parent; the date and which bodies to include are its options | 7.1 | ➖ | ⬜ | ⬜ | ⬜ | ⬜ |
| 7.3 | Planets: terrain on a sphere whose detail rises as you come closer, heights and materials made from noise; the base's ground blends into the Moon's sphere | 7.1, R.27 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 7.4 | Each world with its Atmosphere preset, chosen in its body component | 7.3, 6.8 | ➖ | ⬜ | ⬜ | ⬜ | ⬜ |
| R.38 | Sun shadows to the horizon: more kept far levels around the camera, each twice the size of the last; the near cascades stay fitted to the view; the Shadow Cascades and Shadow Regions views show the new levels. Each kept level is copied into a free tile of the shared map to have its moving casters drawn over it, and the map holds 4 tiles | R.11 | ⬜ | ➖ | ➖ | ⬜ | ⬜ |
| 7.5 | The ship: flight near the ground, climbing to orbit, cruising between worlds at speeds that grow with distance, landing; chase and cockpit cameras | 7.3, 5.7 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |
| 7.6 | Outpost in space: the base sits on the Moon at its real place; the ship leaves the hangar, flies to the Earth, lands and flies around it, and back to the Moon; the HUD names the target, its distance and the time to get there | 7.5 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |
| 7.7 | Benchmark mode: a scripted flight from the hangar to another world's ground through every scale, with thousands of asteroids with bodies | 7.6 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |

### Phases 6 and 7 alongside: Greenhollow, a third-person adventure sample

An original third-person action-adventure, small and stylized, built beside Phase 6 (its sky, time of day, wind and weather) and Phase 7 (Outpost's flights). A young hero with a sword and a shield crosses a grassy field to a village, talks with its people, and clears one small dungeon. The aim is the feel of the genre's best: a calm world that is alive, dense small detail, warm light that changes through the day; the world, characters, art and music are our own, and the name is a working title.

It runs as a loop between two teams. **Engine programmers first build the generic systems** below, all of it in the Sandbox: each system is developed, shown and benchmarked in its own Sandbox folder of scenes (R.76), never inside the game. **Then the game team** (artists, animators, technical artists, designers, gameplay and UI programmers) builds Greenhollow on them and writes reports. **The engine team acts on the reports**, and the loop repeats until the game is done.

**The engine work** (generic, for every game):

| # | Feature | Needs | Engine | Editor | Samples | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| G.1 | Skeletal animation: skinned meshes and clips from glTF, blending and layers (upper body apart), a small state machine, events on frames (footsteps, sword hits), root motion; GPU skinning | 5.4 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| G.2 | Particles: emitters with curves over life (size, color, speed), GPU simulation for thousands, soft edges against the scene, one blend mode for fire and smoke, collision with depth, a budget shared by distance; sparks, dust, pollen, fireflies, leaves, rain and snow (6.7) | R.18 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| G.3 | Foliage, researched first (Ideas: Foliage, on how a known foliage plugin and large games do wind and interaction): grass drawn on the GPU over any ground, painted and scattered (R.28) instances for flowers, bushes and trees with levels of detail and far impostors; everything sways in the wind (6.7); grass bends around characters and is cut | R.27, R.28, 6.7 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| G.4 | Terrain as true 3D meshes: overhangs, caves and tunnels, sculpted in the editor, drawn in clusters with levels of detail, collision from the same data; researched first against the height-map terrain (R.27) by a specialist and two contrarians (Ideas: MeshTerrain); Phase 7's planets build on it if it wins | R.27 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| G.5 | Characters: a controller (run, jump, roll, ledges, slopes and steps), a third-person camera with target lock-on, both for any game | G.1, 5.7 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| G.6 | Dialogue: conversations in data files with names, portraits, choices and conditions on game state, shown in text boxes | 2.x | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| G.7 | A stylized lighting option: soft banded light, rim light, outlines where they help, through the normal materials | R.18 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| G.8 | 3D sound: a listener on the camera, distance falloff, cones, music by area and time of day | — | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |

**The game** (in Projects/Greenhollow):

| # | Feature | Needs | Engine | Editor | Samples | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| G.9 | The look: a vibe sheet in words and our own concept renders, approved by the owner before production | — | ➖ | ➖ | ⬜ | ➖ | ⬜ |
| G.10 | The hero, the camera and combat: sword and shield, a few enemy types, hits, knockback, hearts | G.1, G.5 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |
| G.11 | The village and its people: dialogue, daily routines through day and night | G.6, 6.1 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |
| G.12 | The field: grass and flowers you walk through and cut, trees in the wind, weather, fireflies at dusk | G.2, G.3, 6.7 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |
| G.13 | One small dungeon in a cave of the mesh terrain: a puzzle, a key, a boss; saving | G.4, G.10 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |
| G.14 | Reports from art, animation, technical art, design, gameplay, UI and audio after each pass; the engine team's answers become rows here | each pass | ➖ | ➖ | ⬜ | ➖ | ⬜ |

### Phase 9: Ship and automate

| # | Feature | Needs | Engine | Editor | Moon Miner | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 9.1 | Validate, cook, package; a clean Shipping run with no source content | 1.6 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 9.2 | Platform and packaging settings: icon, name, version, scenes | 9.1 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 9.3 | Windows build checked with MinGW-w64 GCC | 4.11 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 9.4 | MCP adapter over the CLI session; one writer at a time | 1.7 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 9.5 | Lua scripts beside C++ behaviors | 2.1 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |

### Later

Ideas waiting for review live in [Ideas](Ideas/). Each one is researched by a specialist and argued over by two contrarians before the owner picks it; only then does it become a row.

2D lights, tilemaps, navigation and AI, localization, schema versions and migrations, plugins, networking: each waits until a game needs it. See the [backlog](Backlog.md).
