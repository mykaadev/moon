# Modules

The code of `moon` consists of modules, such as `Audio` or `Physics3D`. The code of your game is a module too. A module can add components, commands and settings to the engine, and the engine finds it without a list that you must edit.

## What a module looks like

A module is a folder:

```text
Source/Weather/
    Weather.cs              The name of the module and the modules that it uses
    Public/                 Headers that other modules can include
    Private/                All other code
        MWeatherModule.cpp  Adds the module to the engine
    Config/Layouts/         Preset window layouts, if the module has any
    Content/                Assets that come with the module, if it has any
    Resources/Icons/        Pictures for its buttons and panels, if it has any
    Tests/                  Tests, if the module has any
    Weather.natvis          How debuggers show its types, if it has any that need it
```

### Folders

The path of a header says whose it is, what kind it is, and which one it is: `Module/Kind/File`. A large module can have a folder for each feature before the kind: `Core/Math/Types/FVector.h`. The [name](CoreTypes.md#names) of a type decides its folder:

| Name | Folder |
| --- | --- |
| `C...Component` | `Components/` |
| `B...Behavior` | `Behaviors/` |
| `S...Subsystem` | `Subsystems/` |
| `A...Asset` | `Assets/` |
| `L...Library` | `Libraries/` |
| `W...Widget` | `Widgets/` |
| `M...Tool`, `M...Mode`, `M...Registry` | `Tools/`, `Modes/`, `Registries/` |
| Other `M...` | `Objects/` |
| `I...` | `Interfaces/` |
| `F...`, `E...`, `T...` and concepts | `Types/` |

So `Weather` keeps its component in `Public/Weather/Components/CRainComponent.h`, and code includes it as `Weather/Components/CRainComponent.h`. An include always starts with the name of the module, also inside the module.

## Make a module

To give a project its first module, select **Development > Add C++ Code and Restart** in the editor. A second one is useful when a part of your game becomes large, or when you want to use it in another project.

1. In your project, make the folder `Source/Weather`.

2. Add the file `Weather.cs` with the modules that yours uses:

   ```csharp
   class Weather : Module
   {
       string[] Dependencies = ["Core", "World"];
   }
   ```

3. Add a component in `Public/Weather/Components/CRainComponent.h`:

   ```cpp
   #pragma once

   #include "Core/CoreMinimal.h"
   #include "Core/Reflection/Types/PropertyMarkers.h"

   struct CRainComponent final
   {
       MPROPERTY(EditAnywhere, Tooltip("How much rain falls"))
       float Amount = 1.0f;
   };
   ```

4. Add `Private/MWeatherModule.cpp`. The file must have the name of the module between `M` and `Module`. It registers what takes settings, such as subsystems; the build registers `CRainComponent` by itself:

   ```cpp
   #include "Core/Modules/Objects/MModule.h"
   #include "Core/Modules/Objects/MRegistries.h"

   class MWeatherModule final : public MModule
   {
   public:
       void Register(MRegistries& /*Registries*/) override
       {
       }
   };

   IMPLEMENT_MODULE(MWeatherModule)
   ```

5. To use `CRainComponent` in your game module, add `"Weather"` to the `Dependencies` of the game module.

6. Build the project. In the editor, **Add Component** in the **Details** panel shows the new component. To learn more about components, refer to [World](World.md) and [Properties](Reflection.md).

## Use another module

To include the headers of a module, add its name to the `Dependencies` in your `<Module>.cs`. If you forget one, the build stops and tells you which. Tests can include any module without a line.

When one of your `Public` headers includes the other module, the modules that use yours can include it too. The build sees this by itself.

Two modules must not use each other. If they do, move the code that both need into a third module.

## Give a module its own assets

A module can bring assets, such as models, prefabs and sounds. A project that links the module can use them. A project that does not link it does not see them.

1. Make the folder `Content` in the module, for example `Source/Weather/Content/Meshes`.
2. Put each `.asset` file in it. The easy way: add the asset to a project first, so that the editor makes the `.asset` file, then move it. Move a scene's or prefab's id folder too.
3. Build a project that links the module.

The **Content Browser** then shows a folder with the name of the module, below `Content`. Code and scenes use the assets by their id, like all others. To find one by its path, start with the name of the module: `Weather/Meshes/Cloud`.

A project cannot change the files of a module, because other projects use the same files. To change an asset, select it and click **Duplicate**. The copy goes to the same folder in the project, and it has its own id.

When you run from the editor, the files are read from the folder of the module. A `Shipping` build copies them to the folder `Modules` beside the game. [Zip Project](Editor.md#zip-your-project) gives that folder to the player too.

The module `Blockout` is an example: its `Content` folder has the shapes to build a first level with, and their materials. A module needs at least one `.cpp` file, so a module that has only assets has an empty module class.

## Choose what to write

Every feature of the engine and of a game has the same shape. Take the first row that fits:

| What you make | Write | Example |
| --- | --- | --- |
| Math, or code that reads a file and keeps nothing | A class of static functions, in `Libraries/` | `LBox3DLibrary` |
| Something that one entity does, with values that only it reads | A behavior | `BFreeCameraBehavior` |
| Data that several systems read, that makes other entities, or that shows while you edit | A component, and one world subsystem that uses it | Body 3D, with `SPhysics3DSubsystem` |
| A service of one world that belongs to no entity | A world subsystem | `SSoundPlayerSubsystem`, a score |
| A service of the whole program | A session subsystem | `SInputSubsystem`, `SAudioSubsystem` |
| Something that the whole program does, such as the choice of the next scene | `MGame` | |

These rules keep all of them alike:

- **Values**: each value that a person tunes is an `MPROPERTY` with a default and a unit. All other state is private, and is not saved.
- **Nothing hidden**: a behavior does not add a component that a person must see. If it needs one, it says so in a warning. It may add a component for events, such as `FBody3DEvents`, because scenes do not save those.
- **Use from code**: find a behavior with `FindBehavior`, and a subsystem with `FindSubsystem`. A function says what you want, such as `Jump`. An event is a `TBehaviorEvent`. Bind it in `OnSetup`.
- **When to look**: find parts of the same entity in `OnSetup`. Find other entities, and subsystems that the world makes only when it needs them, at the time that you use them.
- **When something is missing**: log one warning that names the entity and says what to do. Then do nothing.
- **When it runs**: movement runs in `OnFixedUpdate`. Input, and a camera that the player turns, run in `OnUpdate`.
- **Where it lives**: in the folder of its kind, with the same path in `Public` and `Private`. See [Folders](#folders).

## Add things to the engine

Your module class overrides one function, `Register`. In it, you add commands, panels, components, behaviors, subsystems, settings, debug categories and other types.

### Types

```cpp
#include "World/Registries/MComponentRegistry.h"

void Register(MRegistries& Registries) override
{
    MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
    Types.RegisterSceneSettings<FWeatherSettings>();   // Values that each scene has once
    Types.RegisterStruct<FWeatherGameSettings>();      // Values in a data file
}
```

Components and behaviors need no line. When it builds, the build finds each one that a header of the module defines, and registers it just before the module's `Register`:

1. A behavior: a class that derives from `BBehavior`, whose name starts with `B` and ends in `Behavior`. It is not abstract, and has a constructor without arguments.
2. A component: a struct whose name starts with `C` and ends in `Component`, and that has at least one `MPROPERTY` or an `MSTRUCT`.

A type that a person selects in a property, such as one more effect of an item, goes into a kind: a struct that derives from the kind's struct. The build registers it by itself. Refer to [Properties](Reflection.md#hold-a-value-of-any-type-of-a-kind).

The registries freeze after all `Register` calls. A type registered later stops the program.

### Commands

```cpp
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Modules/Objects/MRegistries.h"

void Register(MRegistries& Registries) override
{
    FCommandDesc Report("weather.report", "Report the Weather");
    Report.Category = "Weather";
    Report.Description = "Shows the weather.";
    Report.Run = [](const FCommandArguments&) -> TResult<FCommandResult>
    {
        return FCommandResult("It rains.");
    };
    Registries.GetRegistry<MCommandRegistry>().Register(MoveTemp(Report));
}
```

A command can also answer with a list. People see it as a table, and tools can search it and read it in parts:

```cpp
FCommandDesc List("weather.list", "List the Weather");
List.Category = "Weather";
List.Description = "Lists the weather of each city.";
List.bReadsOnly = true;
List.bAnswersList = true;
List.Run = [](const FCommandArguments&) -> TResult<FCommandResult>
{
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"City", "Weather"};
    Table.Rows = {{"Lisbon", "sun"}, {"Porto", "rain"}};
    return Result;
};
Registries.GetRegistry<MCommandRegistry>().Register(MoveTemp(List));
```

`bReadsOnly` tells tools that the command changes nothing. `bAnswersList` adds the inputs `--search`, `--first` and `--count`. See [Commands that answer with a list](CommandLine.md#commands-that-answer-with-a-list).

A command that needs more than one frame sets `Later`. The editor asks it once a frame, until it gives the result:

```cpp
Wait.Run = [](const FCommandArguments&) -> TResult<FCommandResult>
{
    FCommandResult Result;
    Result.Later = [Frames = 60]() mutable -> TOptional<TResult<FCommandResult>>
    {
        if (--Frames > 0)
        {
            return {};
        }
        return TResult<FCommandResult>(FCommandResult("The rain stopped."));
    };
    return Result;
};
```

A command file, the search bar and AI programs wait for it. Such a command cannot be undoable, and it does not work in the command-line tool.

The command is then in the console and in the editor. [Editor](Editor.md) shows how to give it a menu item and a shortcut.

### Panels

Add `"UI"` to the `Dependencies` of the module first.

```cpp
#include "Core/Modules/Objects/MRegistries.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Registries/MUIPanelRegistry.h"

static constexpr FName StatusPanelId("Weather.Status");

void Register(MRegistries& Registries) override
{
    FUIPanelDesc Status(StatusPanelId, "Weather");
    Status.Draw = []() { LUILibrary::Text("It rains."); };
    Registries.GetRegistry<MUIPanelRegistry>().Register(MoveTemp(Status));
}
```

[Tool Panels](ToolUI.md) shows what you can draw in a panel.

### Editor tools

A panel that needs the editor, such as its selection or its open scene, is part of an editor tool. Only an editor module (`EditorModule`) makes one. The editor is not there yet in `Register`, so the module registers a desc. The editor makes the tool from it when it starts:

```cpp
#include "EditorFramework/EditorRegistries/Registries/MEditorToolRegistry.h"
#include "Weather/WeatherPanel/Tools/MWeatherTool.h"

void Register(MRegistries& Registries) override
{
    FEditorToolDesc Panel;
    Panel.Id = MWeatherTool::ToolId;
    Panel.Create = [](IEditorContext& Editor) -> TUniquePtr<MEditorTool> { return MakeUnique<MWeatherTool>(Editor); };
    Registries.GetRegistry<MEditorToolRegistry>().Register(MoveTemp(Panel));
}
```

The tool calls `RegisterPanel` and `RegisterCommand` in its constructor. They go when the editor stops. [Editor](Editor.md) shows a whole tool.

A tool, such as `MProblemsTool`, owns the data of its panel and changes it in its own functions. Its widget, such as `WProblemsPanelWidget`, only draws, and calls the tool when you click.

### Settings

```cpp
// In a header, such as FWeatherSettings.h
#include "Core/CoreMinimal.h"

struct FWeatherSettings final
{
    static constexpr FStringView Prefix = "weather";
    static constexpr FStringView Section = "Weather";

    MPROPERTY(Setting, Tooltip("The speed of the wind"))
    float Wind = 5.0f;
};

// In the .cpp file of the module
#include "Core/Settings/Registries/MSettingRegistry.h"

void Register(MRegistries& Registries) override
{
    Registries.GetRegistry<MSettingRegistry>().Register<FWeatherSettings>();
}
```

The member is then the setting `weather.Wind`. A session subsystem reads the struct in its `Initialize`, with `Session.GetSubsystem<MSettingRegistry>().GetSettings<FWeatherSettings>()`, and again in `OnSettingsChanged`. A world subsystem gets no `OnSettingsChanged`: it keeps a pointer to the struct, which the settings keep up to date. A person can change it in the editor, in a file or in the console. Refer to [Settings and Console](SettingsAndConsole.md).

### Debug categories

```cpp
#include "World/Debug/Registries/MDebugCategoryRegistry.h"

void Register(MRegistries& Registries) override
{
    Registries.GetRegistry<MDebugCategoryRegistry>().Register(FDebugCategory("weather.rain", "Rain", "Weather"));
}
```

The last text is its group in the **Show** menu. A name that no other category uses makes a new group.

The category is then in the debug menus and in the `show` command. A name belongs to one module: a second category with the same name stops the program and names both modules. World registers the categories that the 2D and 3D physics share, such as `MDebugCategoryRegistry::Colliders`.

A view mode registers with `LRenderViewsLibrary::AddMode(Registries, ...)`, which adds it to `MRenderViewRegistry` and adds its category. A menu order above 0 puts it at the top of the **Show** menu, and any other mode is under **Other Modes**. A subsystem draws its debug shapes in its override of `AddDebugShapes`. Refer to [Rendering](Rendering.md) and [Add a view mode](Renderer.md#add-a-view-mode).

### Asset types

```cpp
// Weather/Private/Weather/Types/FWeatherAssetTypes.cpp
#include "Assets/Registries/MAssetTypeRegistry.h"

void FWeatherAssetTypes::Register(MAssetTypeRegistry& AssetTypes)
{
    FAssetTypeDesc Type;
    Type.Name = Cloud;
    Type.Extensions = {"cloud"};
    Type.Icon = EUIIcon::File;
    AssetTypes.Register(MoveTemp(Type));
}

// In the module's Register
FWeatherAssetTypes::Register(Registries.GetRegistry<MAssetTypeRegistry>());
```

The module keeps the name as a `static constexpr FName` in `F<Module>AssetTypes`, beside its `Register`, so code and `AssetType` markers use the constant. The import makes assets of the type from files with its extensions. The desc also gives the icon, the hue, the tag tone, the summary and the list order that the editor shows. A name or an extension belongs to one type, and a marker must name a registered type. The check is at the freeze. Refer to [Assets](Assets.md).

### Subsystems

A subsystem is code that the engine makes and runs for you. A world subsystem runs in each world. A session subsystem lives as long as the program. With a `Phase`, it runs in that phase of each frame, also when no world runs. To learn how to write one, refer to [World](World.md).

The class says itself how the engine runs it, in a static function named `RegisterSubsystem`. The build finds the class in the headers of your module, as it finds components, so the module class has no line for it.

```cpp
// Declared in the class as: static void RegisterSubsystem(class MComponentRegistry& Types);
void SStormSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::PrePhysics;
    Types.RegisterSubsystem<SStormSubsystem>(Type);
}

void SWeatherSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::AfterWorld;
    Types.RegisterSubsystem<SWeatherSubsystem>(Type);
}
```

When a subsystem needs another one to start first, it names that one with `Type.RunAfter<SOtherSubsystem>()`. Refer to [World](World.md).

A subsystem without that function is not registered. Your code then adds it to the worlds that need it, with `World.AddSubsystem`.

| Phase | When `OnFrame` runs |
| --- | --- |
| `BeginFrame` | Before the world, after the input events |
| `AfterWorld` | After the world steps |
| `BeforeRender` | Before the frame is drawn |

The subsystem finds the audio, the asset loader, the jobs and the other systems of the engine in its `Initialize`, with `Session.GetSubsystem<T>()`. The engine's own services, such as `SInputSubsystem`, `SAudioSubsystem`, `SRenderAssetsSubsystem` and `SPrefabLibrarySubsystem`, are session subsystems that register in the same way. A game finds them with `Application.GetSubsystem<T>()`.

## Engine modules

| Module | Responsibility | Uses |
| --- | --- | --- |
| `Core` | Basic types, files, the log, settings, commands, jobs | |
| `Assets` | Finds and loads assets | `Core` |
| `World` | Entities, components, scenes, prefabs | `Core`, `Assets` |
| `Platform` | The window, processes, file dialogs | `Core` |
| `UI` | Panels of the editor and of developer tools | `Core`, `Platform` |
| `Input` | Keyboard, mouse and gamepad | `World`, `Platform`, `UI` (for the Input Monitor only) |
| `Audio` | Sounds and music, and what walls and rooms do to them | `World` |
| `Conditions` | Things that are true or not while the game runs, which people pick from a list | `World` |
| `Flows` | Steps that run one after the other, such as those of a door or a quest | `World`, `Conditions`, and `Application` for the `flows` command |
| `Animation` | Plays the animations of characters | `World`, `Conditions`, `Rendering` |
| `Localization` | The texts of a game in the language of the player | `World`, `Platform` |
| `Physics2D` | 2D collision and movement | `World` |
| `Physics3D` | 3D collision and movement | `World` |
| `MeshPartition` | Cuts any mesh into clusters, and keeps large surfaces as pieces that build and simplify on their own | `World` |
| `Terrain` | Ground that you sculpt with brushes or shape from code | `World`, `Physics3D`, `MeshPartition`, `ProceduralContent` |
| `Water` | Lakes, rivers, oceans and waterfalls | `World`, `Rendering`, `MeshPartition` |
| `Atmosphere` | The sky and the light it gives, fog and wind | `World`, `Rendering` |
| `Cloth` | Flags, curtains and capes | `World`, `Rendering`, `Atmosphere`, `Physics3D` |
| `Particles` | Effects such as fire, smoke and sparks | `World`, `Rendering`, `Atmosphere` |
| `Gameplay` | Ready-made parts for 3D and 2D games, such as the character | `World`, `Input`, `Animation`, `Physics3D` |
| `ProceduralContent` | Noise, grids, scatter, tubes, placement and assembly for content that code makes from a seed | `World`, `Assets` |
| `Blockout` | Simple shapes to build a first level with, and meshes that you draw in Blockout mode | `World`, `MeshPartition`, `Physics3D` |
| `Tiles` | Tile sets, and the layers that show them and make them solid | `World`, `Rendering`, `Physics2D` |
| `Rendering` | Draws the world | `World`, `UI`, `Platform` |
| `GameUI` | The menus and the HUD of a game | `Input`, `Localization`, `Rendering`, `UI`, `Application` |
| `Application` | The main loop and `MGame` | All modules above but `MeshPartition`, `Terrain`, `Water`, `Atmosphere`, `Cloth`, `Particles`, `Gameplay`, `ProceduralContent`, `Blockout`, `Tiles`, `Conditions`, `Flows`, `Animation`, `Localization` and `GameUI` |
| `Authoring` | Changes scenes, imports assets, undo, finds the texts of a project | `Localization`, `World`, `Physics3D` |
| `Projects` | Reads and makes project files | `Assets` |
| `ProjectBuild` | Builds a project from the editor or the Launcher | `Platform`, `Projects` |
| `EditorFramework` | The base of the editor: panels, menus, the property grid, the editor registries | `Application`, `Authoring` |
| `TerrainEditor` | Terrain mode: its brushes and pieces, in the editor only | `EditorFramework`, `Terrain` |
| `WaterEditor` | The water in the pieces of Terrain mode, in the editor only | `TerrainEditor`, `Water` |
| `LocalizationEditor` | The Localization window, in the editor only | `EditorFramework`, `GameUI`, `Localization` |
| `McpEditor` | The AI Assistants window, which lets AI programs use the commands of the editor, in the editor only | `EditorFramework`, `Projects` |
| `AnimationEditor` | The window of animation sets, and Make Animations for sheets, in the editor only | `EditorFramework`, `Animation` |
| `FlowEditor` | The panel beside flows, and the commands about them, in the editor only | `EditorFramework`, `Flows` |
| `EffectEditor` | The window of effects, in the editor only | `EditorFramework`, `Particles` |
| `SplineEditor` | Draws splines in the viewport, in the editor only | `EditorFramework` |
| `BlockoutEditor` | Blockout mode, in the editor only | `EditorFramework`, `Blockout` |
| `TilesEditor` | Tiles mode and the tab of tile sets, in the editor only | `EditorFramework`, `Tiles` |

A game module usually uses `Application`. It also names each feature module it uses: `Physics2D`, `Physics3D`, `MeshPartition`, `Terrain`, `Water`, `Atmosphere`, `Cloth`, `Particles`, `Gameplay`, `ProceduralContent`, `Blockout`, `Tiles`, `Conditions`, `Flows`, `Animation`, `Localization` or `GameUI`. A program registers only the modules it links, so a game without `Terrain` has no terrain components, settings or debug categories. The editor links more modules for its own tools, such as the physics, the terrain, the water and the blockout.

## Editor modules

An editor module holds tools that only the editor and the command-line program use. It is in `Engine/Source/Editor/`, or in the `Source/` of a project, and it is an `EditorModule`:

```csharp
class WeatherEditor : EditorModule
{
    string[] Dependencies = ["EditorFramework", "Weather"];
}
```

The editor and the command-line program link all editor modules. A game links none. Only an editor module can use an editor module.

Put panels and commands that help developers while the game runs in `Private/Developer/` of a runtime module. Shipping builds do not compile these files.

`F<Module>Developer::Register(MRegistries&)` in that folder registers them, and the module class always calls it. In Shipping it is an empty inline function, so the module class has no `#if`.

A tool is an `M` session subsystem that `Register` adds. Its `Initialize` finds the services it needs and adds its panel through `Session.FindSubsystem<MUIPanelRegistry>()`, and its `Deinitialize` removes the panel. The program seeds the panels only when it shows the developer tools, so a tool session or the Launcher gets no panel:

```cpp
void LInputDeveloperLibrary::Register(MRegistries& Registries)
{
    FSubsystemType Monitor;
    Monitor.Scope = ESubsystemScope::Session;
    Monitor.Phase = EFramePhase::AfterWorld;
    Registries.GetRegistry<MComponentRegistry>().RegisterSubsystem<SInputMonitorToolSubsystem>(Monitor);
}
```

The tool holds its data and its panel. With a `Phase`, its `OnFrame` runs once per frame. Its panel draws the tool, and the tool's library does the work.

## How it works

1. The build finds each module in `Source` of the engine and of your project.
2. When a program starts, it makes one object of each module class. A module always comes after the modules that it uses.
3. The program calls `Register` on all modules. Then the registries freeze. This is before the window opens and before the assets are found.
4. The program finds the assets. It seeds the session with its own objects, such as the window, the renderer, the jobs and the settings. It seeds the panels only when it shows the developer tools.
5. The session starts: it makes its registered subsystems and initializes them in order. Then the program makes the world.

The command-line program of a project uses the same order. Refer to [Command Line](CommandLine.md).

## Debug

| Problem | Cause |
| --- | --- |
| **Add Component** in **Details** does not show your component | Its name does not end in `Component`, it has no `MPROPERTY`, it is not in a header, or the editor is not built again |
| The module class never runs | The file does not have the name `Private/M<Module>Module.cpp`, or `IMPLEMENT_MODULE` is missing |
| "Weather uses 'Wrld', which does not exist. Did you mean 'World'?" | The name in `Weather.cs` is incorrect |
| "Weather uses 'EditorFramework', which only editors have." | A runtime module uses an editor module. Move the code to an editor module, or make the class an `EditorModule`. |
| "Box belongs to the module Blockout. Duplicate it to change it." | The file comes with a module. Click **Duplicate** in the **Content Browser** and change the copy. |
| The program stops because two things have the same id | Two modules registered it. The message gives the names of the two. |

At the start, the log shows the line `Registered the modules:` with the modules in their order.

## Source

| Type | Responsibility |
| --- | --- |
| `MModule` | The base class of each module |
| `MRegistries` | Gives a module the lists of types, commands, panels, settings, debug categories and asset types |
| `TKeyedRegistry` | A list of descs found by one name, for a new registry |
| `MEditorToolRegistry` | The tools that editor modules add to the editor, made when the editor starts |

The code is in `Engine/Source/Engine/Core/Public/Modules`. `MEditorToolRegistry` is in `Engine/Source/Editor/EditorFramework`.
