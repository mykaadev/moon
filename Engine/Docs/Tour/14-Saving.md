# Saving

<!-- route {"id": "save", "family": "editor"} -->

*From Ctrl S to files on disk.*

Only the entities that changed are written, one file each.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorProgram](03-Modules.md#runeditorprogram)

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

<!-- stop {"id": "shortcuts", "file": "Engine/Source/Programs/Editor/Private/MEditorCommands.cpp", "from": "void MEditor::RunShortcuts()", "to": null, "mark": ["IsShortcutPressed", "file.saveAll", "RunCommand(Command.Id)"], "checked": "9fc36fd14f79"} -->

Each frame, the editor checks the shortcut of every command. Save has a case of its own, since an untitled scene needs a name first.

[`Engine/Source/Programs/Editor/Private/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/MEditorCommands.cpp)

## Writing only what changed

<!-- stop {"id": "write-changes", "file": "Engine/Source/Engine/Authoring/Private/SceneEditing/MSceneDocument.cpp", "from": "TResult<int32> MSceneDocument::WriteChanges()", "to": null, "mark": ["WriteObjects()", "*Before == Text", "WriteTextFile", "DeleteFile"], "checked": "09db2f2d2ea2"} -->

Writes each entity as text in memory, compares it with the last save, and touches only the files that differ. This keeps version control quiet.

[`Engine/Source/Engine/Authoring/Private/SceneEditing/MSceneDocument.cpp`](../../Source/Engine/Authoring/Private/SceneEditing/MSceneDocument.cpp)

## An entity as text

<!-- stop {"id": "write-object", "file": "Engine/Source/Engine/World/Private/Scenes/Library/FScene.cpp", "from": "FString FScene::WriteObject(", "to": null, "mark": ["WriteEntity", "WriteOverrides"], "checked": "e73b0e41ec8b"} -->

A plain entity is written whole. A prefab instance is written as the prefab's id and its changes.

[`Engine/Source/Engine/World/Private/Scenes/Library/FScene.cpp`](../../Source/Engine/World/Private/Scenes/Library/FScene.cpp)

## Properties as text

<!-- stop {"id": "write-props", "file": "Engine/Source/Engine/Core/Private/Reflection/Library/FPropertyText.cpp", "from": "void FPropertyText::WriteProperties(", "to": 16, "mark": ["Struct.Properties", "Property.bTransient", "IsEqual("], "checked": "4fe1ba053049"} -->

Writes each property that differs from its default, found through reflection. Transient properties are skipped.

[`Engine/Source/Engine/Core/Private/Reflection/Library/FPropertyText.cpp`](../../Source/Engine/Core/Private/Reflection/Library/FPropertyText.cpp)
