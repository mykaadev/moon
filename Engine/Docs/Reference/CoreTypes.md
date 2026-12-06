# Core Types and Utilities

The Core module is what every other part of the engine stands on: containers, strings, results, math, logging, files and threads. Engine and game code use these types rather than the standard library's, so every API reads the same way and checks the same things. Include `CoreMinimal.h` to get the common ones.

```
Core
├─ Containers   TArray · TArrayView · TMap · TSet · TStaticArray
├─ Strings      FString · FStringView · FString::Format
├─ Templates    TOptional · TFunction · TUniquePtr · TSharedPtr
├─ Misc         TResult · FGuid · MCommandLine · ENGINE_CHECK
├─ Math         FVector · FVector2 · FQuat · FTransform · FColor · FCurve · FMath · MRandomStream
├─ Logging      FLog
├─ FileSystem   FFileSystem · FPath · MFileWatcher
└─ Jobs         MJobSystem · MMutex · TAtomic
```

## An example

```cpp
static constexpr FLogCategory LogRocks{"Rocks"};

TResult<TArray<FString>> FRockList::Load(FStringView Path)
{
    const TResult<FString> Text = FFileSystem::ReadTextFile(Path);
    if (Text.IsError())
    {
        return Text.GetError();
    }
    TArray<FString> Names;
    for (const FString& Line : Text->Split("\n", true))
    {
        Names.Add(Line);
    }
    FLog::Info(LogRocks, "Read {} rocks from '{}'.", Names.Num(), Path);
    return Names;
}
```

## The types

| Type | Is | Notes |
| --- | --- | --- |
| `TArray<T>` | a growable array | `int32` indices, checked in Debug and Development; `IndexNone` (-1) for "not found" |
| `TArrayView<T>` | a view of someone else's array | pass it instead of `const TArray&` when any contiguous list will do |
| `TMap<K, V>`, `TSet<T>` | hash map and set | order is unspecified; keys need `GetTypeHash()` |
| `TStaticArray<T, N>` | a fixed-size array, no heap | elements start at zero |
| `FString` | owned UTF-8 text | `FString::Format("{} has {}", Name, Score)`; lengths count bytes |
| `FStringView` | text someone else owns | cheap to pass by value; the text must outlive it |
| `TOptional<T>` | a value or nothing | `IsSet()`, `GetValue()`, `Get(Fallback)`; return `{}` for nothing |
| `TResult<T>` | a value or an `FError` | for anything that can fail: files, parsing, user input. Ignoring one is a warning |
| `TFunction<R(Args)>` | any callable | calling an empty one is a checked error |
| `TUniquePtr<T>`, `TSharedPtr<T>` | one owner; shared owners | `MakeUnique<T>(...)`, `MakeShared<T>(...)`; `TWeakPtr` watches without owning |
| `FGuid` | a 128-bit random id | asset and entity ids; `FGuid::NewGuid()`, `FGuid::Parse(Text)` |

Error text is written for a person: `MakeError("'{}' is empty.", Path)`.

## The utilities

| Utility | Does |
| --- | --- |
| `FLog::Info`, `Warning`, `Error`, `Verbose` | writes `[   1.234] Rocks: Warning: …`; safe from any thread; Insights records it too |
| `ENGINE_CHECK(Expr)`, `ENGINE_CHECKF(Expr, Format, …)` | stops the program when code is wrong; compiled out of Shipping, so no side effects inside |
| `FFileSystem` | `ReadTextFile`, `WriteTextFile` (through a temporary file), `ListFiles`, `CreateDirectories`, `Move`, `Replace`, `DeleteFile`… all returning `TResult` |
| `FPath` | `Combine`, `GetFileName`, `GetExtension`, `GetDirectory`, `Normalize`; paths always use `/` |
| `MFileWatcher` | reports files added, changed or removed under a folder |
| `MCommandLine` | `Application.GetCommandLine()`: `HasFlag("Play")`, `GetValue("Scene")`, `GetInt("Seed")` |
| `FMath` | `Clamp`, `Lerp`, `IsNearlyEqual`, `DegreesToRadians`, `Sqrt`, `Sin`… |
| `MRandomStream` | seeded random numbers: the same seed gives the same sequence everywhere |
| `FCurve` | a value that changes over a range, edited as a graph in Details |
| `HashCombine`, `FHash` | `HashCombine(Seed, Hash)`; `FHash::Floats(Seed, Values)` and `FHash::Bytes(Seed, Bytes)` hash runs of values, for data named by its content; `Bytes` is XXH64, fast on whole files and the same on every machine |
| `MJobSystem` | `Application.GetJobs()`: splits work over worker threads with `ParallelFor`; loading, decoding and physics use it. `Wait` helps with any queued job while it waits; `WaitOwn` runs only the awaited job's batches, for a wait that must not pick up unrelated long work |
| `MMutex`, `TAtomic<T>` | for the rare data shared between threads |

## Rules of thumb

- **Checks are for bugs, `TResult` for life.** A missing file or a bad value from a person is an error to report, never a check.
- **Gameplay stays on the main thread.** Jobs are for loading and heavy, independent work. Random numbers come from a seeded `MRandomStream`, so a run can be repeated exactly.
- **Units:** centimeters and seconds; people read rotations in degrees (`FRotator`). Name the unit of every number in its comment.

## How it works inside

### Containers

The containers are thin layers over the C++ standard library's, with engine names, `int32` sizes and index checks:

