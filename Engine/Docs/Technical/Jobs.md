# Jobs

Your gameplay code runs on one thread, the main thread. If one function takes too long, the game stops until it ends. A job runs that function on a different CPU core, and the game continues.

Use a job for heavy work on plain data, such as a path search or a generated map. Do not use one for small work: to start a job also takes time.

## Concepts

| Term | Meaning |
| --- | --- |
| Main thread | The thread that runs your behaviors, the world and the renderer |
| Worker | A thread that runs jobs. The engine starts one for each CPU core except one, up to 8 |
| Job | A function and a number of items to run it on |
| Batch | A part of the items of a job. Each worker takes one batch at a time |

## Run a job in the background

This game makes a map while the player sees a menu. The job writes to its own result, and the main thread reads the result after the job ends.

### 1. Keep the job and its result

```cpp
#include "Core/Jobs/Types/JobsTypes.h"

/** The map. The job writes to it */
TSharedPtr<TArray<float>> Map;

/** The job that makes the map */
FJobHandle MapJob;
```

### 2. Start the job

`Application` is the `MApplication` that your game receives.

```cpp
#include "Core/Jobs/Objects/MJobSystem.h"

Map = MakeShared<TArray<float>>();
MapJob = Application.GetSubsystem<MJobSystem>().Start(1, 1, [Result = Map](int32, int32, int32)
{
    *Result = MakeMap();
});
```

`Start` returns immediately. The two numbers are the count of items and the smallest batch. This job has one item.

The lambda copies the `TSharedPtr`, so the array lives until the job ends.

### 3. Use the result

Examine the job in each `OnUpdate`:

```cpp
if (Map.IsValid() && MJobSystem::IsDone(MapJob))
{
    ShowMap(*Map);
    Map.Reset();
}
```

## Common tasks

### Use all cores for one loop

`ParallelFor` divides a loop between the threads and returns when all items are done. Use it when the same frame needs the result. The thread that calls it works on the loop too, and does no other job meanwhile. A loop with no more items than one batch runs on that thread alone.

```cpp
Jobs.ParallelFor(Points.Num(), 64, [&Points](int32 Begin, int32 End, int32)
{
    for (int32 Index = Begin; Index < End; ++Index)
    {
        Points[Index] = Smooth(Points[Index]);
    }
});
```

The `64` is the smallest batch: the function gets at least 64 items, unless fewer remain. Use a large batch when each item is quick.

Each call can change only its own items, from `Begin` to `End - 1`.

### Wait for a job

`Wait` stops the main thread until the job ends. Wait before you destroy something that the job uses:

```cpp
void MMyGame::OnShutdown(MApplication& Application)
{
    Application.GetSubsystem<MJobSystem>().Wait(MapJob);
}
```

### Use jobs in a subsystem

A subsystem cannot reach `MApplication`. It finds the job system in its `Initialize`, through the session, and keeps a pointer to it:

```cpp
#include "World/Objects/MSession.h"

void SMySubsystem::Initialize(MSession& Session)
{
    Jobs = Session.FindSubsystem<MJobSystem>();
}
```

`FindSubsystem` gives null when the session has no job system, such as in a test. Then do the work at once. See [World](World.md).

### Share data between threads

Two threads must not change the same data at the same time. Usually, give each job its own result, as in the first example. If threads must share data, use one of these types:

| Type | Use |
| --- | --- |
| `TAtomic<T>` | One number or flag. Use `Load`, `Store` and `FetchAdd` |
| `MMutex` | Larger data. Only one thread at a time can hold it |

```cpp
MMutex Mutex;
TArray<FString> Names;

// In the job
MScopeLock Lock(Mutex);
Names.Add(Name);
```

The lock ends at the end of the block.

### Keep data for each thread

The third number that your function gets is the worker index. The main thread is `0`, and the workers are `1` to `GetWorkerCount()`. A worker that starts or waits for a job keeps its own number. Use it to select an element in an array, so that threads do not share data:

```cpp
TArray<int32> Counts;
Counts.SetNum(Jobs.GetWorkerCount() + 1);
Jobs.ParallelFor(Points.Num(), 64, [&](int32 Begin, int32 End, int32 WorkerIndex)
{
    Counts[WorkerIndex] += CountVisible(Points, Begin, End);
});
```

## Reference

| Function | Effect |
| --- | --- |
| `Start(Count, MinBatch, Work)` | Start a job and return immediately |
| `StartTask(Task, Handles)` | Start a function one time, and add its handle to an array |
| `ParallelFor(Count, MinBatch, Work)` | Start a job and return when it ends |
| `RunEach(Jobs, Count, MinBatch, Work)` | Run a function for each number below `Count` and return when all are done. `Jobs` may be null, and then this thread does it all |
| `Wait(Job)` | Return when the job ends. The thread helps with all jobs while it waits |
| `WaitOwn(Job)` | Return when the job ends. The thread helps only with that job |
| `IsDone(Job)` | Tell if the job ended. An empty handle is also done |
| `GetWorkerCount()` | The number of workers |

## Debug

Open the **Insights** panel to see what each worker does. Put `ENGINE_TRACE_SCOPE` in your job, so that its name shows in the timeline. See [Profiling](Profiling.md).

## Limits

- Do not use entities, components, assets or the renderer in a job. Copy the data that the job needs before you start it.
- You cannot stop a job, or make one job wait for a different one.
- A computer with one core has no workers. `Start` then runs the job before it returns.

## Source

| Type | Responsibility |
| --- | --- |
| `MJobSystem` | Starts the workers and runs jobs |
| `FJobHandle` | Refers to a job |
| `MMutex`, `MScopeLock`, `TAtomic` | Protect shared data |

The code is in `Engine/Source/Engine/Core`, in `Jobs` and `Threading`.
