# Roadmap

✅ done · ⬜ to do · ➖ not needed

Game first: the engine grows out of Moon Miner, and Moon Miner grows until it uses every part of the engine.

### Phase 1: Foundations

| # | Feature | Needs | Engine | Editor | Moon Miner | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1.1 | Toolchain, window, input, logging, math, engine-owned core types | ➖ | ✅ | ➖ | ✅ | ✅ | ✅ |
| 1.2 | Standalone engine, game projects, templates, the Launcher | 1.1 | ✅ | ➖ | ✅ | ✅ | ✅ |
| 1.3 | UI layer on ImGui: style, widgets, docking, saved layouts | 1.1 | ✅ | ✅ | ➖ | ✅ | ✅ |
| 1.4 | World: entities, components, behaviors, subsystems, tick groups | 1.1 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 1.5 | Input actions, settings in layers, the console | 1.1 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 1.6 | Reflection (`MPROPERTY`), TOML, scenes with one file per object | 1.4 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 1.7 | Commands, undo, the palette, `<Project>CLI` | 1.6 | ✅ | ✅ | ➖ | ✅ | ✅ |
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
| 2.3 | `OnValidate` | 2.1 | ✅ | ✅ | ➖ | ✅ | ✅ |
| 2.4 | Subsystem settings in World and Project Settings | 1.6 | ✅ | ✅ | ✅ | ✅ | ✅ |
| 2.5 | Behaviors read input | 1.5 | ✅ | ➖ | ✅ | ✅ | ✅ |
| 2.6 | Touch events on bodies, unbound automatically | 1.10 | ✅ | ➖ | ✅ | ✅ | ✅ |
| 2.7 | References to behaviors; two of one type on an entity | 2.1 | ✅ | ✅ | ➖ | ✅ | ✅ |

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
| 4.9 | Insights viewer: sessions, channels, live link, counters, log | 1.12 | ✅ | ✅ | ➖ | ✅ | ✅ |
| 4.10 | Drag preview: the dragged asset shows in the view under the mouse | 1.9 | ➖ | ✅ | ➖ | ✅ | ✅ |
| 4.11 | Build gaps: `Build.bat --target`, third-party headers as `SYSTEM`, reconfigure after a move | 1.2 | ⬜ | ➖ | ➖ | ⬜ | ⬜ |
| 4.12 | Debug text in the world, timed shapes | 1.12 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 4.13 | Exit check: every engine feature has a use in Moon Miner | 4.12 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |

### Phase 5: Editor

| # | Feature | Needs | Engine | Editor | Moon Miner | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 5.1 | Several scenes open in tabs | 1.9 | ➖ | ⬜ | ➖ | ⬜ | ⬜ |
| 5.2 | Autosave and crash recovery | 1.9 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 5.3 | Sprite editor: sheets and slicing | 1.10 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 5.4 | Input actions editor with a live test | 1.5 | ➖ | ⬜ | ⬜ | ⬜ | ⬜ |
| 5.5 | Import settings and reimport | 1.9 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 5.6 | Reference viewer, from an index of references | 1.6 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 5.7 | Curve editor, tilemap editor, HUD designer, data asset editor | 1.9 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 5.8 | Menu extension points, background tasks with progress | 1.3 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |

### Phase 6: 3D

| # | Feature | Needs | Engine | Editor | Moon Miner | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 6.1 | Renderer on SDL_GPU, Slang shaders compiled offline | 4.5 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 6.2 | glTF import, static meshes, PBR materials and the material editor | 6.1 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 6.3 | Lights, shadows, post-processing, culling | 6.1 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 6.4 | 3D physics on Box3D | 6.1 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 6.5 | A 3D sample beside Moon Miner | 6.4 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |

### Phase 7: Ship and automate

| # | Feature | Needs | Engine | Editor | Moon Miner | Tests | Docs |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 7.1 | Validate, cook, package; a clean Shipping run with no source content | 1.6 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 7.2 | Platform and packaging settings: icon, name, version, scenes | 7.1 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 7.3 | Windows build checked with MinGW-w64 GCC | 4.11 | ⬜ | ⬜ | ⬜ | ⬜ | ⬜ |
| 7.4 | MCP adapter over the CLI session; one writer at a time | 1.7 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |
| 7.5 | Lua scripts beside C++ behaviors | 2.1 | ⬜ | ⬜ | ➖ | ⬜ | ⬜ |

### Later

Particles, 2D lights, tilemaps, skeletal animation, navigation and AI, localization, schema versions and migrations, plugins, networking: each waits until a game needs it. See the [backlog](Backlog.md).
