# Architecture

## The big picture

The repository holds the engine and, separately, game projects. A game never lives inside the engine folder.

```text
moon/
  Engine/                     the engine: everything a game builds on
  Projects/
    Sandbox/                  a sample game project
    MoonMiner/                the first complete game
```

Projects can live anywhere on disk; `Projects/` is just a convenient place for samples. [Guide 2](../Guides/02-CreatingAProject.md) creates one.

## The engine folder

```text
Engine/
  Build.sh, Build.bat         build the engine or a project
  CMakeLists.txt              the engine as a CMake project
  CMakePresets.json           Debug / Development / Shipping, for IDEs
  CMake/
    EngineSettings.cmake      compiler, configurations, warnings, sanitizers, output folders
    EngineModule.cmake        engine_module, engine_program, engine_project
    EngineProject.cmake       what a game's CMakeLists.txt includes
    Templates/GameMain.cpp.in the generated main() of every game
  ThirdParty/
    ThirdParty.cmake          external libraries, pinned by version and hash
  Source/
    Runtime/                  modules a shipped game uses
      Core/                   engine types, logging, files, math
      Assets/                 asset ids, .meta files, the asset registry, data files
      World/                  entities, components, behaviours, subsystems, transforms, scenes, prefabs
      Physics2D/              2D physics on Box2D: bodies, colliders, contacts
      UI/                     the UI layer: style, fonts, icons, widgets on Dear ImGui
      Engine/                 application loop, input, rendering, assets, platform services
      Projects/               .project files and project templates
    Developer/                modules for tools; a shipped game never links them
      Authoring/              asset import: .meta files for new content
    Programs/                 code for executables
      Game/                   the game program: the main() logic every game shares
      Launcher/               the project browser
      Editor/                 the editor program: EditorProgram, built into each project's <Project>Editor
  Templates/
    Blank/                    the template new projects are created from
  Config/
    Layouts/                  the layout presets, compiled into every program
  Docs/                       this documentation
  Binaries/, Intermediate/    build output (not in git)
```

## Modules

