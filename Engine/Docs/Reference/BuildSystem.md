# Build System and Projects

The engine and every game are built with one script, `Build.sh` (`Build.bat` on Windows). Underneath it are CMake and Ninja, but no file holds raw CMake: each module, program and game is one call that names its folder and its dependencies.

```
moon/
├─ Engine/
│  ├─ Source/Runtime/      Core · Assets · World · Physics2D · UI · Engine · Projects
│  ├─ Source/Developer/    Authoring (commands, undo) · ProjectBuild
│  ├─ Source/Programs/     Game · Editor · CLI · Launcher · Insights
│  ├─ Templates/Blank/     what a new project starts from
│  └─ Build.sh, Build.bat
└─ Projects/
   └─ MoonMiner/
      ├─ MoonMiner.project
      ├─ CMakeLists.txt    engine_project(MoonMiner MODULES MoonMiner)
      ├─ Content/          assets and their .meta files
      ├─ Config/           settings files (optional)
      └─ Source/MoonMiner/ the gameplay module
```

## Modules

A module is a folder with `Public/` headers, `Private/` sources and, optionally, `Tests/`. Its `CMakeLists.txt` is one call:

```cmake
engine_module(MoonMiner
    PUBLIC_DEPS   Core World Engine Physics2D
)
```

| Part | Means |
| --- | --- |
| `PUBLIC_DEPS` | modules and libraries its public headers need; whoever depends on it gets them too |
| `PRIVATE_DEPS` | what only its own sources use |
| `LINUX_DEPS`, `WINDOWS_DEPS` | dependencies on one platform |
| `Tests/` | becomes `<Module>Tests`, run by `--test`; a new `Tests/` folder is found at the next build |

Files are found by themselves: a new `.cpp` is built on the next build. A dependency name that matches nothing is reported with the module that asked for it.

`engine_program(Name DEPS … SMOKE_TEST_ARGUMENTS …)` makes an executable the same way; the smoke test runs it for a few frames in an invisible window.

## Game projects

A project's `CMakeLists.txt` calls `engine_project(MoonMiner MODULES MoonMiner)`. That builds three programs from the same gameplay modules:

| Program | Is |
| --- | --- |
| `MoonMiner` | the game |
| `MoonMinerEditor` | its [editor](Editor.md) (not in Shipping) |
| `MoonMinerCLI` | its command-line tool (not in Shipping) |

The `.project` file names the project and its startup scene:

```toml
[Project]
Name = "MoonMiner"
Id = "7c63127a-03c3-47e8-b214-90cfd0798fac"
Version = "0.1.0"
Description = "Mine moon rocks, dodge debris, and bring the ore home before the oxygen runs out."
StartupScene = "1af80eda-4cca-4d64-a28b-51c32feb46f3"
```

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

Programs land in `<root>/Binaries/<Configuration>/`, beside a `ThirdPartyNotices.txt` with every license they carry. The project's `CMakePresets.json` gives IDEs the same three configurations and folders. ccache is used when installed, and so is a fast linker: mold, else lld outside Shipping builds. Static libraries are thin: they list their object files rather than copying them. Touching one Outpost file and building only the game takes under a second with lld, against about six with the default linker. The engine test `Engine.BuildCheck` fails when the static libraries are not thin.

Building never cooks content. To make a project load faster, cook it once, and again after changing models; an unchanged model is skipped:

```sh
Projects/Outpost/Binaries/Development/OutpostCLI asset.cook   # 4.4 s cold for Outpost, 0.03 s warm
```

Cooked files go to `<Project>/Intermediate/Cooked/`, so `--clean` keeps them but deleting `Intermediate/` drops them. Set `MOON_COOKED_DATA` to a folder to share them between worktrees; files are named by a hash of their source, so sharing never serves stale data.

## Inside a build

```
Build.sh Development
  └─ first time: cmake -G Ninja ─▶ Intermediate/Development/build.ninja
       engine_module: every file under Public/ and Private/ (looked for again at each build)
       dependency names ─▶ targets; unknown names reported once everything is read
  └─ ninja ─▶ ccache g++ ─▶ .o ─▶ ar --thin ─▶ .a lists the .o files
           ─▶ mold (else lld) links the program ─▶ Binaries/Development/
  └─ --test: ctest over the module tests, smoke tests and golden images
```

Each configuration has its own build folder, so switching between Debug and Development rebuilds nothing. A new file needs no edit to a build file: the module's file list is checked at each build.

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

