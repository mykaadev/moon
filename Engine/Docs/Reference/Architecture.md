# Architecture

## The big picture

The repository holds the engine and, separately, game projects. A game never lives inside the engine folder.

```text
moon/
  Engine/                     the engine: everything a game builds on
  Projects/
    Sandbox/                  a sample game project
```

Projects can live anywhere on disk; `Projects/` is just a convenient place for samples.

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
      Engine/                 application loop, input, rendering, ImGui, platform services
      Projects/               .project files and project templates
    Programs/                 code for executables
      Game/                   the game program: the main() logic every game shares
      Launcher/               the project browser
  Templates/
    Blank/                    the template new projects are created from
  Docs/                       this documentation
  Binaries/, Intermediate/    build output (not in git)
```

## Modules

A module is a static library with `Public/` headers (visible to modules that depend on it), `Private/` code, and optionally `Tests/`.

```text
Launcher (program)   ──► Engine, Projects
<Game> (executable)  ──► GameProgram ──► Engine
Engine               ──► Core
Projects             ──► Core
```

| Module | Depends on | Holds |
| --- | --- | --- |
| **Core** | nothing | engine types (`TArray`, `FString`, ...), logging, checks, results, files and paths, GUIDs, command line, threading, math |
| **Engine** | Core, ImGui, SDL3 (private) | `MApplication` and the frame loop, `MInput`, `MRenderer`, ImGui setup, processes, file dialogs, platform paths |
| **Projects** | Core, toml++ (private) | `FProjectDescriptor` (.project files), `FProjectTemplate` |
| **GameProgram** | Engine | `RunGameProgram`: parses the command line, opens the application, runs the game |
| **Launcher** (program) | Engine, Projects, toml++ | the project browser |

Dependencies only point downwards. Core never knows about the Engine module; the Engine module never knows about games.

## How a game is built

A game project is its own CMake project. Its `CMakeLists.txt` includes `Engine/CMake/EngineProject.cmake`, which adds the engine as a subfolder of the game's build:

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
3. The **gameplay module**, whose `IMPLEMENT_GAME(MSandboxGame)` defines `CreateGame()`.

Everything is linked statically into one file, including SDL. A shipped game needs only the system's C and C++ runtime libraries.

### Why each project builds the engine

The engine is compiled as part of each project's build instead of being installed once. This keeps things simple: no install step, no binary compatibility between engine and game builds, and a change to the engine is picked up by the next game build. ccache makes the repeated compilation cheap.

## How the Launcher opens a project

```text
Open ──► FProjectDescriptor::Load(Sandbox.project)        validate the file
     ──► MProcess::Create(Engine/Build.sh <Config> --project Projects/Sandbox)
          (output streamed into the Launcher's log every frame)
     ──► exit code 0? ──► MProcess::Launch(Projects/Sandbox/Binaries/<Config>/Sandbox)
```

The Launcher is a client of the same build script you use in a terminal. It does nothing a terminal cannot do.

## The frame loop

`MApplication::Run` drives an `MApplicationClient` (a game, the Launcher, or a future tool):

```text
OnStart
loop until exit requested:
    poll platform events → MInput, ImGui
    begin ImGui frame
    OnFixedUpdate × N      (N = whole fixed steps that fit in the elapsed time, at most 5)
    OnUpdate(DeltaTime)
    clear → OnRender → draw ImGui → present
OnShutdown
```

- **Fixed steps** (60 per second by default) keep simulation independent of the frame rate. Leftover time carries to the next frame; `GetFixedStepAlpha()` reports it as a 0..1 fraction for smooth drawing.
- **DeltaTime** is clamped to 0.25 seconds, so a breakpoint or a dragged window never produces one huge step.
- A minimized window sleeps instead of rendering.

## Where to read next

- [Build System](BuildSystem.md): the CMake functions and the build script.
- [Core Types](CoreTypes.md): the types all engine code is written with.
- [Engine Module](EngineModule.md): the application, input, rendering and platform APIs.
