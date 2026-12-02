# 2. Creating a Project

**Guide 2 of 18** · Previous: [1. Getting Started](01-GettingStarted.md) · Next: [3. Writing Game Code](03-WritingGameCode.md) · [All guides](../README.md#guides)

A project is a folder with your game: its code, its content, and a [`.project` file](../Reference/ProjectsAndLauncher.md#the-project-file) that names it. Projects live outside the `Engine` folder, anywhere you like.

You need: the engine built, as in [guide 1](01-GettingStarted.md).

## From the Launcher

1. Open the Launcher: `Engine/Build.sh --run`.
2. Press **New Project**, at the top right or in the sidebar:
   - **Template**: `Blank` is an empty game that opens a window. [Templates](../Reference/ProjectsAndLauncher.md#templates) explains how they work.
   - **Name**: letters, digits and underscores, starting with a letter, up to 32 characters. The name becomes the folder, the C++ class prefix and the executable, so `My Game` and `2Fast` are refused, and so is the name of a project you already have. The Launcher explains why as you type, under the field. The full [name rules](../Reference/ProjectsAndLauncher.md#name-rules) are in the reference.
   - **Folder**: where the project folder is created. **Browse…** opens a folder picker.
   - **Description**: optional; it goes into the `.project` file.
3. Press **Create Project**. The new project appears at the top of the list, and Output says where it was created.
4. Select it and press **Build & Run**. The Launcher builds it and starts the game.

## From the terminal

The Launcher can create a project without opening a window:

```sh
Engine/Binaries/Development/Launcher -NewProject=MyGame -Location=$HOME/Games
Engine/Build.sh --project ~/Games/MyGame --run
```

`-Template=Blank` picks the template (Blank is the default). All options are in the [Launcher command line reference](../Reference/ProjectsAndLauncher.md#command-line).

## What you get

```text
MyGame/
  MyGame.project              name, id, version, description
  CMakeLists.txt              declares the project and its modules
  CMakePresets.json           Debug / Development / Shipping, for IDEs
  .clangd                     code analysis settings for clangd
  .gitignore                  ignores Intermediate/, Binaries/, Saved/
  Content/                    images, fonts and data files
  Source/
    MyGame/                   the gameplay module
      CMakeLists.txt          one engine_module(...) call
      Private/
        Game/
          MMyGameGame.h       MMyGameGame: your game class
          MMyGameGame.cpp     its code
```

- `Source/MyGame` is a [module](../Reference/Architecture.md#modules): a folder of code that builds into one library. Its `CMakeLists.txt` is one [`engine_module`](../Reference/BuildSystem.md#engine_module) call. [Guide 7](07-AddingAModule.md) adds more modules.
- Code is grouped in areas, such as `Game/`, as the [module layout](../Reference/CodingStandard.md#module-layout) describes; as the game grows, each system gets an area of its own.
- `Content/` holds your game's assets. [Guide 4](04-AddingContent.md) adds some.

The game class starts like this:

```cpp
class MMyGameGame final : public MGame
{
public: // Functions
    //~ Begin MApplicationClient
    void OnStart(MApplication& Application) override { ... }
    void OnUpdate(MApplication& Application, float DeltaTime) override { ... }
    //~ End MApplicationClient
};

IMPLEMENT_GAME(MMyGameGame)
```

`IMPLEMENT_GAME` tells the engine which class is the game. [`MGame`](../Reference/EngineModule.md#mapplicationclient-and-mgame) lists the callbacks you can override; [guide 3](03-WritingGameCode.md) fills them in.

## Building and running

| Command | Does |
| --- | --- |
| `Engine/Build.sh --project ~/Games/MyGame` | Development build |
| `Engine/Build.sh Debug --project ~/Games/MyGame --run` | Debug build, then run |
| `Engine/Build.sh --project ~/Games/MyGame --test` | build, then run the project's tests ([guide 6](06-WritingTests.md)) |
| `Engine/Build.sh --project ~/Games/MyGame --clean` | delete the configuration's build output first |

The game ends up at `MyGame/Binaries/<Configuration>/MyGame`. When it starts, it reads `MyGame.project` two folders up; [how a game finds its project](../Reference/ProjectsAndLauncher.md#how-a-game-finds-its-project) explains why.

## Moving or renaming a project

- **Moving the folder** works as long as the engine stays where it was; build once with `--clean` afterwards, since the old build folder holds the old paths. The Launcher remembers the old path and shows *Folder not found*; select the project and press **Locate Folder…** to pick the `.project` file at its new place.
- **Renaming** means renaming the folder, the `.project` file, the `Name` inside it, the module folder under `Source/`, and the names in both `CMakeLists.txt` files. Creating a new project and moving the code over is usually simpler.
- **Moving the engine**: each project's `CMakePresets.json` stores the engine folder in `ENGINE_DIR`. Update it, or build through `Engine/Build.sh` with `--clean` once, which sets the build folder up again with the engine's new location.

## Next

[3. Writing Game Code](03-WritingGameCode.md): read input, move things, draw, log, and add a debug panel.