```
TArray<int32>          one block on the heap, items side by side
  ┌────┬────┬────┬────┬────┬────┐
  │ 10 │ 20 │ 30 │    │    │    │      Num 3, room for 6
  └────┴────┴────┴────┴────┴────┘
TMap<FString, int32>   buckets, each pointing to small blocks of one pair
  [0] → ("Alice", 10)
  [1]   ·
  [2] → ("Bob", 7) → ("Eve", 3)
```

A `TArray` keeps its items in one block. When it is full, `Add` takes a block twice as large and moves every item into it, so a pointer or reference into the array goes stale at the next `Add`: keep indices. `Reserve(N)` makes the room once when the count is known. `RemoveAt` shifts every later item down a place; `RemoveAtSwap` moves the last item into the gap instead, when the order does not matter. `[]` checks its index with `ENGINE_CHECKF` in Debug and Development; Shipping has no check.

`TMap` and `TSet` hash a key (with its `GetTypeHash()` member, or the standard hash for numbers and pointers) to choose a bucket. Each pair sits in a block of its own, so the pointer `Find` returns stays good while other keys come and go, but a walk over a map jumps around memory. A `TStaticArray` lives inside its owner, with no heap at all.

### Strings

An `FString` holds UTF-8 bytes: `Len()` counts bytes, so `"é"` is 2. Text up to 15 bytes sits inside the `FString` itself; longer text goes on the heap. An `FStringView` is a pointer and a length, so passing one copies nothing. `FString::Format` and `FLog` check the format against its arguments while compiling: a `{}` with no argument, or one that does not fit its argument, is a build error.

### Checks and results

A failed `ENGINE_CHECK` logs `Check failed: <expression> (<file>:<line>).` and stops the program, so a debugger stops on the failing line. In Shipping the expression is not evaluated at all. A `TResult<T>` holds the value or the `FError` in the same space, with no heap and no exceptions, and the type is `[[nodiscard]]`, so an ignored result is a warning.

### Logging

```
FLog::Warning(LogRocks, "Read {} rocks.", Count)
 ├─ below the minimum level (Info)?   stop: nothing is formatted
 ├─ format the text
 ├─ Insights: a message in the trace           (not in Shipping)
 ├─ under one lock:
 │   ├─ the console line: Info and Verbose to standard output, Warning and Error to standard error
 │   └─ each listener, such as the Output Log panel's history
 └─ done; the time in [   1.234] counts from the first line
```

One lock keeps lines from two threads whole. A listener runs under that lock, so it only copies the line and returns.

### Files

`WriteTextFile` writes to a temporary file beside the target (`Rocks.txt.<guid>.tmp`) and then renames it over the target, so a crash or a full disk halfway through leaves the old file whole. `MFileWatcher` asks Linux to report every change in the folder and each folder under it (inotify), and `Poll` reads what came in since the last call; elsewhere it compares each file's stamp, at most once a second. A file that came and went between two polls is not reported.

### The job system

```cpp
MJobSystem& Jobs = Application.GetJobs();
const FJobHandle Job = Jobs.Start(Images.Num(), 1, [&Images](int32 Begin, int32 End, int32 WorkerIndex)
{
    for (int32 Index = Begin; Index < End; ++Index)
    {
        Decode(Images[Index]);
    }
});
DoOtherWork();
Jobs.Wait(Job);
```

The application makes one job system as it starts, with a worker thread for every core but one, at most 8 (`MJobSystem::GetDefaultWorkerCount`). With no workers, on one core, every job runs at once on the thread that starts it.

```
Start(100 items) with 3 workers: 4 threads × about 4 batches = batches of 7

        the queue, oldest first, behind one lock
        ┌──────────────────────────────────────────────┐
        │ A0  A1  A2  …  A14 │ B0  B1  …                │
        └──────────────────────────────────────────────┘
          ▲       ▲       ▲             ▲
      worker 1 worker 2 worker 3   the thread in Wait(A): A's batches first
```

`Start` cuts the items into batches, about four per thread so that a thread done early finds more, never smaller than `MinBatch`, and queues them; sleeping workers wake and take batches oldest first. Each batch is called with its range and the number of the thread running it (0 for the waiting thread, 1 to the worker count for workers), so work can keep a slot per thread with no lock.

A wait never sleeps. `Wait` takes its own job's batches from the queue first, then any other job's, and yields only when the workers hold what is left. `WaitOwn` takes only its own: the asset loader uses it when a model must be ready now, so the game thread never picks up someone else's long decode. `IsDone` asks without waiting, and `ParallelFor` is `Start` then `Wait`.

What runs on it: each model's read, parse and image decode (one job per model), a terrain's chunks and the collision made for new meshes (side by side), the 2D and 3D physics' own tasks inside each step (one job per task, waited for by the step), the BC7 encode of `asset.cook` (rows of blocks), and the writing of a live Insights session to its file.

| The job system | |
| --- | --- |
| What it buys | the game thread does not wait for disks or decoders; the physics step uses every core; a thread that waits does work instead of sleeping |
| The catch | one queue behind one lock suits tens of batches a frame, not thousands of tiny ones; batches run oldest first, with no priority, so a long load ahead in the queue keeps a physics batch off the workers (the waiting thread still runs it); a wait with nothing left to take spins, keeping its core busy; gameplay itself runs on one thread |
| How to see it | Insights' timeline has a track per thread: the work on the workers shows as zones on their tracks (`Gltf.Load`, `Gltf.LoadImages`, `Images.MakeMips`, `Assets.ReadCooked`, `Terrain.Build`); no counter counts batches yet |

## Next

[Coding Standard](CodingStandard.md) gives the naming rules behind these types; [Guide 6](../Guides/06-YourFirstBehavior.md) uses them in a behavior.
