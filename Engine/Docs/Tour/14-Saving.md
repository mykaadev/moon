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

<!-- stop {"id": "shortcuts", "file": "Engine/Source/Programs/Editor/Private/MEditorCommands.cpp", "from": "void MEditor::RunShortcuts()", "to": null, "mark": ["FindPressedCommand", "file.saveAll", "RunCommand(Command->Id)"], "checked": "148e579feb82"} -->

In each frame, the editor looks for the command whose shortcut you pressed, unless a panel holds those keys for itself. Save opens a dialog if the scene does not have a name.

[`Engine/Source/Programs/Editor/Private/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/MEditorCommands.cpp)

## Writing only what changed

<!-- stop {"id": "write-changes", "file": "Engine/Source/Engine/Authoring/Private/SceneEditing/MSceneDocument.cpp", "from": "TResult<int32> MSceneDocument::WriteChanges()", "to": null, "mark": ["FScene::WriteObject(", "*Before == Text", "WriteTextFile", "DeleteFile"], "checked": "6b81518f2d46"} -->

The editor compares the text of each entity with the last save. It writes only the files that are different, so your version control shows only your changes.

[`Engine/Source/Engine/Authoring/Private/SceneEditing/MSceneDocument.cpp`](../../Source/Engine/Authoring/Private/SceneEditing/MSceneDocument.cpp)

## An entity as text

<!-- stop {"id": "write-object", "file": "Engine/Source/Engine/World/Private/Scenes/Library/FScene.cpp", "from": "FString FScene::WriteObject(", "to": null, "mark": ["WriteEntity", "WriteOverrides"], "checked": "0c3871cb875d"} -->

An entity becomes text with all its components. A copy of a prefab saves only the id of the prefab and what is different from it.

[`Engine/Source/Engine/World/Private/Scenes/Library/FScene.cpp`](../../Source/Engine/World/Private/Scenes/Library/FScene.cpp)

## Properties as text

<!-- stop {"id": "write-props", "file": "Engine/Source/Engine/Core/Private/Reflection/Library/FPropertyText.cpp", "from": "void FPropertyText::WriteProperties(", "to": 16, "mark": ["Struct.Properties", "Property.bTransient", "IsEqual("], "checked": "cdb9f258f033"} -->

The file holds only the values that are different from the default. This keeps the files short and easy to read.

[`Engine/Source/Engine/Core/Private/Reflection/Library/FPropertyText.cpp`](../../Source/Engine/Core/Private/Reflection/Library/FPropertyText.cpp)

## A copy before a crash

<!-- stop {"id": "autosave", "file": "Engine/Source/Programs/Editor/Private/Autosave/Library/FAutosaves.cpp", "from": "int32 FAutosaves::Copy(", "to": null, "mark": ["WriteBackup()", "FPropertyText::WriteDocument", "Jobs.Start("], "checked": "7a8418e38087"} -->

Unsaved work also goes to one file of its own, every 2 minutes (you can change this in the settings) and before each Play. After a crash, the editor offers it back. Your scenes do not change until you save. Another thread writes the file, so the editor does not stop for the disk.

[`Engine/Source/Programs/Editor/Private/Autosave/Library/FAutosaves.cpp`](../../Source/Programs/Editor/Private/Autosave/Library/FAutosaves.cpp)
