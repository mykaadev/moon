# Build System and Projects

The engine and every game are built with one script, `Build.sh` (`Build.bat` on Windows). Underneath it are CMake and Ninja, but no file holds raw CMake: each module, program and game is one call that names its dependencies. Modules are found by their folders; nothing lists them.

```
moon/
├─ Engine/
│  ├─ Source/Engine/       every engine module, one folder each (the list below)
│  ├─ Source/Programs/     Game · Editor · CLI · Launcher · Insights
│  ├─ Templates/Blank/     what a new project starts from
│  └─ Build.sh, Build.bat
└─ Projects/
   └─ MoonMiner/
      ├─ MoonMiner.project
      ├─ CMakeLists.txt    engine_project(MoonMiner)
      ├─ Content/          assets and their .meta files
      ├─ Config/           settings files (optional)
      └─ Source/MoonMiner/ the gameplay module
```

## Modules

A module is a folder with `Public/` headers, `Private/` sources and, optionally, `Tests/`. Its `CMakeLists.txt` is one call:

```cmake
engine_module(MoonMiner
    PUBLIC_DEPS   Core World Application Physics2D
)
```

Every engine module lives in `Engine/Source/Engine/<Name>` and uses only the modules above it in this list:

| Module | Holds | Uses |
| --- | --- | --- |
| Core | containers, strings, math, files, jobs, reflection, settings, logging | — |
| Assets | the asset registry (ids, file changes, text), the loader, images, meshes | Core |
| World | entities, components, scenes, prefabs, tweens, flipbooks, debug drawing | Core · Assets |
| Physics2D, Physics3D | the physics worlds and their colliders | World |
| Terrain | height-map terrain and its layers | Physics3D |
| UI | the tool and game UI layer: style, widgets, docking | Core |
| Projects | `.project` files and the project list | Assets |
| Platform | the window, the file dialog, processes, paths, the shell | Core |
| Input | devices, input actions, the free camera, the platform event loop | World · UI · Platform |
| Audio | sounds, the sound player, placed sounds | World |
| Rendering | the renderer, the world renderer and its frames, GPU textures and meshes, the shaders | World · UI · Platform |
| GameUI | widget files, their layout and screens | UI · Input · Rendering |
| Application | the frame loop, the console, saves, benchmarks, the developer tools, profiling | everything above |
| Authoring | editing commands, undo, asset import, cooking | World (tools only) |
| ProjectBuild | building a project from a tool | Platform · Projects · Authoring (tools only) |

Games and programs link `Application`. A public folder name belongs to one module, so `#include "Rendering/MRenderer.h"` says where the file is.

| Part | Means |
| --- | --- |
| `PUBLIC_DEPS` | modules and libraries its public headers need; whoever depends on it gets them too |
| `PRIVATE_DEPS` | what only its own sources use |
| `TEST_DEPS` | what only its `Tests/` use, such as `Authoring` for `FPhysics3DContentCheck` |
| `LINUX_DEPS`, `WINDOWS_DEPS` | dependencies on one platform |
| `Tests/` | becomes `<Module>Tests`, run by `--test`; a new `Tests/` folder is found at the next build. The tests also see the module's `Private/` headers, so private libraries get tests too; in tests, a private header wins over a dependency's public header of the same path |

Files are found by themselves: a new `.cpp` is built on the next build. So are modules: every folder `Engine/Source/<Group>/<Module>/` and every `<Project>/Source/<Module>/` that holds a `CMakeLists.txt` is added, so a new module is a new folder. A dependency name that matches nothing is reported with the module that asked for it.

### Startup code

A module that registers types or needs the program's services gives itself a class in `Private/M<Module>Module.cpp`:

```cpp
class MTerrainModule final : public MModule
{
public: // Functions
    void RegisterTypes(MComponentRegistry& Types) override { MTerrain::RegisterComponents(Types); }
    void Startup(const FModuleContext& Context) override { MTerrain::RegisterSubsystem(Context.Types, &Context.Jobs, &Context.Loader, Context.Debug); }
};

IMPLEMENT_MODULE(MTerrainModule)
```

