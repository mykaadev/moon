# Background loading

<!-- route {"id": "asset-load", "family": "content"} -->

*How files load without a hitch.*

Worker threads read the files, and the main thread collects the results.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Create](02-Startup.md#mapplicationcreate)

<!-- stop {"id": "create"} -->

## [StartPlatform](02-Startup.md#startplatform)

<!-- stop {"id": "platform"} -->

## The worker threads

<!-- stop {"id": "jobs", "file": "Engine/Source/Engine/Core/Private/Jobs/MJobSystem.cpp", "from": "MJobSystem::MJobSystem(", "to": null, "mark": ["ThreadWorkerIndex = Index", "Wake.wait", "RunBatch(Batch)"], "checked": "884cc843ab56"} -->

Each worker sleeps until there is work, takes the oldest job and runs it.

[`Engine/Source/Engine/Core/Private/Jobs/MJobSystem.cpp`](../../Source/Engine/Core/Private/Jobs/MJobSystem.cpp)

## [StartProject](02-Startup.md#startproject)

<!-- stop {"id": "project"} -->

## [Finding the assets](05-AssetsAndTheirEditors.md#finding-the-assets)

<!-- stop {"id": "rescan"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [RenderFrame](09-OneFrame.md#renderframe)

<!-- stop {"id": "render"} -->

## [Sending one mesh](15-RenderingAMesh.md#sending-one-mesh)

<!-- stop {"id": "send-mesh"} -->

## Requesting a mesh

<!-- stop {"id": "mesh-request", "file": "Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp", "from": "void MAssetLoader::RequestMeshData(", "to": null, "mark": ["Meshes.Find(Id)", "StartRead("], "checked": "9f35bf21f90c"} -->

A request never waits. If the mesh is not loaded, reading begins and the caller carries on without it. Repeated requests read it once.

[`Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp`](../../Source/Engine/Assets/Private/Assets/MAssetLoader.cpp)

## Handing it to a worker

<!-- stop {"id": "mesh-start", "file": "Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp", "from": "void MAssetLoader::StartRead(", "to": null, "mark": ["FindSourcePath", "ReadOnWorker", "Jobs->Start"], "checked": "93a14712efde"} -->

Turns the id into a file path and gives the reading to a worker thread. The worker writes only to its own FMeshRead and never touches the loaded meshes.

[`Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp`](../../Source/Engine/Assets/Private/Assets/MAssetLoader.cpp)

## Reading on a worker

<!-- stop {"id": "mesh-worker", "file": "Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp", "from": "void MAssetLoader::ReadOnWorker(", "to": null, "mark": ["ReadCooked", "FGltfFile::Load"], "checked": "6130e3d59147"} -->

Reads the cooked copy, a fast version prepared ahead of time. Without one, it reads the original file.

[`Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp`](../../Source/Engine/Assets/Private/Assets/MAssetLoader.cpp)

## Back on the main thread

<!-- stop {"id": "mesh-finish", "file": "Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp", "from": "void MAssetLoader::FinishRead(", "to": null, "mark": ["Read->Error.IsEmpty()", "Entry.Data ="], "checked": "35d10f2c6be7"} -->

Once a frame, the loader collects the finished reads. A failed read is logged, and the version loaded before it stays.

[`Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp`](../../Source/Engine/Assets/Private/Assets/MAssetLoader.cpp)

## Files that change

<!-- stop {"id": "poll", "file": "Engine/Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp", "from": "void MAssetRegistry::PollChanges()", "to": null, "mark": ["Watcher->Poll()", "Rescan()", "ChangedAssets.Add"], "checked": "27ae50bc7344"} -->

When a file changes on disk, its asset joins a list of changed ids. Every cache reads the list and drops its old copy.

[`Engine/Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp`](../../Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp)
