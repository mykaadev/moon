# 4. Building and Running

**Guide 4 of 13** · Previous: [3. Adding Content](03-AddingContent.md) · Next: [5. Using the Editor](05-UsingTheEditor.md)

You will build in each configuration, run programs from the terminal, and add a module.

You need: a project (guide 2).

## 1. Pick a configuration

| Configuration | For |
| --- | --- |
| Debug | finding bugs: slow, with sanitizers that catch memory errors |
| Development | daily work: optimized, with checks and the debug UI |
| Shipping | players: no debug UI, no checks, no editor |

```sh
Engine/Build.sh Debug --project Projects/MyGame
```

Leave the configuration out for Development.

## 2. Know the options

| Option | Does |
| --- | --- |
| `--project <folder>` | builds that project; without it, the engine and the Launcher |
| `--run` | runs the game afterwards, or the Launcher |
| `--test` | runs the tests afterwards |
| `--target <name>` | builds one program only, such as `MyGame` |
| `--clean` | deletes that configuration's build first |

On Windows, `Engine\Build.bat` takes the same options. A project or engine that moved to another folder is configured again on its own. [Inside a build](../Reference/BuildSystem.md#inside-a-build) shows what runs, and why touching one file relinks in under a second.

## 3. Find what it made

A project build makes, in `Binaries/<Configuration>/`:

| Program | Is |
| --- | --- |
| `MyGame` | the game |
| `MyGameEditor` | the editor, with your game's code |
| `MyGameCLI` | the editor's commands without a window |
| `MyGameTests` | your tests, when the module has a `Tests/` folder |

## 4. Run with options

Programs take options that start with `-`:

```sh
MyGameEditor -Play                                    # start playing at once
MyGame -ExitAfterFrames=600 -Screenshot=Shot.png      # run 600 frames, save the last
MyGame -Benchmark=30                                  # measure 30 seconds of play
MyGameEditor -Scene=Arena                             # open another scene, by name, path or id
```

`-ExitAfterFrames`, `-Screenshot`, `-Benchmark` and `-Offscreen` (no window on screen) work in every program and make automated runs; `-Screenshot` needs `-ExitAfterFrames` to know which frame to save. `-Play` belongs to the editor. `-Scene` works in the game, the editor and the CLI; a name that finds no scene is a warning, and the project's startup scene opens instead.

In the editor, **Ctrl F5** builds and runs the game in its own window, and **Ctrl Alt R** rebuilds the editor and restarts it with the same scene, tabs and selection. Save first.

## 5. Add a module

A module is a folder of code that builds into one library. Add `Source/MyGameUI/CMakeLists.txt`:

```cmake
engine_module(MyGameUI
    PUBLIC_DEPS   Application
)
```

Put headers other modules may include in `Public/`, and the rest, with at least one `.cpp` file, in `Private/`. That is all: the next build finds the folder and links the module into the game, the editor and the CLI.

When the module has components, behaviors or subsystems, register them in `Private/MMyGameUIModule.cpp`; the program calls it for you, after the modules it depends on:

```cpp
class MMyGameUIModule final : public MModule
{
public: // Functions
    void RegisterTypes(MComponentRegistry& Types) override { Types.Register<FMenuComponent>(); }
};

IMPLEMENT_MODULE(MMyGameUIModule)
```

`PUBLIC_DEPS` and `PRIVATE_DEPS` name modules (`Core`, `World`, `Application`, `Physics2D`) or libraries. [Startup code](../Reference/BuildSystem.md#startup-code) shows when each hook runs and why the build, not a static object, finds the module.

## 6. Add a library

Libraries are listed in `Engine/ThirdParty/ThirdParty.cmake`, each pinned by its SHA256, with their licenses in `Engine/ThirdParty/Licenses/`. Only permissive licenses are allowed; [Licenses](../Reference/Licenses.md) has the rules.

## Next

[5. Using the Editor](05-UsingTheEditor.md). [Build System](../Reference/BuildSystem.md) explains modules, dependencies and every option.
