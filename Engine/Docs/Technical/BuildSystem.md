# Build System

One script, `Engine/Build.sh`, builds the engine and your game. It finds new source files and new modules, so you almost never edit a build file.

## Build and run a project

Before you start, install GCC 16.2 or newer, CMake 3.30 or newer, and Ninja. The first build downloads libraries, so it needs a network connection.

1. Go to the folder that contains `Engine`.
2. Build a sample game and run it:

   ```sh
   Engine/Build.sh --project Projects/Sandbox --run
   ```

3. Build everything in the project, with its editor:

   ```sh
   Engine/Build.sh --project Projects/Sandbox
   ```

Without `--project`, the script builds the Launcher and the tests of the engine.

On Windows, use `Engine\Build.bat`. It takes the same options. When GCC 16.2+, CMake 3.30+ or Ninja is not on PATH, the first build downloads a pinned, portable WinLibs toolchain (about 270 MB) into `Engine\Intermediate\Toolchain`. It checks the archive's SHA256 and uses the toolchain for that run only. Nothing is installed. To upgrade the toolchain, change its name, URL and SHA256 at the end of `Build.bat`.

## Options

| Option | What it does |
| --- | --- |
| `Debug`, `Development` or `Shipping` | Selects the configuration. The default is `Development`. |
| `--project <path>` | Builds the project in this folder |
| `--run` | Builds the game and starts it. Without `--project`, this is the Launcher. |
| `--test` | Builds all, then runs the tests |
| `--target <name>` | Builds only this target, such as `SandboxEditor` |
| `--clean` | Deletes the old output first |
| `--help` | Shows the options |

For example, this builds and tests a project in `Debug`:

```sh
Engine/Build.sh Debug --project Projects/Sandbox --test
```

## Configurations

| Configuration | Use it to | Speed | Checks | Editor |
| --- | --- | --- | --- | --- |
| `Debug` | Find a crash or a memory error | Slow | All, with the sanitizers of the compiler | Yes |
| `Development` | Work each day | Fast | Yes | Yes |
| `Shipping` | Give the game to players | Fastest | No | No |

A `Shipping` build also has no console and no developer panels.

If some code must not be in the released game, put it between these lines:

```cpp
#if !ENGINE_BUILD_SHIPPING
    DrawDebugLines();
#endif
```

`ENGINE_BUILD_DEBUG` and `ENGINE_BUILD_DEVELOPMENT` work the same way.

## Where the output goes

The output of a project is in the folder of the project:

| Folder | Content |
| --- | --- |
| `Binaries/<Configuration>` | The programs |
| `Intermediate/<Configuration>` | Files of the build. You can delete them. |

For a project `Sandbox`, the build makes these programs:

| Target | Program | Use |
| --- | --- | --- |
| `SandboxGame` | `Sandbox` | The game |
| `SandboxEditor` | `SandboxEditor` | The [editor](Editor.md) |
| `SandboxCLI` | `SandboxCLI` | The [command-line tool](CommandLine.md) |
| `SandboxTests` | `SandboxTests` | The tests of the module `Sandbox`, if it has any |

The file `ThirdPartyNotices.txt` is next to the programs. It holds the licenses of the libraries. Always give it to players with the game.

## The files of a project

To make a project, click **New Project** in the Launcher. It contains these files:

| File | Use |
| --- | --- |
| `Sandbox.project` | The name of the game and its first scene |
| `CMakeLists.txt` | Connects the project to the engine |
| `CMakePresets.json` | The configurations, for a code editor that uses CMake |
| `.clangd` | Settings for a code editor that uses clangd |
| `Content/` | Scenes, prefabs, pictures, sounds |
| `Source/` | The [modules](Modules.md) of the game |
| `Config/` | The [settings](SettingsAndConsole.md) of the project, if it changes any |

The `CMakeLists.txt` of a project has one important line:

```cmake
engine_project(Sandbox)
```

It finds each module in `Source` and makes the programs. Each module has its own `CMakeLists.txt`:

```cmake
engine_module(Sandbox
    PUBLIC_DEPS
        Core
        World
        Application
)
```

[Modules](Modules.md) shows how to make one. The game links the modules of the project. The editor and the command-line program also link the modules that have `TYPE Editor`, and the editor modules of the engine.

## Common tasks

### Add a source file

Put the file in `Public` or `Private` of a module and build. The build finds it.

### Add a library

Use only a library with one of these licenses: MIT, BSD, zlib, ISC, Boost, Apache 2.0, or public domain. Other licenses can force you to publish your code.

1. In `Engine/ThirdParty/ThirdParty.cmake`, tell the build where to get the library and give it a short name.

   For a library that is one header:

   ```cmake
   engine_fetch_files(doctest
       BASE_URL https://raw.githubusercontent.com/doctest/doctest/v2.5.3
       FILES doctest/doctest.h cfd518a3ef90f67e1f3ba514df23fb3627437de1a2feeba78cf5062a40021421
   )
   add_library(ThirdPartyDoctest INTERFACE)
   target_include_directories(ThirdPartyDoctest SYSTEM INTERFACE "${doctest_FILES_DIR}")
   engine_register_dependency(doctest ThirdPartyDoctest)
   ```

   The long number is the SHA-256 hash of the file. Download the file and run `sha256sum` on it to get the hash. The build stops if a download does not agree with its hash.

   For a library that has its own CMake files, copy the lines of Box2D in the same file.

2. Put the text of its license in `Engine/ThirdParty/Licenses/<Library>-LICENSE.txt`. The build adds it to `ThirdPartyNotices.txt`.

3. Add the short name to the module that uses the library:

   ```cmake
   engine_module(Weather
       PRIVATE_DEPS doctest
   )
   ```

To change to a newer version, change the address and the hash, then build with `--clean`.

### Add a shader

Shaders are in `Engine/Source/Engine/Rendering/Shaders`, in the Slang language.

1. Add the file, for example `Snow.slang`.
2. Add its path to the list in `engine_shaders`, in the `CMakeLists.txt` of `Rendering`:

   ```cmake
   engine_shaders(Rendering
       "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Snow.slang"
   )
   ```

3. Build. In the code of `Rendering`, include `Shaders/Snow.spv.h`. The compiled shader is the array `SnowSpirv`.

When you change a shader while the game or the editor runs, the program compiles it again and shows the result. This does not work in `Shipping`.

## Common build problems

| Message or problem | What to do |
| --- | --- |
| `The engine needs GCC 16.2 or newer` | Install a newer GCC |
| `Could not download` | Make sure that the network works, then build again |
| `ENGINE_DIR is not set` | Build with `Engine/Build.sh --project`, not with CMake directly |
| `Expected exactly one .project file` | Give `--project` the folder of one project |
| `no .cpp files found under` | Add a `.cpp` file to `Private` of the module |
| `neither a module nor a registered third-party library` | Correct the name in the `CMakeLists.txt` of the module |
| `no module found` | Add a folder with a module to `Source` |
| You get errors that make no sense | Build with `--clean` |

## Source

| File | Responsibility |
| --- | --- |
| `Engine/Build.sh` | Starts CMake and the build |
| `Engine/CMake/EngineModule.cmake` | `engine_module`, `engine_project`, `engine_shaders` |
| `Engine/CMake/EngineProject.cmake` | Connects a project to the engine |
| `Engine/ThirdParty/ThirdParty.cmake` | The libraries |
