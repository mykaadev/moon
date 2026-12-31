# Architecture

`moon` is a C++ game engine for 2D and 3D games. This page shows its parts, what a project contains, and what the engine does in each frame. Read it first, and then go to the page about the part that you need.

## Layers

The engine is a set of modules. A module is a folder of code that does one job, such as sound or physics. Each module uses only modules of its own layer and of the layers below it:

```text
 Your project     gameplay code, scenes, assets, settings
 ----------------------------------------------------------------
 Programs         Game         Editor         CLI
 ----------------------------------------------------------------
 On top           GameUI: the menus and the HUD of a game
                  Flows: doors, talks and quests, step by step
 ----------------------------------------------------------------
 Application      the window, the frame loop, the console
 ----------------------------------------------------------------
 Features         Rendering    Input      Audio      Atmosphere
                  Physics2D    Physics3D  Gameplay   Blockout
                  Terrain      Water      MeshPartition
                  Animation    Conditions Cloth      ProceduralContent
                  Particles
 ----------------------------------------------------------------
 World            entities, components, behaviors, subsystems
 ----------------------------------------------------------------
 Base             Assets       Platform   UI         Projects
 ----------------------------------------------------------------
 Core             containers, strings, math, files, jobs
```

The editor and the CLI also use modules that are not in a game: `Authoring`, which changes scenes and assets, and the [editor modules](Modules.md#editor-modules). The editor and the Launcher use `ProjectBuild`, which builds projects. The CLI is the [command-line program](CommandLine.md) of a project.

You can add modules to your project. Each module registers its own components, behaviors, subsystems and commands, and no central list names it. See [Modules](Modules.md).

## A project

A project is a folder. The folder of a game named `MyGame` contains:

| File or folder | Contents |
| --- | --- |
| `MyGame.project` | The name of the project, the scene that opens first, and the file with the keys |
| `Content/` | Your scenes, models, pictures and sounds |
| `Source/` | Your C++ code, if you write any. Each folder in it is a module. See [Build System](BuildSystem.md) |
| `Config/` | The settings of the project |
| `Tests/` | The tests of the project |

The build and the programs add three folders: `Binaries` for the programs, `Intermediate` for temporary files, and `Saved` for files such as reports, copies of unsaved work and deleted assets. You can delete all three. Without `Saved`, you cannot bring back a deleted asset, or unsaved work after a crash.

A project without C++ code opens in the programs of the engine. With code, one build makes three programs, which all contain it:

| Program | Use |
| --- | --- |
| `MyGame` | Play the game |
| `MyGameEditor` | Make scenes and play the game in a panel. See [Editor](Editor.md) |
| `MyGameCLI` | Change scenes and assets from a terminal |

A Shipping build makes only the game.

## Where your code goes

| Code | Put it in |
| --- | --- |
| How one thing acts, such as a door | A behavior. See [World](World.md) |
| A system of one world, such as a score | A world subsystem. See [World](World.md) |
| Data that designers change | A component or a property. See [Properties](Reflection.md) |
| What the whole program does, such as the choice of the next scene | Your `MGame` class |

`MGame` is the main class of your game. It has functions such as `OnStart`, `OnUpdate` and `OnShutdown`. One line tells the engine which class to use:

```cpp
IMPLEMENT_GAME(MMyGame)
```

`MGame` is in `Application/Objects/MGame.h`. Code that uses `Application` includes `Application/Objects/MApplication.h`, and code that uses `GetWorld()` includes `World/Objects/MWorld.h`. The [components of every game](World.md#components-of-every-game), such as `CTransformComponent`, have a header each in `World/Components`.

A project without this line uses the ready-made class of the engine. Most of a game is in behaviors and subsystems, so this class usually stays small.

The engine uses the same rule for its own features. [Choose what to write](Modules.md#choose-what-to-write) has the full table.

## From main() to the first frame

You do not write `main()`. The build makes one for each program. The one of the game calls `RunGameProgram`:

1. Read the command line and find the `.project` file.
2. Read the [settings](SettingsAndConsole.md).
3. Create each module and let it register its types, settings and debug categories. A module registers after the modules that it uses.
4. Open the window, and start the renderer, the UI and the worker threads.
5. Make a list of the files in `Content/`.
6. Start the session subsystems, such as the input and the sound, and create the empty world.
7. Create your `MGame`.
8. Load the first scene and call `OnStart`.
9. Run frames until something calls `RequestExit`.

At the end, the engine calls `OnShutdown` and ends the world.

## One frame

```text
 1  Input          Read the keyboard, mouse and gamepad.
        |
 2  Fixed steps    Run 0 to 5 times, 60 times in each second of game time.
        |              MGame::OnFixedUpdate
        |              World: OnFixedUpdate of subsystems and behaviors, physics
        |
 3  Update         Run one time.
        |              MGame::OnUpdate
        |              World: OnUpdate of subsystems and behaviors
        |              Sound
        |
 4  Draw           Finish the loads, then draw the world and the UI.
        |
 5  Present        Give the picture to the display.
```

Fixed steps always advance the game by the same time, so physics acts the same at each frame rate. A slow frame runs more steps to catch up, and a fast frame can run none.

### Inside the world

A fixed step and an update use the same order:

| Order | Group | What runs |
| --- | --- | --- |
| 1 | | `OnSetup`, `OnEnable` and `OnStart` of new behaviors |
| 2 | `PrePhysics` | Your behaviors, unless you select a different group |
| 3 | `Physics` | Physics, in fixed steps only |
| 4 | `PostPhysics` | Code that reads the result of physics |
| 5 | `Late` | Code that runs last, such as a camera |
| 6 | | Destroy the entities that your code marked |

In each group, subsystems run before behaviors.

### When the game goes away

A minimized window shows nothing, so the game runs no frames then, and all sounds hold. A phone does the same with a game in the background, and it may end the game there without a word. So save in `OnAway`, the last function that is sure to run:

```cpp
void MMyGame::OnAway(MApplication& Application, bool bAway)
{
    if (bAway)
    {
        SaveProgress(Application);
        OpenPauseMenu();
    }
}
```

It runs again with `false` when the game is back. Subsystems have the same function: `SSubsystem::OnAway`.

By default, a game goes on while the player is in another window. To let it wait then too, turn on **Pause Without Focus** in **Edit > Settings > Window**.

To try it, type `away` in the command bar while the game plays. The game goes away for a second.

## Threads

| Thread | Work |
| --- | --- |
| Main thread | All gameplay code, the world, the UI, and the list of things to draw |
| Worker threads | Load assets, build terrain, run physics, and your own [jobs](Jobs.md) |
| GPU | Draws the previous frame while the main thread prepares the next one |

Use the world, its entities and the renderer only on the main thread. `LLogLibrary` works on all threads.

## Find a part

| To learn about | Read |
| --- | --- |
| Entities, behaviors and scenes | [World](World.md), [Scenes and Prefabs](ScenesAndPrefabs.md) |
| Files in `Content/` | [Assets](Assets.md) |
| What you see | [2D Rendering](Rendering.md), [Animation](Animation.md), [3D Rendering](Rendering3D.md), [Light and Exposure](Light.md), [Sky](Sky.md), [Clouds](Clouds.md), [Fog and haze](Fog.md), [Shadows](Shadows.md), [Smooth Edges](AntiAliasing.md) |
| Landscapes and buildings | [Terrain](Terrain.md), [Water](Water.md), [Splines](Splines.md), [Blockout](Blockout.md), [Procedural Content](ProceduralContent.md) |
| How the engine draws | [Inside the Renderer](Renderer.md), [Selene](Selene.md), [Mesh Partition](MeshPartition.md), [View Modes](Views.md) |
| Physics, sound and input | [2D Physics](Physics2D.md), [3D Physics](Physics3D.md), [Audio](Audio.md), [Input](Input.md) |
| Ready-made parts for 3D games | [Gameplay Parts](Gameplay.md) |
| Menus and tools | [Game UI](GameUI.md), [Tool Panels](ToolUI.md) |
| Assets of nodes and rules | [Graphs](Graphs.md), [Conditions](Conditions.md), [Actions](Actions.md) |
| Strings, arrays, math and files | [Core Types](CoreTypes.md) |
| Saves and settings | [Save Games](SaveGames.md), [Settings and Console](SettingsAndConsole.md) |
| Speed | [Profiling](Profiling.md), [Performance](Performance.md) |

## Source

| Folder | Contents |
| --- | --- |
| `Engine/Source/Engine` | What every program needs: the core, the window, assets, the world, input, sound and drawing |
| `Engine/Source/Features` | What a game chooses, such as physics, animation, terrain and flows |
| `Engine/Source/Editor` | The modules that only the editor and the CLI use |
| `Engine/Source/Programs` | The game, the editor, the CLI, Insights and the Launcher |
| `Engine/ThirdParty` | Code from other authors |
| `Engine/Source/Programs/MoonBuild` | The build tool, in C# |
| `Engine/Templates` | The files of a new project |
| `Projects` | The sample game `Playground`, and `Sandbox` with a scene for each feature |

A module has a `Public` folder with the headers that other modules can use, a `Private` folder and a `Tests` folder.

The class `MApplication`, in `Engine/Source/Engine/Application`, contains the start and the frame loop.
