# Loading a scene

<!-- route {"id": "scene", "family": "content"} -->

*From text files to a living world.*

A scene is a folder with one text file for each entity. The engine reads the files and makes the entities and their components.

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

<!-- stop {"id": "object-files", "file": "Engine/Source/Engine/World/Private/Scenes/Library/FScene.cpp", "from": "TResult<TArray<FString>> FScene::ReadObjectTexts(", "to": null, "mark": ["FindEntityFiles", "ReadTextFiles"], "checked": "be3b2ffb8d5e"} -->

A scene has one text file for each entity, in `Content/<scene id>/__Entities__`. The engine reads all the files before it makes an entity. The worker threads read many files at the same time.

[`Engine/Source/Engine/World/Private/Scenes/Library/FScene.cpp`](../../Source/Engine/World/Private/Scenes/Library/FScene.cpp)

## From text to entities

<!-- stop {"id": "read-objects", "file": "Engine/Source/Engine/World/Private/Scenes/Library/FScene.cpp", "from": "TResult<TArray<MEntity>> FScene::ReadObjects(", "to": null, "mark": ["ReadEntities", "SetParent", "RefreshTransforms"], "checked": "a048f2bf0ff2"} -->

The engine makes all the entities first, and then connects them to their parents. The order of the files is thus not important.

[`Engine/Source/Engine/World/Private/Scenes/Library/FScene.cpp`](../../Source/Engine/World/Private/Scenes/Library/FScene.cpp)

## Entities and prefabs

<!-- stop {"id": "make-entity", "file": "Engine/Source/Engine/World/Private/Scenes/Library/FSceneText.cpp", "from": "MEntity FSceneText::MakeEntity(", "to": null, "mark": ["Prefabs->Instantiate", "World.CreateEntity"], "checked": "53de85668360"} -->

If the file names a prefab, the engine makes a copy of the prefab. If not, it makes an empty entity.

[`Engine/Source/Engine/World/Private/Scenes/Library/FSceneText.cpp`](../../Source/Engine/World/Private/Scenes/Library/FSceneText.cpp)

## From text to components

<!-- stop {"id": "read-components", "file": "Engine/Source/Engine/World/Private/Scenes/Library/FSceneText.cpp", "from": "TResult<void> FSceneText::ReadComponents(", "to": null, "mark": ["FindOrAddPart", "FPropertyText::Read", "is skipped"], "checked": "6974aea9c40e"} -->

The engine finds each component by its name, adds it to the entity, and sets its values. If it does not know a name, it logs a warning and continues.

[`Engine/Source/Engine/World/Private/Scenes/Library/FSceneText.cpp`](../../Source/Engine/World/Private/Scenes/Library/FSceneText.cpp)

## [StartNew](04-Behaviors.md#startnew)

<!-- stop {"id": "start-new"} -->
