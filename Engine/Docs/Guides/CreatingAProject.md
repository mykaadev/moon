# Creating a Project

A project is a folder with your game: its code, its content, and a `.project` file that names it. Projects live outside the `Engine` folder, anywhere you like.

## From the Launcher

1. Open the Launcher: `Engine/Build.sh --run`.
2. Under **New Project**:
   - **Template**: `Blank` is an empty game that opens a window.
   - **Name**: letters, digits and underscores, starting with a letter, up to 32 characters. The name becomes the folder, the C++ class prefix and the executable, so `My Game` and `2Fast` are refused. The Launcher explains why as you type.
   - **Folder**: where the project folder is created. **Browse...** opens a folder picker.
3. Press **Create Project**. The new project appears at the top of the list.
4. Select it and press **Open**. The Launcher builds it and starts the game.

## From the terminal

The Launcher can create a project without opening a window:

```sh
Engine/Binaries/Development/Launcher -NewProject=MyGame -Location=~/Games
Engine/Build.sh --project ~/Games/MyGame --run
```

`-Template=Blank` picks the template (Blank is the default).

## What you get

```text
MyGame/
  MyGame.project              name, id, version, description
  CMakeLists.txt              declares the project and its modules
  CMakePresets.json           Debug / Development / Shipping, for IDEs
  .clangd                     code analysis settings for clangd
  .gitignore                  ignores Intermediate/, Binaries/, Saved/
  Content/                    textures, sounds, scenes
  Source/
    MyGame/                   the gameplay module
      CMakeLists.txt          one engine_module(...) call
      Private/
        MyGameGame.cpp        MMyGameGame: your game class
```

The game class starts like this:

```cpp
class MMyGameGame final : public MGame
{
public:
    void OnStart(MApplication& Application) override { ... }
    void OnUpdate(MApplication& Application, float DeltaTime) override { ... }
};

IMPLEMENT_GAME(MMyGameGame)
```

`IMPLEMENT_GAME` tells the engine which class is the game. Continue with [Writing Game Code](WritingGameCode.md).

## Building and running

| Command | Does |
| --- | --- |
| `Engine/Build.sh --project ~/Games/MyGame` | Development build |
| `Engine/Build.sh Debug --project ~/Games/MyGame --run` | Debug build, then run |
| `Engine/Build.sh --project ~/Games/MyGame --test` | build, then run the project's tests |
| `Engine/Build.sh --project ~/Games/MyGame --clean` | delete the configuration's build output first |

The game ends up at `MyGame/Binaries/<Configuration>/MyGame`.

## Moving or renaming a project

- **Moving the folder** works as long as the engine stays where it was. The Launcher remembers the old path; use **Open Other...** to pick the `.project` file at its new place.
- **Renaming** means renaming the folder, the `.project` file, the `Name` inside it, the module folder under `Source/`, and the names in both `CMakeLists.txt` files. Creating a new project and moving the code over is usually simpler.
- **Moving the engine**: each project's `CMakePresets.json` stores the engine folder in `ENGINE_DIR`. Update it, or always build through `Engine/Build.sh`, which passes its own location.
