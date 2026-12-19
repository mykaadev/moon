# Background loading

<!-- route {"id": "asset-load", "family": "content"} -->

*How files load while the game runs.*

Worker threads read the files, so the game does not stop to wait. The main thread collects the results.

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

Each worker thread sleeps until there is a job. Then it takes the oldest job and runs it.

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

A request returns immediately and does not wait for the file. If two entities ask for the same mesh, the engine reads it one time.

[`Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp`](../../Source/Engine/Assets/Private/Assets/MAssetLoader.cpp)

## Handing it to a worker

<!-- stop {"id": "mesh-start", "file": "Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp", "from": "void MAssetLoader::StartRead(", "to": null, "mark": ["FindFile", "ReadOnWorker", "Jobs->Start"], "checked": "391a92657d75"} -->

The engine finds the file of the mesh and gives the work to a worker thread. The worker writes to its own result, so it does not disturb the game.

[`Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp`](../../Source/Engine/Assets/Private/Assets/MAssetLoader.cpp)

## Reading on a worker

<!-- stop {"id": "mesh-worker", "file": "Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp", "from": "void MAssetLoader::ReadOnWorker(", "to": null, "mark": ["ReadCooked", "FGltfFile::Load"], "checked": "8d048b72c66f"} -->

The worker first tries the cooked file, which is faster to read. If there is none, it reads the glTF inside the asset file.

[`Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp`](../../Source/Engine/Assets/Private/Assets/MAssetLoader.cpp)

## Back on the main thread

<!-- stop {"id": "mesh-finish", "file": "Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp", "from": "void MAssetLoader::FinishRead(", "to": null, "mark": ["Read->Error.IsEmpty()", "Entry.Data ="], "checked": "35d10f2c6be7"} -->

The main thread takes the result from the worker, and the mesh is ready to draw. If a new version cannot be read, the old one stays.

[`Engine/Source/Engine/Assets/Private/Assets/MAssetLoader.cpp`](../../Source/Engine/Assets/Private/Assets/MAssetLoader.cpp)

## Files that change

<!-- stop {"id": "poll", "file": "Engine/Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp", "from": "void MAssetRegistry::PollChanges()", "to": null, "mark": ["Watcher->Poll()", "Rescan()", "ChangedAssets.Add"], "checked": "ddfad63c14c3"} -->

When an asset file changes, or an entity file of a scene or prefab, its asset goes on a list. Each cache reads the list and loads the new file.

[`Engine/Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp`](../../Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp)
