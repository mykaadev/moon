# 2. Creating a Project

**Guide 2 of 11** · Previous: [1. Getting Started](01-GettingStarted.md) · Next: [3. Adding Content](03-AddingContent.md)

You will make a new game project, build it, and learn what each of its folders is for.

You need: the engine built (guide 1).

## 1. Create it in the Launcher

Press **New Project**.

![The New Project page](../Images/Guide-NewProject.png)

- **Template**: `Blank`, an empty game that opens a window and quits on Escape.
- **Name**: letters, digits and underscores, starting with a letter. It becomes the folder, the module, the program and the game class, so `My Game` is refused. The line under the field says why as you type.
- **Folder**: where the project folder goes. Projects can live anywhere.
- **Description**: one optional line.

**Will create** shows the files before you press **Create Project**. The new project appears at the top of the list.

## 2. Or create it in the terminal

```sh
Engine/Binaries/Development/Launcher -NewProject=MyGame -Location=$HOME/Games
```

`-Template=Blank` picks the template; Blank is the default.

## 3. Build and run it

Select it and press **Build & Run**, or:

```sh
Engine/Build.sh --project ~/Games/MyGame --run
```

A dark window opens. Press Escape to quit.

## 4. Know the folders

```text
MyGame/
  MyGame.project        the name, id, version and description
  CMakeLists.txt        the project; its modules are the folders of Source/
  CMakePresets.json     Debug, Development and Shipping, for IDEs
  Content/              pictures, sounds, fonts, scenes and prefabs
  Source/
    MyGame/             the gameplay module
      CMakeLists.txt
      Private/
        MMyGameModule.cpp  registers the module's components and behaviors
      Private/Game/
        MMyGameGame.h   the game class
        MMyGameGame.cpp
  Binaries/             the built programs (made by the build)
  Intermediate/         the build files (made by the build, safe to delete)
```

- `Source/MyGame` is a **module**: a folder of code that builds into one library. Each folder of `Source/` with a `CMakeLists.txt` is one, found by the build; [guide 4](04-BuildingAndRunning.md) adds more.
- `Content/` holds every asset of the game. [Guide 3](03-AddingContent.md) fills it.
- `Binaries/` and `Intermediate/` are not saved in git.

## 5. Read the game class

```cpp
// The game: opens a window and quits on Escape
class MMyGameGame final : public MGame
{
public: // Functions
    void OnStart(MApplication& Application) override;
    void OnUpdate(MApplication& Application, float DeltaTime) override;
};

IMPLEMENT_GAME(MMyGameGame)
```

`IMPLEMENT_GAME` tells the engine which class is the game. Most gameplay lives on entities as behaviors instead, as [guide 6](06-YourFirstBehavior.md) shows.

## Next

[3. Adding Content](03-AddingContent.md) brings in pictures and sounds. [Build System](../Reference/BuildSystem.md) has every option.
