# Modules

<!-- route {"id": "modules", "family": "start"} -->

*The parts of a program, and how they start.*

Each engine feature is a module, and so is your game. The build lists the modules, and the application starts them in order.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## RunEditorProgram

<!-- stop {"id": "run-ed", "file": "Engine/Source/Programs/Editor/Private/EditorProgram.cpp", "from": "int RunEditorProgram(", "to": null, "mark": ["bDrawWorld = false", "bLoadStartupScene = false", "MApplication::Create", "MEditor Editor", "Run(Editor)"], "checked": "d1fe5cdc5a5c"} -->

The editor and the game run the same MApplication, with a different client. Here the editor tells the application not to draw the world and not to load the first scene. The editor does both itself.

[`Engine/Source/Programs/Editor/Private/EditorProgram.cpp`](../../Source/Programs/Editor/Private/EditorProgram.cpp)

## [MApplication::Create](02-Startup.md#mapplicationcreate)

<!-- stop {"id": "create"} -->

## [StartProject](02-Startup.md#startproject)

<!-- stop {"id": "project"} -->

## [StartModules](02-Startup.md#startmodules)

<!-- stop {"id": "modules-start"} -->

## [The module list](01-FromSourceToProgram.md#the-module-list)

<!-- stop {"id": "linked"} -->

## [Generating the list](01-FromSourceToProgram.md#generating-the-list)

<!-- stop {"id": "lists"} -->

## IMPLEMENT_MODULE

<!-- stop {"id": "macro", "file": "Engine/Source/Engine/Core/Public/Modules/MModule.h", "from": "#define IMPLEMENT_MODULE", "to": 2, "mark": ["MakeUnique<ModuleClass>"], "checked": "2a6f5413b386"} -->

Each module file ends with this line. It defines the function that the generated list calls to make the module.

[`Engine/Source/Engine/Core/Public/Modules/MModule.h`](../../Source/Engine/Core/Public/Modules/MModule.h)

## Registering, then starting

<!-- stop {"id": "mod-all", "file": "Engine/Source/Engine/Core/Private/Modules/MModule.cpp", "from": "void MModule::RegisterAll(", "to": "FLog::Info", "mark": ["Register(Registries)", "ValidateAndFreeze()", "Startup(Context)"], "checked": "3511b16098df"} -->

Each module registers what it adds, its types too, and then the registries check the entries and close. Modules start only after all types are known, so a module can use the types of another one.

[`Engine/Source/Engine/Core/Private/Modules/MModule.cpp`](../../Source/Engine/Core/Private/Modules/MModule.cpp)

## A game's module

<!-- stop {"id": "mod-game", "file": "Engine/Templates/Blank/Source/__ProjectName__/Private/M__ProjectName__Module.cpp", "from": "class M{{ProjectName}}Module", "to": "IMPLEMENT_MODULE", "mark": ["Register(", "IMPLEMENT_MODULE"], "checked": "83a014f849d6"} -->

This is the module of a new project. Register your components and behaviors here, and the editor can show and save them.

[`Engine/Templates/Blank/Source/__ProjectName__/Private/M__ProjectName__Module.cpp`](../../Templates/Blank/Source/__ProjectName__/Private/M__ProjectName__Module.cpp)

## A module's types

<!-- stop {"id": "types-list", "file": "Engine/Source/Engine/Physics3D/Private/Physics3D/MPhysics3D.cpp", "from": "void MPhysics3D::RegisterComponents(", "to": null, "mark": ["Types.Register<"], "checked": "fafc901f09e4"} -->

These lines add the components of 3D physics. After that, scenes can load them and the editor can show them.

[`Engine/Source/Engine/Physics3D/Private/Physics3D/MPhysics3D.cpp`](../../Source/Engine/Physics3D/Private/Physics3D/MPhysics3D.cpp)

## An engine module

<!-- stop {"id": "mod-physics", "file": "Engine/Source/Engine/Physics3D/Private/MPhysics3DModule.cpp", "from": "class MPhysics3DModule", "to": "IMPLEMENT_MODULE", "mark": ["Register(", "Startup(", "IMPLEMENT_MODULE"], "checked": "27a3feffc58e"} -->

An engine module has the same form as a game module. Register adds the components of 3D physics and its simulation, and Startup adds its debug categories.

[`Engine/Source/Engine/Physics3D/Private/MPhysics3DModule.cpp`](../../Source/Engine/Physics3D/Private/MPhysics3DModule.cpp)

## MEditor::OnStart

<!-- stop {"id": "ed-start", "file": "Engine/Source/Programs/Editor/Private/MEditor.cpp", "from": "void MEditor::OnStart(", "to": null, "mark": ["MakeDocument()", "Get<MCommands>()", "SetHistory", "CreatePanels();", "RegisterCommands();", "OpenFirstScene();"], "checked": "52390e1ca607"} -->

The editor opens a document for the scene, takes the commands, makes its panels, and opens the first scene.

[`Engine/Source/Programs/Editor/Private/MEditor.cpp`](../../Source/Programs/Editor/Private/MEditor.cpp)

## Module commands

<!-- stop {"id": "mod-commands", "file": "Engine/Source/Programs/Editor/Private/MEditorCommands.cpp", "from": "void MEditor::RegisterCommands()", "to": null, "mark": ["RegisterEditCommands();", "FEditorScripts::Register"], "checked": "b455f8f295e5"} -->

The editor adds its commands in groups, to the same list that the modules use. You can run each command from the command palette.

[`Engine/Source/Programs/Editor/Private/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/MEditorCommands.cpp)
