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

<!-- stop {"id": "object-files", "file": "Engine/Source/Engine/World/Private/World/Scenes/Libraries/LSceneLibrary.cpp", "from": "TResult<TArray<FString>> LSceneLibrary::ReadObjectTexts(", "to": null, "mark": ["FindEntityFiles", "ReadTextFiles"], "checked": "51cede286bed"} -->

A scene has one text file for each entity, in `Content/<scene id>/__Entities__`. The engine reads all the files before it makes an entity. The worker threads read many files at the same time.

[`Engine/Source/Engine/World/Private/World/Scenes/Libraries/LSceneLibrary.cpp`](../../Source/Engine/World/Private/World/Scenes/Libraries/LSceneLibrary.cpp)

## From text to entities

<!-- stop {"id": "read-objects", "file": "Engine/Source/Engine/World/Private/World/Scenes/Libraries/LSceneLibrary.cpp", "from": "TResult<TArray<FEntity>> LSceneLibrary::ReadObjects(", "to": null, "mark": ["ReadEntities", "SetParent", "RefreshTransforms"], "checked": "013e0a85d76d"} -->

The engine makes all the entities first, and then connects them to their parents. The order of the files is thus not important.

[`Engine/Source/Engine/World/Private/World/Scenes/Libraries/LSceneLibrary.cpp`](../../Source/Engine/World/Private/World/Scenes/Libraries/LSceneLibrary.cpp)

## Entities and prefabs

<!-- stop {"id": "make-entity", "file": "Engine/Source/Engine/World/Private/World/Scenes/Libraries/LSceneTextLibrary.cpp", "from": "FEntity LSceneTextLibrary::MakeEntity(", "to": null, "mark": ["Prefabs->Instantiate", "World.CreateEntity"], "checked": "02ef47c4fb9b"} -->

If the file names a prefab, the engine makes a copy of the prefab. If not, it makes an empty entity.

[`Engine/Source/Engine/World/Private/World/Scenes/Libraries/LSceneTextLibrary.cpp`](../../Source/Engine/World/Private/World/Scenes/Libraries/LSceneTextLibrary.cpp)

## From text to components

<!-- stop {"id": "read-components", "file": "Engine/Source/Engine/World/Private/World/Scenes/Libraries/LSceneTextLibrary.cpp", "from": "TResult<void> LSceneTextLibrary::ReadComponents(", "to": null, "mark": ["FindOrAddPart", "LPropertyTextLibrary::Read", "is skipped"], "checked": "a4f726017f6f"} -->

The engine finds each component by its name, adds it to the entity, and sets its values. If it does not know a name, it logs a warning and continues. The behaviors of an entity run in the order that the file has.

[`Engine/Source/Engine/World/Private/World/Scenes/Libraries/LSceneTextLibrary.cpp`](../../Source/Engine/World/Private/World/Scenes/Libraries/LSceneTextLibrary.cpp)

## [StartNew](04-Behaviors.md#startnew)

<!-- stop {"id": "start-new"} -->

## Your own component

<!-- stop {"id": "scene-own", "file": "Engine/Source/Features/Terrain/Public/Terrain/Components/CAreaComponent.h", "from": "struct MSTRUCT(DisplayName(\"Area\")) CAreaComponent", "to": null, "mark": ["CAreaComponent", "MPROPERTY("], "checked": "dfa733a8384f"} -->

An entity with this component, below a terrain, cuts away the ground in a circle or a strip. The component is only data: two numbers, each with an MPROPERTY. That is enough for the build to register it, for the scene file to save it, and for the Details panel to show it.

To add one, write such a struct in a header of your module, with a name that starts with `C` and ends with `Component`, and build. The file of an entity then has a part such as `[Components.Area]`, with the values that are not the default. A component does nothing by itself: a behavior or a subsystem reads it. [World](../Technical/World.md#write-a-component) shows how.

[`Engine/Source/Features/Terrain/Public/Terrain/Components/CAreaComponent.h`](../../Source/Features/Terrain/Public/Terrain/Components/CAreaComponent.h)
