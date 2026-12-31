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

<!-- stop {"id": "jobs", "file": "Engine/Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp", "from": "MJobSystem::MJobSystem(", "to": null, "mark": ["ThreadWorkerIndex = Index", "Wake.wait", "RunBatch(*Queue, Batch)"], "checked": "4b3a37b41183"} -->

Each worker thread sleeps until there is a job. Then it takes the oldest job and runs it.

[`Engine/Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp`](../../Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp)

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

<!-- stop {"id": "mesh-request", "file": "Engine/Source/Engine/Assets/Private/Assets/Objects/MAssetLoader.cpp", "from": "void MAssetLoader::RequestMeshData(", "to": null, "mark": ["Meshes.Find(Id)", "StartRead("], "checked": "9f35bf21f90c"} -->

A request returns immediately and does not wait for the file. If two entities ask for the same mesh, the engine reads it one time.

[`Engine/Source/Engine/Assets/Private/Assets/Objects/MAssetLoader.cpp`](../../Source/Engine/Assets/Private/Assets/Objects/MAssetLoader.cpp)

## Handing it to a worker

<!-- stop {"id": "mesh-start", "file": "Engine/Source/Engine/Assets/Private/Assets/Objects/MAssetLoader.cpp", "from": "void MAssetLoader::StartRead(", "to": null, "mark": ["FindFile", "ReadOnWorker", "Jobs->Start"], "checked": "1895ead46d77"} -->

The engine finds the file of the mesh and gives the work to a worker thread. The worker writes to its own result, so it does not disturb the game.

[`Engine/Source/Engine/Assets/Private/Assets/Objects/MAssetLoader.cpp`](../../Source/Engine/Assets/Private/Assets/Objects/MAssetLoader.cpp)

## Reading on a worker

<!-- stop {"id": "mesh-worker", "file": "Engine/Source/Engine/Assets/Private/Assets/Objects/MAssetLoader.cpp", "from": "void MAssetLoader::ReadOnWorker(", "to": null, "mark": ["ReadCooked", "LGltfFileLibrary::Load"], "checked": "0ca2b0cef112"} -->

The worker first tries the cooked file, which is faster to read. If there is none, it reads the glTF inside the asset file and cuts the mesh into clusters, which takes much longer. Either way it then sets how soft the mesh is, as the asset says.

[`Engine/Source/Engine/Assets/Private/Assets/Objects/MAssetLoader.cpp`](../../Source/Engine/Assets/Private/Assets/Objects/MAssetLoader.cpp)

## Back on the main thread

<!-- stop {"id": "mesh-finish", "file": "Engine/Source/Engine/Assets/Private/Assets/Objects/MAssetLoader.cpp", "from": "void MAssetLoader::FinishRead(", "to": null, "mark": ["Read->Error.IsEmpty()", "Entry.Data ="], "checked": "20a869916431"} -->

The main thread takes the result from the worker, and the mesh is ready to draw. If a new version cannot be read, the old one stays. The loader also notes a mesh without a cooked file, and the editor then makes that file.

[`Engine/Source/Engine/Assets/Private/Assets/Objects/MAssetLoader.cpp`](../../Source/Engine/Assets/Private/Assets/Objects/MAssetLoader.cpp)

## Files that change

<!-- stop {"id": "poll", "file": "Engine/Source/Engine/Assets/Private/Assets/Registries/MAssetRegistry.cpp", "from": "void MAssetRegistry::PollChanges(", "to": "NextChangedAssets.AddUnique(Entry->Id);", "mark": ["Watcher->Poll()", "Rescan()", "ChangedAssets.Add"], "checked": "318bee4d708e"} -->

When an asset file changes, or an entity file of a scene or prefab, its asset goes on a list. Each cache reads the list and loads the new file. The registry scans its folders again only when a file or a row of a table came or went, or when a file has another id or type than before. Of a table, only the rows that changed go on the list.

[`Engine/Source/Engine/Assets/Private/Assets/Registries/MAssetRegistry.cpp`](../../Source/Engine/Assets/Private/Assets/Registries/MAssetRegistry.cpp)

## Your own background work

<!-- stop {"id": "asset-load-own", "file": "Engine/Source/Programs/Editor/Private/Editor/Cooking/Tools/MCookingTool.cpp", "from": "bool MCookingTool::StartNext()", "to": null, "mark": ["MakeShared<", "Jobs.Start(1, 1,", "Written->Emplace"], "checked": "858ee64cb988"} -->

The editor cooks meshes on a worker thread, with the same job system that loads them. Start returns at once, and the worker runs the function later.

For your own work, get the MJobSystem and call Start. Give the function copies of what it needs, such as the path of the file here. The result is in a shared pointer that the function also holds, so it stays valid if the tool goes first. The function must not touch the world or the interface. [Jobs](../Technical/Jobs.md#run-a-job-in-the-background) shows each step.

[`Engine/Source/Programs/Editor/Private/Editor/Cooking/Tools/MCookingTool.cpp`](../../Source/Programs/Editor/Private/Editor/Cooking/Tools/MCookingTool.cpp)

## Taking your own result

<!-- stop {"id": "asset-load-own-result", "file": "Engine/Source/Programs/Editor/Private/Editor/Cooking/Tools/MCookingTool.cpp", "from": "bool MCookingTool::Advance(", "to": null, "mark": ["MJobSystem::IsDone(Job)", "Report->GetValue()", "return StartNext();"], "checked": "001533c73676"} -->

The main thread asks in each frame if the job is done, and does not wait for it. Then it reads the result, tells the renderer to load the mesh again, and starts the next one. If your job uses an object that you delete, call Wait before you delete it.

[`Engine/Source/Programs/Editor/Private/Editor/Cooking/Tools/MCookingTool.cpp`](../../Source/Programs/Editor/Private/Editor/Cooking/Tools/MCookingTool.cpp)
