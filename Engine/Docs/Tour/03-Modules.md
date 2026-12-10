# Modules

<!-- route {"id": "modules", "family": "start"} -->

*How the engine is put together.*

The engine is made of modules, and a game is one more. The build lists them, and the application starts them.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## RunEditorProgram

<!-- stop {"id": "run-ed", "file": "Engine/Source/Programs/Editor/Private/EditorProgram.cpp", "from": "int RunEditorProgram(", "to": null, "mark": ["bDrawWorld = false", "bLoadStartupScene = false", "MApplication::Create", "MEditor Editor", "Run(Editor)"], "checked": "d1fe5cdc5a5c"} -->

Describes the window and what to open, creates the application, and runs it with an MEditor.

The editor and the game run the same MApplication. They differ only in the client passed to Run, and in two switches: in the editor, the application neither draws the world nor loads the first scene, because the editor does both.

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

Ends every module file. It defines the function that the generated list calls to make the module. The module's name comes from the build.

[`Engine/Source/Engine/Core/Public/Modules/MModule.h`](../../Source/Engine/Core/Public/Modules/MModule.h)

## Registering, then starting

<!-- stop {"id": "mod-all", "file": "Engine/Source/Engine/Core/Private/Modules/MModule.cpp", "from": "void MModule::RegisterAll(", "to": "FLog::Info", "mark": ["Register(Registries)", "ValidateAndFreeze()", "RegisterTypes(Types)", "Startup(Context)"], "checked": "cdc814dc2e55"} -->

Separate loops. Every module first fills the registries through its one Register hook; the registries then check for duplicates and freeze. Types register next, and only then does any module start, so a module's Startup can rely on everything being known.

[`Engine/Source/Engine/Core/Private/Modules/MModule.cpp`](../../Source/Engine/Core/Private/Modules/MModule.cpp)

## A game's module

<!-- stop {"id": "mod-game", "file": "Engine/Templates/Blank/Source/__ProjectName__/Private/M__ProjectName__Module.cpp", "from": "class M{{ProjectName}}Module", "to": "IMPLEMENT_MODULE", "mark": ["RegisterTypes", "IMPLEMENT_MODULE"], "checked": "b1285bc6e053"} -->

The module that a new project begins with. It registers the game's types, so the editor can add, show and save them.

[`Engine/Templates/Blank/Source/__ProjectName__/Private/M__ProjectName__Module.cpp`](../../Templates/Blank/Source/__ProjectName__/Private/M__ProjectName__Module.cpp)

## A module's types

<!-- stop {"id": "types-list", "file": "Engine/Source/Engine/Physics3D/Private/Physics3D/MPhysics3D.cpp", "from": "void MPhysics3D::RegisterComponents(", "to": null, "mark": ["Types.Register<"], "checked": "fafc901f09e4"} -->

The components that 3D physics adds to the engine, one line each. Registering a type makes it available to scenes and to the editor.

[`Engine/Source/Engine/Physics3D/Private/Physics3D/MPhysics3D.cpp`](../../Source/Engine/Physics3D/Private/Physics3D/MPhysics3D.cpp)

## An engine module

<!-- stop {"id": "mod-physics", "file": "Engine/Source/Engine/Physics3D/Private/MPhysics3DModule.cpp", "from": "class MPhysics3DModule", "to": "IMPLEMENT_MODULE", "mark": ["RegisterTypes", "Startup(", "IMPLEMENT_MODULE"], "checked": "3c09451307bf"} -->

3D physics plugs in exactly as a game does: RegisterTypes adds its components, and Startup adds its subsystem. The world's own code never mentions physics.

[`Engine/Source/Engine/Physics3D/Private/MPhysics3DModule.cpp`](../../Source/Engine/Physics3D/Private/MPhysics3DModule.cpp)

## MEditor::OnStart

<!-- stop {"id": "ed-start", "file": "Engine/Source/Programs/Editor/Private/MEditor.cpp", "from": "void MEditor::OnStart(", "to": null, "mark": ["MakeDocument()", "Get<MCommands>()", "SetHistory", "CreatePanels();", "RegisterCommands();", "OpenFirstScene();"], "checked": "52390e1ca607"} -->

Assembles the editor: the scene document with its undo history, the commands the modules registered (given that history), the panels, and the first scene.

[`Engine/Source/Programs/Editor/Private/MEditor.cpp`](../../Source/Programs/Editor/Private/MEditor.cpp)

## Module commands

<!-- stop {"id": "mod-commands", "file": "Engine/Source/Programs/Editor/Private/MEditorCommands.cpp", "from": "void MEditor::RegisterCommands()", "to": null, "mark": ["RegisterEditCommands();", "FEditorScripts::Register"], "checked": "b455f8f295e5"} -->

The editor adds its own commands here. Modules added theirs earlier, in their Register hook, into the same registry. All of them appear in the command palette and can have shortcuts.

[`Engine/Source/Programs/Editor/Private/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/MEditorCommands.cpp)
