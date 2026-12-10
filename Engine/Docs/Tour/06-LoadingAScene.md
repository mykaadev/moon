# Loading a scene

<!-- route {"id": "scene", "family": "content"} -->

*From text files to a living world.*

A scene is a folder of text files, one for each entity.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Create](02-Startup.md#mapplicationcreate)

<!-- stop {"id": "create"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [StartRun](02-Startup.md#startrun)

<!-- stop {"id": "start-run"} -->

## [LoadScene](02-Startup.md#loadscene)

<!-- stop {"id": "load-scene"} -->

## Reading the files

<!-- stop {"id": "object-files", "file": "Engine/Source/Engine/World/Private/Scenes/Library/FScene.cpp", "from": "TResult<TArray<FString>> FScene::ReadObjectFiles(", "to": null, "mark": ["GetObjectsDirectory", "ReadTextFile"], "checked": "75d429e1d054"} -->

A scene keeps one text file for each entity, in a folder beside the .scene file. They are all read into memory first.

[`Engine/Source/Engine/World/Private/Scenes/Library/FScene.cpp`](../../Source/Engine/World/Private/Scenes/Library/FScene.cpp)

## From text to entities

<!-- stop {"id": "read-objects", "file": "Engine/Source/Engine/World/Private/Scenes/Library/FScene.cpp", "from": "TResult<TArray<MEntity>> FScene::ReadObjects(", "to": null, "mark": ["ReadEntities", "SetParent", "RefreshTransforms"], "checked": "3903751d35bc"} -->

All entities are made first and attached to their parents second, because a child's file may be read before its parent's.

[`Engine/Source/Engine/World/Private/Scenes/Library/FScene.cpp`](../../Source/Engine/World/Private/Scenes/Library/FScene.cpp)

## Entities and prefabs

<!-- stop {"id": "make-entity", "file": "Engine/Source/Engine/World/Private/Scenes/Library/FSceneText.cpp", "from": "MEntity FSceneText::MakeEntity(", "to": null, "mark": ["Prefabs->Instantiate", "World.CreateEntity"], "checked": "d9055c780a62"} -->

If the text names a prefab, the prefab is made and the entity's own changes go on top. Otherwise, this makes an empty entity.

[`Engine/Source/Engine/World/Private/Scenes/Library/FSceneText.cpp`](../../Source/Engine/World/Private/Scenes/Library/FSceneText.cpp)

## From text to components

<!-- stop {"id": "read-components", "file": "Engine/Source/Engine/World/Private/Scenes/Library/FSceneText.cpp", "from": "TResult<void> FSceneText::ReadComponents(", "to": null, "mark": ["FindOrAddPart", "FPropertyText::Read", "is skipped"], "checked": "5b8f877551f4"} -->

Looks up each component by name in the registry, adds it, and sets its properties. Unknown names are skipped with a warning.

[`Engine/Source/Engine/World/Private/Scenes/Library/FSceneText.cpp`](../../Source/Engine/World/Private/Scenes/Library/FSceneText.cpp)

## [StartNew](04-Behaviors.md#startnew)

<!-- stop {"id": "start-new"} -->
