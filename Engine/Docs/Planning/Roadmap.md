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

### Phase 6: Atmosphere

A module of its own for skies, light and weather, and a small showcase world: a valley with rocks, trees and water, seen through a whole day and every kind of weather, from the ground, from inside the clouds and from orbit. It also runs as a benchmark, at each quality level.

| # | Feature | Needs | Engine | Editor | Samples | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 6.1 | Time of day, date and place: the sun and the moon move across the sky, the moon has its phases | 5.4 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 6.2 | A physical sky, from the ground to orbit: light scattered by air, haze and ozone, sunrise and sunset colors, from tables computed on the GPU | 6.1 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| 6.3 | The sky lights the world: sun and moon lights take their color from the air, the sky gives ambient light | 6.2 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| 6.4 | Night: stars, the Milky Way, the moon's disc | 6.1 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| 6.5 | Distance haze, height fog, and light shafts in a grid of fog cells | 6.2 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| 6.6 | Volumetric clouds you can fly through and above, with their shadows on the ground; a cheap cloud layer for low quality | 6.3 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| 6.7 | Weather: clear, cloudy, overcast, fog, rain, storm, snow, with smooth changes; wind; rain and snow falling; wet and snowy ground; lightning | 6.6 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 6.8 | Planets and presets as assets: Earth-like, thin and red, no air at all | 6.2 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 6.9 | The editor: scrub the time of day, pick the weather, edit presets in Details; quality levels; views of the sky tables and the cloud and fog density | 6.7 | ➖ | ⬜ | ➖ | ⬜ | ⬜ |
| 6.10 | The showcase world, with its benchmark mode | 6.9 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |

Proposed, not yet placed: the owner asked to keep these in mind after seeing Outpost, where shadowed sides and crevices read flat.

| # | Feature | Needs | Engine | Editor | Samples | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 6.11 | Ambient occlusion: corners, crevices and the ground under objects darken | 5.9 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |
| 6.12 | Bounce light: sunlit ground and walls light what faces them, so shadowed sides take the color around them | 6.3 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 6.13 | Reflections: glossy and metal surfaces show what is around them | 6.3 | ⬜ | ➖ | ⬜ | ⬜ | ⬜ |

### Phase 7: The space sample

A small star system at real scale: a sun and a few planets and moons, thousands of kilometers across. A ship takes off from one world, climbs through its clouds into orbit, crosses to another and lands. Like Moon Miner, it is the example, the sandbox and the benchmark, at every scale from the ground to between worlds.

| # | Feature | Needs | Engine | Editor | Samples | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 7.1 | Planets: terrain on a sphere whose detail rises as you come closer, heights and materials made from noise | 5.6 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 7.2 | The system: a sun, planets and moons on their orbits, asteroid belts, each world with its Atmosphere preset | 7.1, 6.8 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 7.3 | The ship: flight near the ground, climbing to orbit, cruising between worlds, landing; chase and cockpit cameras | 7.2, 5.7 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |
| 7.4 | A reason to fly: carry crystals between worlds; the HUD, sounds | 7.3 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |
| 7.5 | Benchmark mode: scripted flights through every scale, thousands of asteroids with bodies | 7.3 | ➖ | ➖ | ⬜ | ⬜ | ⬜ |

### Phase 8: Editor

| # | Feature | Needs | Engine | Editor | Moon Miner | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 8.1 | Several scenes open in tabs | 1.9 | ➖ | ⬜ | ➖ | ⬜ | ⬜ |
| 8.2 | Autosave and crash recovery | 1.9 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 8.3 | Sprite editor: sheets and slicing | 1.10 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 8.4 | Input actions editor with a live test | 1.5 | ➖ | ⬜ | ⬜ | ⬜ | ⬜ |
| 8.5 | Import settings and reimport | 1.9 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 8.6 | Reference viewer, from an index of references | 1.6 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 8.7 | Curve editor, tilemap editor, HUD designer, data asset editor, material editor | 1.9 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 8.8 | Menu extension points, background tasks with progress | 1.3 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |

### Phase 9: Ship and automate

| # | Feature | Needs | Engine | Editor | Moon Miner | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 9.1 | Validate, cook, package; a clean Shipping run with no source content | 1.6 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 9.2 | Platform and packaging settings: icon, name, version, scenes | 9.1 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 9.3 | Windows build checked with MinGW-w64 GCC | 4.11 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 9.4 | MCP adapter over the CLI session; one writer at a time | 1.7 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 9.5 | Lua scripts beside C++ behaviors | 2.1 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |

### Later

Particles, 2D lights, tilemaps, skeletal animation, navigation and AI, localization, schema versions and migrations, plugins, networking: each waits until a game needs it. See the [backlog](Backlog.md).
