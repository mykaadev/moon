# Saving

<!-- route {"id": "save", "family": "editor"} -->

*From Ctrl S to the files on disk.*

The editor writes one file for each entity, and only for the entities that changed.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorShell](03-Modules.md#runeditorshell)

<!-- stop {"id": "run-ed"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [UpdateFrame](07-TheEditor.md#updateframe)

<!-- stop {"id": "update"} -->

## [MEditor::OnUpdate](07-TheEditor.md#meditoronupdate)

<!-- stop {"id": "ed-update"} -->

## Shortcuts

<!-- stop {"id": "shortcuts", "file": "Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorCommands.cpp", "from": "void MEditor::RunShortcuts()", "to": null, "mark": ["FindPressedCommand", "file.saveAll", "RunCommand(Command->Id)"], "checked": "c7cb2f8e4956"} -->

In each frame, the editor looks for the command whose shortcut you pressed, unless a panel holds those keys for itself. Save opens a dialog if the scene does not have a name.

[`Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/Editor/Objects/MEditorCommands.cpp)

## What is not saved yet

<!-- stop {"id": "save-unsaved", "file": "Engine/Source/Editor/Authoring/Private/Authoring/SceneEditing/Objects/MSceneDocument.cpp", "from": "int32 MSceneDocument::GetUnsavedCount()", "to": null, "mark": ["FindTouched()", "*Before == LSceneLibrary::WriteObject", "UnsavedIds.Add(Id)"], "checked": "c1014358ee0f"} -->

The undo history knows which entities changed since the last count. Only these become text, and the editor compares that text with the last save. An entity that you changed and then changed back counts as saved. A change to a prefab can touch every instance, so then the editor compares them all.

[`Engine/Source/Editor/Authoring/Private/Authoring/SceneEditing/Objects/MSceneDocument.cpp`](../../Source/Editor/Authoring/Private/Authoring/SceneEditing/Objects/MSceneDocument.cpp)

## Writing only what changed

<!-- stop {"id": "write-changes", "file": "Engine/Source/Editor/Authoring/Private/Authoring/SceneEditing/Objects/MSceneDocument.cpp", "from": "TResult<int32> MSceneDocument::WriteChanges()", "to": null, "mark": ["GetUnsavedCount()", "UnsavedIds.Contains", "LSceneLibrary::WriteObject(", "WriteTextFile", "DeleteFile"], "checked": "5d9002e51b2b"} -->

The editor writes only the entities that differ from their files, and deletes the files of the entities that you deleted. So your version control shows only your changes. Each file is replaced at once, so a save that fails halfway leaves only whole files.

[`Engine/Source/Editor/Authoring/Private/Authoring/SceneEditing/Objects/MSceneDocument.cpp`](../../Source/Editor/Authoring/Private/Authoring/SceneEditing/Objects/MSceneDocument.cpp)

## An entity as text

<!-- stop {"id": "write-object", "file": "Engine/Source/Engine/World/Private/World/Scenes/Libraries/LSceneLibrary.cpp", "from": "FString LSceneLibrary::WriteObject(", "to": null, "mark": ["WriteEntity", "WriteOverrides"], "checked": "f88420dadc43"} -->

An entity becomes text with all its components. A copy of a prefab saves only the id of the prefab and what is different from it.

[`Engine/Source/Engine/World/Private/World/Scenes/Libraries/LSceneLibrary.cpp`](../../Source/Engine/World/Private/World/Scenes/Libraries/LSceneLibrary.cpp)

## Properties as text

<!-- stop {"id": "write-props", "file": "Engine/Source/Engine/Core/Private/Core/Reflection/Libraries/LPropertyTextLibrary.cpp", "from": "void LPropertyTextLibrary::WriteProperties(", "to": 16, "mark": ["Struct.Properties", "Property.bTransient", "IsEqual("], "checked": "884035afb1d8"} -->

The file holds only the values that are different from the default. This keeps the files short and easy to read.

[`Engine/Source/Engine/Core/Private/Core/Reflection/Libraries/LPropertyTextLibrary.cpp`](../../Source/Engine/Core/Private/Core/Reflection/Libraries/LPropertyTextLibrary.cpp)

## A copy before a crash

<!-- stop {"id": "autosave", "file": "Engine/Source/Programs/Editor/Private/Editor/Autosave/Libraries/LAutosavesLibrary.cpp", "from": "int32 LAutosavesLibrary::Copy(", "to": null, "mark": ["WriteBackup()", "LPropertyTextLibrary::WriteDocument", "Jobs.Start("], "checked": "298ef1ec5b72"} -->

Unsaved work also goes to one file of its own, every 2 minutes (you can change this in the settings) and before each Play. After a crash, the editor offers it back. Your scenes do not change until you save. Another thread writes the file, so the editor does not stop for the disk.

[`Engine/Source/Programs/Editor/Private/Editor/Autosave/Libraries/LAutosavesLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/Autosave/Libraries/LAutosavesLibrary.cpp)

## Settings that each scene saves

<!-- stop {"id": "save-own", "file": "Engine/Source/Features/Physics3D/Public/Physics3D/Types/FPhysics3DSettings.h", "from": "struct MSTRUCT(DisplayName(\"Physics 3D\")) FPhysics3DSettings", "to": null, "mark": ["FPhysics3DSettings", "MPROPERTY("], "checked": "a27de3b10a67"} -->

Your own values need no code for saving: each MPROPERTY of a component goes into the scene file. A value with `Transient` or `SaveGame` does not, and one without an MPROPERTY stays private to the code.

The speed limit of all bodies belongs to a scene and not to one entity, so 3D physics keeps it in a struct of settings. To add your own, write such a struct and call `RegisterSceneSettings` with it in the Register of your module. The Details panel shows the values when nothing is selected, and the scene file saves them. Your code reads them with `LSceneLibrary::GetSettings`. [Scenes and Prefabs](../Technical/ScenesAndPrefabs.md#add-settings-to-each-scene) shows each step.

[`Engine/Source/Features/Physics3D/Public/Physics3D/Types/FPhysics3DSettings.h`](../../Source/Features/Physics3D/Public/Physics3D/Types/FPhysics3DSettings.h)