| | |
| --- | --- |
| **What it buys** | a 2D scene pays nothing for 3D physics; the run order within a tick group is the order of registration, never the order the linker or loader chose |
| **The catch** | until its first component, `GetSubsystem` returns null, so code looks it up where it uses it; types registered after a world was made never reach that world |
| **How to see it** | Insights' Timeline shows a subsystem's zones, such as `Physics3D.Step`, only in a world that made it; [A subsystem](World.md#a-subsystem) has the rules |

### A fast linker and thin libraries

Linking is the step that runs after every change, however small. Two choices make it short:

```
ordinary:  a.o b.o ─▶ libWorld.a (a copy of a.o b.o) ─▶ ld reads every copy ─▶ program
thin:      a.o b.o ─▶ libWorld.a (paths to a.o b.o)  ─▶ mold reads a.o b.o in parallel ─▶ program
```

A thin archive (`ar --thin`) holds only the paths of its object files, so making one writes a few kilobytes instead of copying every object again. mold, or else lld, links on many threads; outside Shipping the build uses the first one it finds, and the lld build of Development also warns when a library is named before one it needs (`--warn-backrefs`), which keeps the dependency lists honest.

| | |
| --- | --- |
| **What it buys** | a game relinks in under a second instead of about five; Outpost's libraries went from 523 MB to 2.7 MB |
| **The catch** | a thin library is useless without the object files beside it, so it cannot be handed to anyone; Shipping keeps the default linker |
| **How to see it** | `ls -la Intermediate/Development/**/*.a`: a few kilobytes each; time `Build.sh --project … --target <Game>` after touching one file |

### ccache

When `ccache` is installed, the build runs every compile through it. ccache keys a result by a hash of the source, the headers it includes and the compiler's options; the same key returns the stored object instead of compiling. Its cache is shared by every build folder and worktree on the machine, so a fresh checkout of a branch already built elsewhere compiles in seconds.

| | |
| --- | --- |
| **What it buys** | a clean rebuild of unchanged files is a cache read |
| **The catch** | none worth counting: a changed header still rebuilds what includes it; the cache takes disk space |
| **How to see it** | `ccache -s` shows the hits and misses of the last builds |

### Shipping leaves the developer tools out

Shipping builds define `ENGINE_BUILD_SHIPPING=1`, and the code built under it leaves out the console and its commands, the debug drawing and views, the developer panels, Insights' recording (the trace macros compile to nothing) and checks. The project makes no `<Project>Editor` and no `<Project>CLI` in Shipping.

| | |
| --- | --- |
| **What it buys** | smaller, faster games, with no way for players to reach developer commands |
| **The catch** | anything that needs a console command or a view cannot be tested in Shipping; a golden-image test that runs console commands is skipped there |
| **How to see it** | `Build.sh Shipping --project …`: the `Binaries/Shipping` folder holds only the game |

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
| `toml++` | toml++ | settings, scenes and data files | MIT |
| `EnTT` | EnTT | the world's packed component storage | MIT |
| `Box2D` | Box2D | 2D physics | MIT |
| `Box3D` | Box3D, in double precision | 3D physics | MIT (with verstable and a qsort, MIT) |
| `stb_vorbis` | stb_vorbis | `.ogg` sounds | MIT or public domain |
| `stb_image` | stb_image and stb_image_write, PNG and JPEG only | images: textures, model images, 16-bit height maps, screenshots | MIT or public domain |
| `mikktspace` | MikkTSpace, two files | tangents for normal maps | zlib |
| `doctest` | doctest | tests | MIT |

Shaders are written in Slang, in `Engine/Shaders/`. The build downloads the Slang compiler (Apache 2.0 with the LLVM exception), turns each shader into SPIR-V and puts it inside the program, so nothing of Slang ships. A module compiles its shaders with `engine_shaders(<Module> <files>)`; its code includes `Shaders/<Name>.spv.h` for the SPIR-V and `Shaders/<Name>.layout.h` for where the shader places each struct field, read from the compiler's reflection. Files that hold only shared code (such as `Lighting.slang` or `module Instance;`) are not listed: they are imported, the compiler's dependency file tracks them, so changing one rebuilds the shaders that use it, and while a program runs, saving one reloads the shaders that import it.

Modules then list `toml++` in their dependencies. Only permissive licenses are allowed; the license text goes into `Engine/ThirdParty/Licenses/` so it ships with every program. See [Licenses](Licenses.md).

## The Launcher

`Engine/Binaries/<Configuration>/Launcher` lists your projects, builds and opens them (**Build & Run**, **Open in Editor**), and creates new ones from `Engine/Templates/`. A template is a folder copied with its placeholders filled in: `__ProjectName__` in file names, `{{ProjectName}}`, `{{ProjectId}}` and `{{EngineDirectory}}` in files. Each action shows the same command for a terminal, such as `Launcher -NewProject=MyGame -Location=Projects`.

## Next

[Guide 2](../Guides/02-CreatingAProject.md) creates a project; [Guide 4](../Guides/04-BuildingAndRunning.md) builds and runs it.