| Hook | Runs |
| --- | --- |
| `RegisterTypes(Types)` | in every program, the CLI too, before any scene loads: components, behaviors, scene settings, data structs |
| `Startup(Context)` | once the application's services exist; `FModuleContext` holds the type registry, the session, the jobs, the settings, the asset registry and loader, the flipbook library, the audio and the debug drawing |
| `Shutdown()` | after the last world ends, before the services go |

Static libraries drop objects nothing refers to, so the build does not rely on static initializers. It writes each executable a `Generated/<Target>Modules.cpp` that makes the linked modules with startup code, in dependency order: a module starts after what its `engine_module` line depends on (depth first, in the order the line names them) and shuts down before it. The program logs `Started the modules: Physics2D, Physics3D, Terrain, Application, MoonMiner.`, and no code names a module. A tool that makes worlds without an application registers the same types with `MModule::RegisterAllTypes(MModule::CreateLinked(), Types)`.

Components and subsystems go to the type registry, debug categories to the debug drawing ([the registry](Reflection.md#components-and-behaviors-in-tools)).

`engine_program(Name DEPS … SMOKE_TEST_ARGUMENTS …)` makes an executable the same way; the smoke test runs it for a few frames in an invisible window.

## Game projects

A project's `CMakeLists.txt` calls `engine_project(MoonMiner)`. Each folder of `Source/` with a `CMakeLists.txt` is one of its gameplay modules, and the call builds three programs from them:

| Program | Is |
| --- | --- |
| `MoonMiner` | the game |
| `MoonMinerEditor` | its [editor](Editor.md) (not in Shipping) |
| `MoonMinerCLI` | its command-line tool (not in Shipping) |

A project's gameplay module takes the project's name, so a project may not be called after an engine target. The build writes the reserved names itself, so a new module or library is reserved the moment it is added: every engine module and program, every short name given to `engine_register_dependency` and the CMake target behind it when it has no `::` (such as `ThirdPartyImGui`), `Engine` and `EngineSettings`. A project build's own modules are left out. `FProjects::ValidateName("Rendering")` fails with *The engine already uses the name 'Rendering'*.

The `.project` file names the project and its startup scene:

```toml
[Project]
Name = "MoonMiner"
Id = "7c63127a-03c3-47e8-b214-90cfd0798fac"
Version = "0.1.0"
Description = "Mine moon rocks, dodge debris, and bring the ore home before the oxygen runs out."
StartupScene = "1af80eda-4cca-4d64-a28b-51c32feb46f3"
```

A project's tests include `<Project>Game.Modules`, which checks that the game starts each of the project's modules with startup code.

A built game finds its `.project` two folders up from `Binaries/<Configuration>/`; elsewhere, pass `-Project=<file>`.

## Building

```sh
Engine/Build.sh                                     # the engine: libraries, Launcher, Insights, tests
Engine/Build.sh Debug --test                        # a Debug build, then the tests
Engine/Build.sh --project Projects/MoonMiner --run  # build the game and start it
```

| Option | Does |
| --- | --- |
| `Debug`, `Development`, `Shipping` | the configuration; Development by default |
| `--project <folder or .project>` | builds a game instead of the engine |
| `--target <name>` | builds one program only, such as `SandboxGame`, the game without its editor |
| `--test`, `--run`, `--clean` | runs the tests; starts the program, and alone builds only that program; deletes the build files first |

| Configuration | For | Checks | Sanitizers |
| --- | --- | --- | --- |
| **Debug** | finding bugs: no optimization | on | address and undefined behavior |
| **Development** | daily work: optimized, with debug info | on | off |
| **Shipping** | players: no editor, console, profiler or cheats | off | off |

Shipping builds define `ENGINE_BUILD_SHIPPING=1`, and the code built under it leaves out the console and its commands, the debug drawing and views, the developer panels, Insights' recording and checks; the project makes no `<Project>Editor` and no `<Project>CLI`. Games are smaller and faster, and players cannot reach developer commands, but nothing that needs a console command or a view can be tested there: a golden-image test that runs console commands is skipped.

Programs land in `<root>/Binaries/<Configuration>/`, beside a `ThirdPartyNotices.txt` with every license they carry. The project's `CMakePresets.json` gives IDEs the same three configurations and folders. ccache is used when installed, and so is a fast linker: mold, else lld outside Shipping builds. Static libraries are thin: they list their object files rather than copying them. Touching one Outpost file and building only the game takes under a second with lld, against about six with the default linker. The engine test `Engine.BuildCheck` fails when the static libraries are not thin.

Building never cooks content. To make a project load faster, cook it once, and again after changing models; an unchanged model is skipped:

```sh
Projects/Outpost/Binaries/Development/OutpostCLI asset.cook   # 4.4 s cold for Outpost, 0.03 s warm
```

Cooked files go to `<Project>/Intermediate/Cooked/`, so `--clean` keeps them but deleting `Intermediate/` drops them. Set `MOON_COOKED_DATA` to a folder to share them between worktrees; [how a cooked file matches its model](Assets.md#cooked-data-keyed-by-a-content-hash).

## Inside a build

```
Build.sh Development
  └─ first time: cmake -G Ninja ─▶ Intermediate/Development/build.ninja
       engine_module: every file under Public/ and Private/ (looked for again at each build)
       dependency names ─▶ targets; unknown names reported once everything is read
  └─ ninja ─▶ ccache g++ ─▶ .o ─▶ ar --thin ─▶ .a lists the .o files
       (ccache, when installed, returns a stored object for the same source, headers and options)
           ─▶ mold (else lld) links the program ─▶ Binaries/Development/
  └─ --test: ctest over the module tests, smoke tests and golden images
```

Each configuration has its own build folder, so switching between Debug and Development rebuilds nothing. ccache's cache is shared by every build folder and worktree on the machine, so a fresh checkout of a branch built elsewhere compiles in seconds; `ccache -s` shows its hits and misses. A new file needs no edit to a build file: the module's file list is checked at each build.

### Modules that register themselves

A module plugs its types into the engine with two functions it offers, which the application calls in a fixed order:

```cpp
MPhysics3D::RegisterComponents(Types);                                       // its components, for the editor and tools
MPhysics3D::RegisterSubsystem(Types, Jobs, &Assets.GetLoader(), Debug);     // its subsystem and its debug drawings
```

A game does the same in `FApplicationDesc::RegisterComponents`, called before the first world is made. Registration is a call, never a static object that registers itself at startup: the linker leaves out of a program any object file of a static library that nothing names, and such an object would vanish with it.

A registered subsystem is not made yet. The world listens for the first of the components it is used with; that addition makes it, and the world stops listening:

```
RegisterSubsystem(MPhysics3D, UsedWith = {FBody3DComponent, FCollider3DComponent})
world made ─▶ waits on both
first FBody3DComponent added ─▶ MPhysics3D made, starts before its tick group runs ─▶ stop waiting
```

| Gives | Costs |
| --- | --- |
| a 2D scene pays nothing for 3D physics; the run order within a tick group is the order of registration, never the order the linker or loader chose | until its first component, `GetSubsystem` returns null, so code looks it up where it uses it; types registered after a world was made never reach that world |

Insights' Timeline shows a subsystem's zones, such as `Physics3D.Step`, only in a world that made it; [A subsystem](World.md#a-subsystem) has the rules.

### A fast linker and thin libraries

Linking is the step that runs after every change, however small. Two choices make it short:

```
ordinary:  a.o b.o ─▶ libWorld.a (a copy of a.o b.o) ─▶ ld reads every copy ─▶ program
thin:      a.o b.o ─▶ libWorld.a (paths to a.o b.o)  ─▶ mold reads a.o b.o in parallel ─▶ program
```

A thin archive (`ar --thin`) holds only the paths of its object files, so making one writes a few kilobytes instead of copying every object again. mold, or else lld, links on many threads; outside Shipping the build uses the first one it finds, and the lld build of Development also warns when a library is named before one it needs (`--warn-backrefs`), which keeps the dependency lists honest.

| Gives | Costs |
| --- | --- |
| a game relinks in about a second, and its libraries are a few megabytes | a thin library is useless without the object files beside it, so it cannot be handed to anyone; Shipping keeps the default linker |

`ls -la Intermediate/Development/**/*.a` shows a few kilobytes each; time `Build.sh --project … --target <Game>` after touching one file.

## Third-party libraries

Every library is pinned in `Engine/ThirdParty/ThirdParty.cmake` by version and SHA256, and given a short name. A small library is fetched as single files, never its whole repository:

```cmake
engine_fetch_files(tomlplusplus
    BASE_URL https://raw.githubusercontent.com/marzer/tomlplusplus/v3.5.1
    FILES toml.hpp 5825db469880415c1698c6f4fa3197b68cd0d14aafcc73abc3703fb5dfe7091a
)
add_library(ThirdPartyToml INTERFACE)
target_include_directories(ThirdPartyToml SYSTEM INTERFACE "${tomlplusplus_FILES_DIR}")
engine_register_dependency(toml++ ThirdPartyToml)
```

The engine is built on these:

| Name | Library | For | License |
| --- | --- | --- | --- |
| `SDL3` | SDL 3 | windows, input, sound, files | zlib |
| `Vulkan` | Vulkan headers, volk, Vulkan Memory Allocator | drawing on the GPU | MIT |
| `cgltf` | cgltf, one file | reading glTF models | MIT (with jsmn, MIT) |
| `ImGui` | Dear ImGui | the UI layer's widgets | MIT |
| `toml++` | toml++ | reading TOML; Core reads it only through `FTomlNode`, and a few modules still read it directly | MIT |
| `EnTT` | EnTT | the world's packed component storage | MIT |
| `Box2D` | Box2D | 2D physics | MIT |
| `Box3D` | Box3D, in double precision | 3D physics | MIT (with verstable and a qsort, MIT) |
| `stb_vorbis` | stb_vorbis | `.ogg` sounds | MIT or public domain |
| `stb_image` | stb_image and stb_image_write, PNG and JPEG only | images: textures, model images, 16-bit height maps, screenshots | MIT or public domain |
| `mikktspace` | MikkTSpace, two files | tangents for normal maps | zlib |
| `doctest` | doctest | tests | MIT |

Shaders are written in Slang, in `Engine/Source/Engine/Rendering/Shaders/`. The build downloads the Slang compiler (Apache 2.0 with the LLVM exception), turns each shader into SPIR-V and puts it inside the program, so nothing of Slang ships. A module compiles its shaders with `engine_shaders(<Module> <files>)`; its code includes `Shaders/<Name>.spv.h` for the SPIR-V and `Shaders/<Name>.layout.h` for where the shader places each struct field, read from the compiler's reflection. Files that hold only shared code (such as `Lighting.slang` or `module Instance;`) are not listed: they are imported, the compiler's dependency file tracks them, so changing one rebuilds the shaders that use it, and while a program runs, saving one reloads the shaders that import it.

A module that uses the library then lists its name, such as `toml++`, in its dependencies. Only permissive licenses are allowed; the license text goes into `Engine/ThirdParty/Licenses/` so it ships with every program. See [Licenses](Licenses.md).

## The Launcher

`Engine/Binaries/<Configuration>/Launcher` lists your projects, builds and opens them (**Build & Run**, **Open in Editor**), and creates new ones from `Engine/Templates/`. A template is a folder copied with its placeholders filled in: `__ProjectName__` in file names, `{{ProjectName}}`, `{{ProjectId}}` and `{{EngineDirectory}}` in files. Each action shows the same command for a terminal, such as `Launcher -NewProject=MyGame -Location=Projects`.

The Launcher and the editor's **Build & Run** (Ctrl B) build through `MProjectBuildTask`. The editor reads the output line by line, keeping the compiler's errors:

```cpp
Task->Update();                                    // each frame
for (const FString& Line : Task->TakeNewLines())   // whole lines only; a half-written one waits
{
    // keep the compiler's errors, show the rest
}
```

The Launcher shows the whole log, `Task->GetLog()`, as it grows.

## Next

[Guide 2](../Guides/02-CreatingAProject.md) creates a project; [Guide 4](../Guides/04-BuildingAndRunning.md) builds and runs it.
