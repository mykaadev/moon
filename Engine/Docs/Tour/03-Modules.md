# Modules

<!-- route {"id": "modules", "family": "start"} -->

*The parts of a program, and how they start.*

Each engine feature is a module, and so is your game. The build lists the modules, and the application starts them in order.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## RunEditorShell

<!-- stop {"id": "run-ed", "file": "Engine/Source/Programs/Editor/Private/Editor/EditorShell.cpp", "from": "int RunEditorShell(", "to": null, "mark": ["bDrawWorld = false", "bSetUpGame = false", "MApplication::Create", "MEditor Editor", "Run(Editor)"], "checked": "1a5ec707514f"} -->

The editor and the game run the same MApplication, with a different client. Here the editor tells the application not to draw the world, and not to load the first scene and the input actions. The editor does this itself. It also names its splash, which shows while it starts.

[`Engine/Source/Programs/Editor/Private/Editor/EditorShell.cpp`](../../Source/Programs/Editor/Private/Editor/EditorShell.cpp)

## [MApplication::Create](02-Startup.md#mapplicationcreate)

<!-- stop {"id": "create"} -->

## [StartModules](02-Startup.md#startmodules)

<!-- stop {"id": "modules-start"} -->

## [StartProject](02-Startup.md#startproject)

<!-- stop {"id": "project"} -->

## [The module list](01-FromSourceToProgram.md#the-module-list)

<!-- stop {"id": "linked"} -->

## [Generating the list](01-FromSourceToProgram.md#generating-the-list)

<!-- stop {"id": "lists"} -->

## IMPLEMENT_MODULE

<!-- stop {"id": "macro", "file": "Engine/Source/Engine/Core/Public/Core/Modules/Objects/MModule.h", "from": "#define IMPLEMENT_MODULE", "to": 2, "mark": ["MakeUnique<ModuleClass>"], "checked": "2a6f5413b386"} -->

Each module file ends with this line. It defines the function that the generated list calls to make the module.

[`Engine/Source/Engine/Core/Public/Core/Modules/Objects/MModule.h`](../../Source/Engine/Core/Public/Core/Modules/Objects/MModule.h)

## Registering

<!-- stop {"id": "mod-all", "file": "Engine/Source/Engine/Core/Private/Core/Modules/Objects/MModule.cpp", "from": "void MModule::RegisterAll(", "to": "LLogLibrary::Info", "mark": ["Register(Registries)", "ValidateAndFreeze()"], "checked": "ee28778f6883"} -->

Each module registers what it adds. First come the components and behaviors that the build found in its headers, then its own Register: subsystems, settings and debug categories. Then the registries check the entries and close, so every type is known before the first world starts.

[`Engine/Source/Engine/Core/Private/Core/Modules/Objects/MModule.cpp`](../../Source/Engine/Core/Private/Core/Modules/Objects/MModule.cpp)

## A game's module

<!-- stop {"id": "mod-game", "file": "Engine/Templates/Code/Source/__ProjectName__/Private/M__ProjectName__Module.cpp", "from": "class M{{ProjectName}}Module", "to": "IMPLEMENT_MODULE", "mark": ["Register(", "IMPLEMENT_MODULE"], "checked": "93934183757d"} -->

This is the module that a project gets with its first C++ code. Its components and behaviors register themselves, so Register is only for what takes settings, such as a subsystem.

[`Engine/Templates/Code/Source/__ProjectName__/Private/M__ProjectName__Module.cpp`](../../Templates/Code/Source/__ProjectName__/Private/M__ProjectName__Module.cpp)

## A module's types

<!-- stop {"id": "types-list", "file": "Engine/Source/Programs/MoonBuild/Generated.cs", "from": "foreach (string Each in ReflectionTables.GetHeaders(Unit))", "to": "Calls.Append(string.Concat(Lines));", "mark": ["HeaderReader.Get(Each)", "RegisterFoundSubsystem", "RegisterFoundBehavior", "RegisterFoundComponent"], "checked": "1a45b43000ae"} -->

Nobody lists a module's types by hand. The build reads the module's headers and writes one file that registers each subsystem, behavior and component they define. A subsystem is a class that derives from `SSubsystem` and says in its function `RegisterSubsystem` when it runs. A behavior is a class that derives from `BBehavior`, and a component is a struct named `C...Component` with at least one MPROPERTY. Then scenes can load them and the editor can show them.

[`Engine/Source/Programs/MoonBuild/Generated.cs`](../../Source/Programs/MoonBuild/Generated.cs)

## An engine module

<!-- stop {"id": "mod-physics", "file": "Engine/Source/Features/Physics3D/Private/MPhysics3DModule.cpp", "from": "class MPhysics3DModule", "to": "IMPLEMENT_MODULE", "mark": ["Register(", "RegisterSceneSettings<", "IMPLEMENT_MODULE"], "checked": "d1d18dba800f"} -->

An engine module has the same form as a game module. Register adds only the scene settings of 3D physics. Its components and its simulation register themselves.

[`Engine/Source/Features/Physics3D/Private/MPhysics3DModule.cpp`](../../Source/Features/Physics3D/Private/MPhysics3DModule.cpp)

## MEditor::OnStart

<!-- stop {"id": "ed-start", "file": "Engine/Source/Programs/Editor/Private/Editor/Objects/MEditor.cpp", "from": "void MEditor::OnStart(", "to": null, "mark": ["MakeDocument()", "GetRegistry<MCommandRegistry>()", "SetHistory", "CreateTools();", "RegisterCommands();", "OpenFirstScene();"], "checked": "21e1b4ae2c9b"} -->

The editor opens a document for the scene, takes the commands, makes its tools with their panels, turns on its default views, and opens the first scene.

[`Engine/Source/Programs/Editor/Private/Editor/Objects/MEditor.cpp`](../../Source/Programs/Editor/Private/Editor/Objects/MEditor.cpp)

## Module commands

<!-- stop {"id": "mod-commands", "file": "Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorCommands.cpp", "from": "void MEditor::RegisterCommands()", "to": null, "mark": ["RegisterEditCommands();", "RegisterConsoleCommands();"], "checked": "4fb847c69973"} -->

The editor adds its commands in groups, to the same list that the modules use. Its tools add their own commands when they are made. You can run each command from the command bar.

[`Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/Editor/Objects/MEditorCommands.cpp)

## Your own module

<!-- stop {"id": "modules-own", "file": "Projects/Playground/Source/Playground/Private/MPlaygroundModule.cpp", "from": "class MPlaygroundModule", "to": "IMPLEMENT_MODULE", "mark": ["RegisterStruct<", "IMPLEMENT_MODULE"], "checked": "93e36255d166"} -->

This is the module of the Playground game. It registers only the settings of the game. The build finds its behaviors, and the subsystem that counts the coins.

To add a module of your own, such as `Weather`, make the folder `Source/Weather` with the rule `Weather.cs` and the file `Private/MWeatherModule.cpp`. The file has a class like this one, with IMPLEMENT_MODULE at the end. Then add `"Weather"` to the Dependencies of the module that uses it, and build. Register everything here, because the registries close when the last module is done. [Modules](../Technical/Modules.md#make-a-module) shows each step.

[`Projects/Playground/Source/Playground/Private/MPlaygroundModule.cpp`](../../../Projects/Playground/Source/Playground/Private/MPlaygroundModule.cpp)
