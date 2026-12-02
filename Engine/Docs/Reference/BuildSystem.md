# Build System

The build uses CMake and Ninja underneath, but engine and game code never contain raw CMake. Every module, program and project is one function call. [Guide 7](../Guides/07-AddingAModule.md) uses these functions step by step; [guide 8](../Guides/08-AddingAThirdPartyLibrary.md) adds a third-party library.

## The three functions

### `engine_module`

```cmake
engine_module(Runtime
    PUBLIC_DEPS   Core
    PRIVATE_DEPS  SDL3
    LINUX_DEPS    ...
    WINDOWS_DEPS  ...
)
```

Creates a static library from the headers under `Public/` and `Private/` and the `.cpp` files under `Private/`, of which there must be at least one (`Public/` headers are visible to dependents; `Private/` ones are not; a `.cpp` under `Public/` is never compiled). If the module has a `Tests/` folder, it also creates `<Name>Tests` and registers it with CTest ([guide 6](../Guides/06-WritingTests.md)). Engine module tests build when `ENGINE_BUILD_TESTS` is on, which it is by default only in engine builds; project module tests always build.

Files are found automatically. A new file is picked up on the next build without touching the CMake file.

### `engine_program`

```cmake
engine_program(Launcher
    DEPS                  Engine Projects Authoring ProjectBuild toml++
    SMOKE_TEST_ARGUMENTS  -ExitAfterFrames=10 -NoSettings
)
```

Creates an executable from every file under `Private/`. With `SMOKE_TEST_ARGUMENTS`, a test runs the program with those arguments and SDL's invisible "dummy" video driver. The [Launcher](ProjectsAndLauncher.md#the-launcher) and the Insights viewer ([Engine Module](EngineModule.md#the-developer-overlay)) are built this way.

### `engine_project`

```cmake
engine_project(Sandbox
    MODULES  Sandbox
    ENGINE   ...
)
```

Used once, in a game's `CMakeLists.txt` ([what a new project gets](../Guides/02-CreatingAProject.md#what-you-get)). Adds each module from `Source/<Module>`, generates `main()`, and builds the game executable named after the project ([how a game is built](Architecture.md#how-a-game-is-built)), and, in Debug and Development, the project's [editor](Editor.md) `<Project>Editor` and its [command-line tool](CLI.md) `<Project>CLI` from the same modules. `ENGINE` lists extra engine modules to link even if no gameplay module depends on them. It also adds the smoke tests of the game, the editor and the tool.

## Dependency names

| Kind | Written as | Resolved to |
| --- | --- | --- |
| engine or project module | its name: `Core`, `Engine`, `Combat` | the module's library |
| third-party library | its registered name: `SDL3`, `ImGui`, `toml++`, `stb_truetype`, `doctest` | the target given to `engine_register_dependency` ([guide 8](../Guides/08-AddingAThirdPartyLibrary.md)) |

Names that match nothing are reported after the whole build has been read, with the module that asked for them. This avoids a confusing linker error.

## Build configurations

| Configuration | Optimization | Debug info | Checks ([`ENGINE_CHECK`](CoreUtilities.md#checks-bugs-in-the-code)) | Sanitizers |
| --- | --- | --- | --- | --- |
| **Debug** | none | full | on | AddressSanitizer, UndefinedBehaviorSanitizer |
| **Development** | `-O2` | yes | on | off |
| **Shipping** | `-O2` | no | compiled out | off |

Code can test the configuration with `ENGINE_BUILD_DEBUG`, `ENGINE_BUILD_DEVELOPMENT` and `ENGINE_BUILD_SHIPPING` (each `0` or `1`).

**Sanitizers** stop the program at the exact line of a memory error (use after free, out of bounds) or undefined behavior (signed overflow, bad shift), with a stack trace. Leaks are reported at exit; allocations by graphics drivers, which are unloaded before the check runs, are ignored.

## Flags every engine and project file gets

- C++26 with GCC's `-freflection` (the [reflection](Reflection.md) of `MPROPERTY` needs it).
- `-Wall -Wextra -Wshadow`. Shadowing a member with a parameter is a warning, which is why constructor parameters are named `InValue` ([naming](CodingStandard.md#naming)).
- Third-party libraries do not get these flags. The single-file libraries (ImGui, toml++, EnTT, stb, doctest) are included as system headers, so their warnings stay out of your output; SDL3 and Box2D are not yet, and build clean today.
- No C++ modules or `import std`.

## `Build.sh`

```text
Engine/Build.sh [Debug|Development|Shipping] [--project <path>] [--target <name>] [--test] [--run] [--clean]
```

| Option | Effect |
| --- | --- |
| *(none)* | Development build of the engine: libraries, Launcher, engine tests |
| `Debug` / `Development` / `Shipping` | the configuration (default Development) |
| `--project <path>` | build a game project instead: a `.project` file or its folder |
| `--target <name>` | build only that target, such as the game `MoonMiner` without its editor; the editor's Build & Run uses it, so a running editor is never rebuilt under itself. `Build.sh` only: `Build.bat` does not take it yet |
| `--test` | run the tests after building ([guide 6](../Guides/06-WritingTests.md#step-4-run-tests)) |
| `--run` | start the Launcher, or the game with `--project` |
| `--clean` | delete that configuration's build files and programs first |

The first build of a folder configures CMake (`<folder>/Intermediate/<Configuration>`); later builds only run Ninja, which re-runs CMake by itself when a CMake file changes.

`Build.bat` is the Windows equivalent (`--project`, `--test`), not yet tested.

## Presets and IDEs

`Engine/CMakePresets.json` and each project's `CMakePresets.json` define the same three configurations, building into the same `Intermediate/<Configuration>` folders as `Build.sh`. IDEs and the script therefore share build folders.

A project's presets set `ENGINE_DIR`, the engine's location. `Build.sh` passes its own location when it sets up a build folder; a folder an IDE set up first keeps the IDE's, until `--clean`. [Guide 1](../Guides/01-GettingStarted.md#step-5-work-in-an-ide) sets up an IDE.

## Output folders

| Folder | Content |
| --- | --- |
| `<root>/Intermediate/<Configuration>/` | CMake and Ninja files, object files, downloaded libraries |
| `<root>/Binaries/<Configuration>/` | executables: Launcher, Insights (not in Shipping), `*Tests`, the game, its editor and its CLI; and `ThirdPartyNotices.txt` |

`<root>` is the folder whose `CMakeLists.txt` was built: `Engine/` or the project folder.

After each program or game builds, the build copies `ThirdPartyNotices.txt` next to it. The file holds every license text in `Engine/ThirdParty/Licenses/`, plus the UI fonts' and icons' licenses, as those licenses require ([Licenses](Licenses.md#what-the-engine-ships)). The build writes it once per configure, from whatever texts that folder holds.

## Speed

- **ccache**, when installed, is used automatically. A clean rebuild then mostly copies cached results.
- **mold**, when installed, replaces the default linker automatically.
- Game builds compile only the engine targets the game uses (the engine is added with `EXCLUDE_FROM_ALL`).
