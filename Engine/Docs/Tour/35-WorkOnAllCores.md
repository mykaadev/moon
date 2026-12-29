# Work on all cores

<!-- route {"id": "all-cores", "family": "start"} -->

*From one long loop to pieces that every core works on, and how to write your own.*

One loop over ten thousand things keeps one core busy while the others wait. The job system cuts such a loop into batches, and all threads take them from one queue. A thread that waits for a job takes batches too, so waiting is also work.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Create](02-Startup.md#mapplicationcreate)

<!-- stop {"id": "create"} -->

## [StartPlatform](02-Startup.md#startplatform)

<!-- stop {"id": "platform"} -->

## [The worker threads](16-BackgroundLoading.md#the-worker-threads)

<!-- stop {"id": "jobs"} -->

## A job and its batches

<!-- stop {"id": "cores-batch", "file": "Engine/Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp", "from": "struct FJobState final", "to": 19, "mark": ["TAtomic<int32> Remaining", "TSharedPtr<FJobState> State", "int32 Begin"], "checked": "95e8ec9a4f93"} -->

A job is a function and a count of the batches that are not finished. A batch is a range of items, from `Begin` up to `End`. Each batch shares the ownership of its job, so the function lives until the last batch ran, also when nobody holds the handle any more. A thread that ends a batch takes one off the atomic count, and at zero the job is done.

[`Engine/Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp`](../../Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp)

## Cutting the work

<!-- stop {"id": "cores-cut", "file": "Engine/Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp", "from": "// Without workers the job runs now", "to": "return FJobHandle(State);", "mark": ["Queue->Workers.IsEmpty()", "Threads * 4", "std::scoped_lock", "notify_one", "notify_all"], "checked": "3f7d896128bf"} -->

The size of a batch decides how well the cores share. One batch for each thread is bad: all wait for the slowest. Thus the engine makes about four for each thread, and a thread that ends early takes another one. `MinBatch` keeps the batches large enough to be worth the trip through the queue. A job of few batches wakes only that many workers. With no workers, the same call does all the work at once, so your code has one path.

[`Engine/Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp`](../../Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp)

## Waiting is also work

<!-- stop {"id": "cores-wait", "file": "Engine/Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp", "from": "void MJobSystem::WaitFor(", "to": null, "mark": ["TakeBatch(*Queue, *Job.State, bAnyJob)", "RunBatch(*Queue, Batch)", "WaitForWorkers("], "checked": "db2787471596"} -->

A thread that waits takes the batches of its own job first. `Wait` then takes any other batch from the queue. `WaitOwn` does not, because a long job of another system would hold it up. Since a thread that waits runs the batches itself, a job may start a second job and wait for it: even when all workers wait, the work goes on. When there is no batch to take, the workers have the rest, and the thread waits for them.

[`Engine/Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp`](../../Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp)

## Sleeping until the last batch

<!-- stop {"id": "cores-sleep", "file": "Engine/Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp", "from": "static void WaitForWorkers(", "to": null, "mark": ["LookTime", "++Queue.Sleeping", "Queue.Done.wait(Lock", "!Queue.Batches.empty()"], "checked": "143340c54563"} -->

The last batches of a frame's job end very soon, so the thread first looks at the count for a moment. After that it sleeps, and the worker that ends the last batch wakes it. It does not offer its core to other programs and look again: on a computer that is busy with something else, it would get the core back long after the work is done, and the game would stutter. A thread in `Wait` also wakes when a new batch arrives, since it may run that one.

[`Engine/Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp`](../../Source/Engine/Core/Private/Core/Jobs/Objects/MJobSystem.cpp)

## [StartProject](02-Startup.md#startproject)

<!-- stop {"id": "project"} -->

## A result for each item

<!-- stop {"id": "cores-own-results", "file": "Engine/Source/Engine/Assets/Private/Assets/Registries/MAssetRegistry.cpp", "from": "TArray<MAssetRegistry::FAssetHead> MAssetRegistry::ReadHeads(", "to": null, "mark": ["Read.SetNum(Files.Num())", "MJobSystem::RunEach(", "Read[Index] = ReadHead(Files[Index])"], "checked": "26b36a0aa7e0"} -->

When the engine finds the assets of a project, it reads the start of each file on the workers. There is no lock here. The array gets its full size first, and then each item writes only its own element, so no two threads touch the same data. The order of the result is also the order of the files, whichever thread was faster. A loop that gives one result for each item can always have this form.

[`Engine/Source/Engine/Assets/Private/Assets/Registries/MAssetRegistry.cpp`](../../Source/Engine/Assets/Private/Assets/Registries/MAssetRegistry.cpp)

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [RunFixedSteps](09-OneFrame.md#runfixedsteps)

<!-- stop {"id": "fixed"} -->

## [One physics step](11-Physics.md#one-physics-step)

<!-- stop {"id": "phys-step"} -->

## Physics on the same workers

<!-- stop {"id": "cores-physics", "file": "Engine/Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp", "from": "void SPhysics3DSubsystem::MakePhysicsWorld()", "to": null, "mark": ["GetWorkerCount() + 1", "bSplitsStep", "StartTask", "WaitOwn"], "checked": "f5bc3b01772c"} -->

Box3D, the physics library, can split its step, but it has no threads of its own here. It asks the engine to start each task, and to wait for it. So physics, assets and your code share one set of threads, and do not compete for the cores. A step with few moving bodies and contacts does not split: it would take longer to hand out the work than to do it.

[`Engine/Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp`](../../Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp)

## The end of the owner

<!-- stop {"id": "cores-owner", "file": "Engine/Source/Features/MeshPartition/Private/MeshPartition/Partition/Objects/MMeshPartition.cpp", "from": "MMeshPartition::~MMeshPartition()", "to": null, "mark": ["Running", "Jobs->Wait(Job)"], "checked": "7b66a12a422d"} -->

A job cannot be stopped, so what it uses must live longer than the job. The surface of a terrain or a river keeps the handles of its running jobs, and its destructor waits for them. The other way is to give the job copies and shared pointers, so that it needs no owner. Choose one of the two each time you start a job and do not wait for it at once.

[`Engine/Source/Features/MeshPartition/Private/MeshPartition/Partition/Objects/MMeshPartition.cpp`](../../Source/Features/MeshPartition/Private/MeshPartition/Partition/Objects/MMeshPartition.cpp)

## A job of your own

<!-- stop {"id": "cores-own-job", "file": "Engine/Source/Programs/Editor/Private/Editor/Autosave/Libraries/LAutosavesLibrary.cpp", "from": "// A worker writes the file, so the frame does not wait for the disk", "to": "    });", "mark": ["GetSubsystem<MJobSystem>()", "Jobs.Wait(Data.WriteJob)", "[Text, File = GetFile(Data, Editor)]", "Jobs.Start(1, 1"], "checked": "829d606adaef"} -->

The safety copy of the editor is a full example of work in the background. To write one like it:

1. Include `Core/Jobs/Objects/MJobSystem.h`, and get the job system with `GetSubsystem<MJobSystem>()` from the application. A subsystem calls `Session.FindSubsystem<MJobSystem>()` in its `Initialize`, and that can be null.

2. Collect what the job needs on the main thread. Entities, components, assets and the renderer are not for jobs, so copy their data.

3. Give the copies to the function by value, and call `Start` with one item.

4. Keep the `FJobHandle`. Here, the next copy waits for the one before, so two jobs never write the same file. Wait for the last job before your program or its data ends.

`MJobSystem::IsDone` tells you when the result is ready, without waiting. See [Jobs](../Technical/Jobs.md).

[`Engine/Source/Programs/Editor/Private/Editor/Autosave/Libraries/LAutosavesLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/Autosave/Libraries/LAutosavesLibrary.cpp)

## A parallel loop of your own

<!-- stop {"id": "cores-own-loop", "file": "Engine/Source/Editor/Authoring/Private/Authoring/AssetImport/Libraries/LCookLibrary.cpp", "from": "void LCookLibrary::EncodeMip(", "to": null, "mark": ["Jobs.ParallelFor(BlocksY, 4", "int32 Begin, int32 End, int32", "uint8 Block[16 * 4]", "Blocks +"], "checked": "41b00a9c91ef"} -->

This loop compresses an image, one row of blocks an item. `ParallelFor` starts the job and returns when it is done, so the function may use the variables around it by reference. To change a loop of yours into this form, move its body into the function, run it from `Begin` to `End`, and keep each temporary value inside, like `Block` here. Each row writes its own part of `Blocks`. Then select the least batch: large for small items, 1 for an item that takes long. To see each batch in [Insights](../Technical/Profiling.md), include `Core/Profiling/Objects/MTraceScope.h` and put `ENGINE_TRACE_SCOPE("YourName")` in the function.

[`Engine/Source/Editor/Authoring/Private/Authoring/AssetImport/Libraries/LCookLibrary.cpp`](../../Source/Editor/Authoring/Private/Authoring/AssetImport/Libraries/LCookLibrary.cpp)