A module is a static library with `Public/` headers (visible to modules that depend on it), `Private/` code, and optionally `Tests/`. [Guide 7](../Guides/07-AddingAModule.md) adds one; [`engine_module`](BuildSystem.md#engine_module) is the build call.

```text
programs    Launcher   <Game>   <Game>Editor   <Game>CLI   Insights    each links only what it needs below
                         └───────────┴─────────────┴──► GameProgram
developer   ProjectBuild   Authoring                                   tools only: a shipped game has neither
runtime     Engine ──► Physics2D ──► World ──► Assets ──► Core
              └──► UI ──► Core      Projects ──► Assets
```

| Module | Depends on | Holds |
| --- | --- | --- |
| **Core** ([types](CoreTypes.md), [utilities](CoreUtilities.md)) | toml++ (private) | engine types (`TArray`, `FString`, ...), [reflection](Reflection.md), logging, checks, results, files and paths, GUIDs, command line, settings, threading and jobs, math, random numbers |
| **[Assets](Assets.md)** | Core; toml++ (private) | `FAssetId`, `FAssetMeta` and `FAssetMetaFile` (.meta files), `MAssetRegistry`, `MDataAsset` (data files) |
| **[World](World.md)** | Core, Assets, EnTT | `MWorld`, `MEntity`, components (the physics' `FBody2DComponent` and `FCollider2DComponent` included), `MBehaviour` and tick groups, `MSubsystem` and `MSession`, [scenes](Scenes.md), [prefabs](Prefabs.md), tweens, [debug drawing](DebugDraw.md) |
| **[Physics2D](Physics2D.md)** | Core, World; Box2D (private) | `MPhysics2D`, the world subsystem that moves bodies and reports contacts, `FContact2D` |
| **[UI](UI.md)** | Core; ImGui and toml++ (private) | `SUI` widgets, `MUIContext` (style, fonts, notifications), `FUIStyle` tokens, `EUIIcon`, panels and layouts |
| **[Engine](EngineModule.md)** | Core, Assets, World, Physics2D, UI, ImGui; SDL3, stb_truetype, stb_vorbis and toml++ (private) | `MApplication` and the frame loop, the game's world with its physics, and `MWorldRenderer`, `MInput`, `MRenderer` with textures, fonts and `FCamera2D`, `MAssetManager`, `MAudio` with `MSound`, [flipbooks](Flipbooks.md), [game UI](GameUI.md), the console, ImGui and UI setup, processes, file dialogs, shell, platform paths |
| **[Projects](ProjectsAndLauncher.md)** | Core, Assets; toml++ (private) | `FProjectDescriptor` (.project files), `FProjectTemplate` |
| **Authoring** | Assets, World | the [commands](Commands.md) and their undo history, scene documents, and [`FAssetImporter`](Assets.md#importing-fassetimporter), which gives new content files their `.meta` files; only tools link it |
| **ProjectBuild** | Engine; Projects, Authoring (private) | `MProjectBuildTask`: builds a project with the build script, then starts its game or editor |
| **GameProgram** | Engine; Projects (private) | `RunGameProgram`: [finds and reads the `.project` file](ProjectsAndLauncher.md#how-a-game-finds-its-project), opens the application, runs the game |
| **EditorProgram** | Engine, GameProgram, Authoring; Projects, ProjectBuild (private) | `RunEditorProgram` and the [editor](Editor.md): the edit world, play in the viewport, the Outliner, Details and the Content Browser |
| **CliProgram** | GameProgram; Projects, Authoring (private) | the [command line tool](CLI.md) of each project, which runs the editor's commands without a window |
| **Launcher** (program) | Engine, Projects, Authoring, ProjectBuild, toml++ | [the project browser](ProjectsAndLauncher.md#the-launcher) |
| **Insights** (program) | Engine | the profiler's viewer over a whole window, for saved `.mtrace` traces |

Dependencies only point downwards. Core never knows about the Engine module; the Engine module never knows about games.

## How a game is built

A game project is its own CMake project. Its `CMakeLists.txt` includes `Engine/CMake/EngineProject.cmake`, which adds the engine as a subfolder of the game's build. [`engine_project`](BuildSystem.md#engine_project) then adds the game:

```text
Projects/Sandbox/CMakeLists.txt
  └─ include(Engine/CMake/EngineProject.cmake)
       ├─ engine settings and functions
       └─ add_subdirectory(Engine)      ← only targets the game uses are built
  └─ engine_project(Sandbox MODULES Sandbox)
       ├─ add_subdirectory(Source/Sandbox)        the gameplay module
       └─ executable "Sandbox" = generated main() + GameProgram + Sandbox module
```

The game executable is assembled from three parts:

1. A **generated `main()`**, which calls `RunGameProgram(..., "Sandbox", &CreateGame)`.
2. **GameProgram**, which opens the window and runs the frame loop.
3. The **gameplay module**, whose `IMPLEMENT_GAME(MSandboxGame)` defines `CreateGame()` ([`MGame`](EngineModule.md#mapplicationclient-and-mgame)).

Everything is linked statically into one file, including SDL. A shipped game needs only the system's C and C++ runtime libraries.

### Why each project builds the engine

The engine is compiled as part of each project's build instead of being installed once. This keeps things simple: no install step, no binary compatibility between engine and game builds, and a change to the engine is picked up by the next game build. ccache makes the repeated compilation cheap.

## How the Launcher opens a project

```text
Open ──► FProjects::LoadDescriptor(Sandbox.project)     validate the file
     ──► FAssetImporter::ImportNewFiles(Projects/Sandbox/Content)   .meta files for new content
     ──► MProcess::Create(Engine/Build.sh <Config> --project Projects/Sandbox)
          (output streamed into the Launcher's log every frame)
     ──► exit code 0? ──► MProcess::Launch(Projects/Sandbox/Binaries/<Config>/Sandbox)
```

The Launcher is a client of the same [build script](BuildSystem.md#buildsh) you use in a terminal. It does nothing a terminal cannot do. [Opening a project, step by step](ProjectsAndLauncher.md#opening-a-project-step-by-step) has the details.

## The frame loop

[`MApplication::Run`](EngineModule.md#mapplication) drives an [`MApplicationClient`](EngineModule.md#mapplicationclient-and-mgame) (a game, the Launcher, or a future tool):

```text
OnStart, then the -Exec commands
loop until exit requested:
    poll platform events → MInput, ImGui
    input actions
    begin ImGui frame
    OnFixedUpdate, then the world's fixed step   × N  (N = whole fixed steps that fit in the elapsed time, at most p.MaxStepsPerFrame)
    OnUpdate(DeltaTime), then the world's update, then the developer tools
    clear → world camera → OnRenderBackground → world sprites → OnRender → UI overlays → draw ImGui → present
OnShutdown
```

[A Trip to the Moon](ATripToTheMoon.md#9-one-frame) follows one frame step by step.

- **Fixed steps** (60 per second by default) keep simulation independent of the frame rate. Leftover time carries to the next frame; `GetFixedStepAlpha()` reports it as a 0..1 fraction for smooth drawing. [Guide 3](../Guides/03-WritingGameCode.md#moving-things-smoothly) shows how a game uses it.

### Fixed steps and frames

A frame lasts as long as the machine needs to draw it; a fixed step always lasts the same, 1/60 of a second (16.7 ms). Each frame, the loop adds the frame's time to what was left over, runs as many whole steps as fit, and keeps the rest:

```
frame 1 takes 25 ms:  25.0 gathered → 1 step  → 8.3 left   (alpha 0.50)
frame 2 takes 10 ms:  18.3 gathered → 1 step  → 1.7 left   (alpha 0.10)
frame 3 takes  8 ms:   9.7 gathered → 0 steps → 9.7 left   (alpha 0.58)
frame 4 takes 40 ms:  49.7 gathered → 2 steps → 16.3 left  (alpha 0.98)
```

The rules run in the steps; everything is drawn once per frame, blended between the last two steps by the alpha, so motion looks smooth whatever the frame rate.

| Gives | Because |
| --- | --- |
| **The same game on every machine** | a jump goes as high on a slow machine as on a fast one, because the rules always see the same step |
| **Repeatable runs** | the same inputs give the same results, which recorded tests and replays rely on |
| **Smooth drawing at any frame rate** | the blend fills the time between steps |

| Costs | So |
| --- | --- |
| **Input waits for a step** | what the player presses acts at the next fixed step, up to one step later |
| **What is drawn trails the rules** | the blend shows a moment between the last two steps, up to one step behind them |
| **A slow machine can fall behind** | when steps take longer than the time they cover, the loop runs at most `p.MaxStepsPerFrame` of them in a frame and lets the rest go, so the game slows down instead of freezing |
| **Two kinds of update** | rules go in fixed updates; what only looks, such as a blink, can go in the per-frame update |
- **DeltaTime** is clamped to 0.25 seconds, so a breakpoint or a dragged window never produces one huge step.
- A minimized window sleeps instead of rendering.

## Threads

Gameplay runs on one thread, the main thread, and its results never depend on how many threads the machine has. Other work runs beside it, and is built so it can move to other threads without changing the code around it:

| Work | Thread |
| --- | --- |
| gameplay: the game's callbacks, the world's subsystems and behaviours | the main thread |
| the physics' inner work | worker threads of the [job system](CoreUtilities.md#jobs-mjobsystem), with the same results to the bit as one thread |
| mixing sounds | the audio device's own thread |
| reading files and decoding images | worker threads, as requests that hand back results |
| drawing | the main thread, from a snapshot of what to draw |

Four rules make this work, and all engine and game code follows them:

- **One owner per piece of data.** Each piece of data has one owner that writes it; everything else reads it through the owner, never from another thread in the middle of a frame.
- **Drawing reads a snapshot.** Each frame the game builds what to draw as plain data (`FRenderFrame`: the camera, the sorted sprites, the debug shapes), and drawing reads only that, never the live world. So drawing can later move to a thread of its own without touching gameplay.
- **Loading is a request, then a result.** A load starts with a request and ends with a result handed back on the main thread; nothing waits on a file in the middle of a frame.
- **No mutable globals**, so a worker never meets hidden shared state ([Coding Standard](CodingStandard.md)).

| Gives | Costs |
| --- | --- |
| gameplay code never needs a lock, and gives the same results on every machine | gameplay itself uses one core; work over very many things goes to jobs, as the physics does |
| work can move to other threads later without rewriting gameplay | data passes between threads as copies and results, not as shared pointers |

## Libraries the engine is built on

The engine writes its own code for small problems and uses a library where a problem is large and hard. Each is pinned by version and checked by hash when it downloads, in `Engine/ThirdParty/ThirdParty.cmake`; a library that is a single file or a few is fetched as those files only. Each one's license is on the allowed list in [Licenses](Licenses.md), and its text ships with every program.

| Library | Version | Does | Where |
| --- | --- | --- | --- |
| SDL3 | 3.4 | the window, input, 2D drawing, audio streams, images, processes, file dialogs | the Engine module; no SDL type appears in a public header |
| Dear ImGui | 1.93, docking | the immediate-mode UI under the engine's [UI layer](UI.md) | the UI module |
| EnTT | 4.0 | the storage of entities and components ([how the world stores entities](World.md#how-the-world-stores-entities)) | inside the World module |
| Box2D | 3.2 | the [2D physics](Physics2D.md) | inside the Physics2D module |
| toml++ | 3.5 | reading TOML files: projects, data, scenes, settings | inside Core, Assets and Projects |
| stb_truetype, stb_vorbis | one pinned version | turning fonts into glyphs; decoding Ogg sounds | Engine |
| doctest | 2.5 | the tests | test programs only |
| Inter, JetBrains Mono, Lucide | fonts | the UI's text, code and icons, compiled into the UI module | UI |

[Guide 8](../Guides/08-AddingAThirdPartyLibrary.md) adds a library.

## Where to read next

- [A Trip to the Moon](ATripToTheMoon.md): the code path from a game's `main()` to its first rule, stop by stop.
- [Build System](BuildSystem.md): the CMake functions and the build script.
- [Core Types](CoreTypes.md): the types all engine code is written with.
- [Engine Module](EngineModule.md): the application, input, rendering, assets and platform APIs.
- [Assets](Assets.md): asset ids, `.meta` files and data files.
- [Projects and the Launcher](ProjectsAndLauncher.md): `.project` files, templates and the Launcher.
- The [guides](../README.md#guides), to use all of this step by step.
