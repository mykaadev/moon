# moon documentation

moon is a C++ engine for 2D and 3D games, with an editor for each game and **Moon Miner** as the example game that uses every feature.

New here? Read the **[guides](#guides)** in order. Looking for something? Find it under **[topics](#topics)**.

## Guides

Short tasks, in order, each one or two screens.

| # | Guide | You will |
| --- | --- | --- |
| 1 | [Getting Started](Guides/01-GettingStarted.md) | build the engine and play Moon Miner |
| 2 | [Creating a Project](Guides/02-CreatingAProject.md) | start a new game |
| 3 | [Adding Content](Guides/03-AddingContent.md) | import pictures and sounds |
| 4 | [Building and Running](Guides/04-BuildingAndRunning.md) | build, run and ship a game |
| 5 | [Using the Editor](Guides/05-UsingTheEditor.md) | place, move, play and save |
| 6 | [Your First Behavior](Guides/06-YourFirstBehavior.md) | write a script for an entity |
| 7 | [Making Things Collide](Guides/07-MakingThingsCollide.md) | give entities bodies and react to hits |
| 8 | [Making a Prefab](Guides/08-MakingAPrefab.md) | build something once, place it many times |
| 9 | [Reading Input](Guides/09-ReadingInput.md) | map keys and gamepads to actions |
| 10 | [Testing and Profiling](Guides/10-TestingAndProfiling.md) | test a rule, find a slow frame |
| 11 | [Adding a Test Bench Scene](Guides/11-AddingATestBenchScene.md) | add a Sandbox scene with a load, a benchmark and a golden image |
| 12 | [Driving the Editor from a Script](Guides/12-DrivingTheEditorFromAScript.md) | run the editor hidden on a command file, for tests and agents |
| 13 | [Learning Selene](Guides/13-LearningSelene.md) | a workbook: experiments on levels of detail, culling and occlusion, growing with Selene |

## Topics

How each part works. Look things up; no order.

| Looking for | Page |
| --- | --- |
| entities, components, ECS, behaviors (scripts), subsystems, tick order | [World](Technical/World.md) |
| scenes (levels), prefabs, instances, nesting | [Scenes and Prefabs](Technical/ScenesAndPrefabs.md) |
| asset ids, importing, the Content Browser, asset references | [Assets](Technical/Assets.md) |
| sprites, flipbooks (animation), cameras, draw order, debug drawing | [Rendering](Technical/Rendering.md) |
| meshes, glTF, lights in lux and nits, exposure, tonemapping | [Rendering in 3D](Technical/Rendering3D.md) |
| modules: what each owns, the one hook, the registries, editor modules | [Modules](Technical/Modules.md) |
| how a frame is drawn: mesh pages, instances on the GPU, culling, occlusion, levels of detail | [Inside the Renderer](Technical/Renderer.md) |
| how shadows are drawn: cascades, the kept far cascade, casters culled to the sun | [Inside the Shadows](Technical/Shadows.md) |
| how light becomes a picture: the sky light, point and spot lights culled to 32, exposure on the GPU, tonemapping, bloom | [Inside Light and Exposure](Technical/Light.md) |
| how the view modes and overlays work, and every mode's colors | [Inside the Views](Technical/Views.md) |
| virtual geometry: clusters, levels of detail per cluster, the Selene import setting | [Inside Selene](Technical/Selene.md) |
| bodies, colliders, collision, triggers (sensors), gravity | [2D Physics](Technical/Physics2D.md) |
| 3D bodies, colliders, height fields, wheels, raycasts, large worlds | [3D Physics](Technical/Physics3D.md) |
| terrain, height maps, chunks, holes, areas, scatter | [Terrain](Technical/Terrain.md) |
| actions, keys, mouse, gamepad, rebinding in data | [Input](Technical/Input.md) |
| sounds, music, volume | [Audio](Technical/Audio.md) |
| HUD, menus, screens, buttons | [Game UI](Technical/GameUI.md) |
| saving progress, high scores | [Save Games](Technical/SaveGames.md) |
| settings, console variables, console commands | [Settings and Console](Technical/SettingsAndConsole.md) |
| the editor, panels, commands, undo, the command-line tool | [Editor](Technical/Editor.md) |
| profiling, Insights, slow frames, counters, benchmarks, the Sandbox test bench | [Profiling](Technical/Profiling.md) |
| performance, optimization, tricks, quirks, instancing, culling, shadows cost, frames in flight | [Performance](Technical/Performance.md) |
| `MPROPERTY`, `MSTRUCT`, editable and saved values | [Reflection](Technical/Reflection.md) |
| debug panels and tool windows | [Tool UI](Technical/ToolUI.md) |
| modules, projects, the Launcher, `Build.sh`, libraries | [Build System](Technical/BuildSystem.md) |
| `TArray`, `FString`, logging, files, math | [Core Types](Technical/CoreTypes.md) |
| worker threads, `ParallelFor`, waiting for work | [Jobs](Technical/Jobs.md) |
| naming, comments, code layout | [Coding Standard](Technical/CodingStandard.md) |
| which libraries may come in | [Licenses](Technical/Licenses.md) |

## Words

| Word | Means |
| --- | --- |
| entity | a thing in the world: a ship, a rock, a camera |
| component | plain data on an entity that the engine reads: a transform, a sprite, a body |
| behavior | a script on an entity, with its own logic and values (`MBehavior`) |
| subsystem | a manager there is one of: the physics, a score keeper (`MSubsystem`) |
| scene | a saved world, opened in the editor and started by the game |
| prefab | a saved group of entities, placed many times as instances |
| asset | a file the game uses, known by an id that survives renames |
| fixed step | the game's rule step, 60 times a second, the same on every computer |

## Tour

A [walk through the engine's code](Tour/README.md), one route at a time, starting at `main()`.

## Planning

The [roadmap](Technical/Planning/Roadmap.md), the [backlog](Technical/Planning/Backlog.md), the [decisions](Technical/Planning/Decisions.md), the [Selene plan](Technical/Planning/Selene.md) (virtual geometry), and the [reviews](Technical/Planning/Reviews/README.md) of the engine by the teams that built Phase 5 and the Outpost sample.
