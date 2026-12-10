# Core Types and Utilities

The Core module is what every other part of the engine stands on: containers, strings, results, math, logging, files and threads. Engine and game code use these types rather than the standard library's, so every API reads the same way and checks the same things. Include `CoreMinimal.h` to get the common ones.

```
Core
├─ Containers   TArray · TArrayView · TMap · TSet · TStaticArray
├─ Strings      FString · FStringView · FString::Format
├─ Templates    TOptional · TFunction · TUniquePtr · TSharedPtr
├─ Misc         TResult · FGuid · MCommandLine · FTerminal · ENGINE_CHECK · FSystem · FMemory · FBuild
├─ Math         FVector · FVector2 · FQuat · FTransform · FPlane · FColor · FCurve · FMath · MRandomStream
├─ Logging      FLog
├─ FileSystem   FFileSystem · FPath · MFileWatcher
├─ Toml         FTomlNode · FTomlWriter
├─ Json         FJsonWriter
├─ Binary       FBinary
└─ Jobs         MJobSystem · MMutex · TAtomic
```

## An example

```cpp
static constexpr FLogCategory LogRocks{"Rocks"};

TResult<TArray<FString>> FRockList::Load(FStringView Path)
{
    const TResult<FString> Text = FFileSystem::ReadTextFile(Path);
    ENGINE_RETURN_IF_ERROR(Text);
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
| `TStaticArray<T, N>` | a fixed-size array, no heap | elements start at zero, or one each from braces: `TStaticArray<int32, 2> Steps = {3, 7}` (another number of values does not compile); returned by value in place of `float (&Out)[N]` |
| `FString` | owned UTF-8 text | `FString::Format("{} has {}", Name, Score)`; `FString::FormatCount(12480, "triangle", "triangles")` is `"12,480 triangles"`; lengths count bytes |
| `FStringView` | text someone else owns | cheap to pass by value; the text must outlive it |
| `TOptional<T>` | a value or nothing | `IsSet()`, `GetValue()`, `Get(Fallback)`; return `{}` for nothing |
| `TResult<T>` | a value or an `FError` | for anything that can fail: files, parsing, user input. Ignoring one is a warning |
| `TFunction<R(Args)>` | any callable | calling an empty one is a checked error |
| `TUniquePtr<T>`, `TSharedPtr<T>` | one owner; shared owners | `MakeUnique<T>(...)`, `MakeShared<T>(...)`; `TWeakPtr` watches without owning |
| `FGuid` | a 128-bit random id | asset and entity ids; `FGuid::NewGuid()`, `FGuid::Parse(Text)`; `FGuid::FromHash(Hash)` for content named by its hash |
| `FVector`, `FQuat`, `FTransform` | a position, a rotation, a placement | `A * B`, `GetAbs()`, `GetMin()`, `GetMax()` work per axis; `HalfSize.GetBoxCorner(0..7)`; `FQuat::FromTo(FVector::Up(), Normal)`; `Transform.InverseTransformPosition(Point)` |
| `FPlane` | a unit normal and a distance, four floats as shaders read them | `Plane.GetDistance(Point)` is above 0 on the side the normal faces; `ViewProjection.GetViewPlanes()` gives a view's six, facing in |

Error text is written for a person: `MakeError("'{}' is empty.", Path)`. `ENGINE_RETURN_IF_ERROR(Result)` returns a failed result's error to the caller and goes on when it succeeded; it takes a result or a call that returns one.

## The utilities

| Utility | Does |
| --- | --- |
| `FLog::Info`, `Warning`, `Error`, `Verbose` | writes `[   1.234] Rocks: Warning: …`; safe from any thread; Insights records it too |
| `FLog::WarningOnChange(Category, Last, Message)` | a warning only when `Message` differs from `Last`, the caller's previous one, so a problem that stays is written once |
| `ENGINE_CHECK(Expr)`, `ENGINE_CHECKF(Expr, Format, …)` | stops the program when code is wrong; compiled out of Shipping, so no side effects inside |
| `FFileSystem` | `ReadTextFile`, `WriteTextFile` (through a temporary file, creating the folder when missing), `ListFiles`, `CreateDirectories`, `CopyFile`, `CopyDirectory`, `Move`, `Replace`, `DeleteFile`… all returning `TResult` |
| `FPath` | `Combine`, `GetFileName`, `GetExtension` (`"png"`), `GetDottedExtension` (`".png"`), `GetDirectory`, `Normalize`, `ToDisplayPath` (the home folder as `~`); paths always use `/` |
| `MFileWatcher` | reports files added, changed or removed under a folder |
| `FTomlNode` | reads TOML: `FTomlNode::ReadFile(Path)`, then `(*Root)["Window"]["Width"].GetInteger().Get(1280)`; a missing key or a value of another type reads as empty, `GetItems()` and `GetKeys()` walk arrays and tables, `GetStrings()` and `GetNumbers()` read a whole array of one kind, `AtPath("Node[2].Name")` follows a path. `GetInteger` and `GetInt32` take only whole numbers (`GetInt32` only those that fit), `GetNumber` any number, `GetFloat` the float nearest the written text; `ParseValue("[1, 2]")` reads one value alone |
| `FTomlWriter` | writes TOML in one style: `Table("Asset")`, `Line("Id", String(Id))`, quoting keys and strings only where needed |
| `FBinary` | writes and reads any struct as bytes by reflection: `FBinary::Write(Bytes, Data)`, then `FBinary::FReader Reader{Bytes}; FBinary::Read(Reader, Copy)`, false on bytes cut short or a bool that is not 0 or 1 (numbers and enums are taken as they are, so a file guards its contents with a hash); numbers, enums, bools, `FString`, `TArray`, C arrays, `TStaticArray` and structs without bases. `FBinary::HashLayout<T>()` hashes the names, types and places of every member, so a file can refuse data of an older layout |
| `MCommandLine` | `Application.GetCommandLine()`: `HasFlag("Play")`, `GetValue("Scene")`, `GetInt("Seed")` |
| `FTerminal` | `WriteLine(Text, bError)` to standard output or error, `ReadLine()` from standard input; for command-line tools |
| `FMath` | `Clamp`, `Lerp`, `IsNearlyEqual`, `DegreesToRadians`, `Sqrt`, `Sin`, `Tan`, `Pow`, `Cbrt`, `Log2`, `FloorToPowerOfTwo`, `IsFinite`, `RoundToInt`… (`Floor`, `Ceil`, `Round`, `Pow` and `Log10` also take `double`); bits: `CountBits`, `CountTrailingZeros`, `RotateLeft`, `BitCast<uint32>(Float)` |
| `FSystem` | what the operating system says: `GetMonotonicNanoseconds()`, `GetUnixSeconds()`, `ToLocalTime(Seconds)` (its `DayNumber` counts calendar days), `GetLocalFileStamp()` (now as `2026-12-08 14-05-09`, for file names), `Sleep(Seconds)`, `YieldThread()`, `GetCurrentThreadId()`, `GetLogicalCoreCount()`, `GetEnvironmentValue("HOME")` |
| `FMemory` | `Copy(To, From, Bytes)` and `Compare(A, B, Bytes)`, for packed data in files and GPU buffers |
| `FBuild` | `GetConfigurationName()`: Debug, Development or Shipping, such as for a report's header |
| `MRandomStream` | seeded random numbers: the same seed gives the same sequence everywhere |
| `FCurve` | a value that changes over a range, edited as a graph in Details |
| `GetArrayCount(Names)` | the number of elements of a built-in array as an `int32`, such as `static_assert(GetArrayCount(KeyNames) == static_cast<int32>(EKey::Count))` for a table with one entry per enum value |
| `HashCombine`, `FHash` | `HashCombine(Seed, Hash)`; `FHash::Floats(Seed, Values)` and `FHash::Bytes(Seed, Bytes)` hash runs of values, for data named by its content; `Bytes` is XXH64, fast on whole files and the same on every machine |
| `MJobSystem` | `Application.GetJobs()`: splits work over worker threads with `ParallelFor`; loading, decoding and physics use it. `Wait` helps with any queued job while it waits; `WaitOwn` runs only the awaited job's batches, for a wait that must not pick up unrelated long work |
| `MMutex`, `TAtomic<T>` | for the rare data shared between threads |

The Platform module wraps the operating system: `MWindow` (`Application.GetWindow()`: it starts and stops the platform layer, and gives its size, whether it is minimized and the UI scale of its display, and holds the mouse), `MFileDialog` (`Dialog.OpenFolder(Application.GetWindow())`, then `TakeResult()` each frame, without blocking), `MProcess` (runs a program and reads its output), `FPlatformPaths` (the program's and the user's folders, `GetExecutablePath()` to start another copy of the running program, and `GetExecutableFileName("MoonEditor")`, which adds `.exe` on Windows) and `FPlatformShell` (opens a file or a web page in the program the user chose).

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

An `FString` holds UTF-8 bytes: `Len()` counts bytes, so `"é"` is 2. An `FStringView` is a pointer and a length, so passing one copies nothing. `FString::Format` and `FLog` check the format against its arguments while compiling: a `{}` with no argument, or one that does not fit its argument, is a build error. `ToInt64()`, `ToInt32()`, `ToDouble()` and `ToFloat()` read a number only when the whole text is one, with no locale; `ToFloat` rounds once from the text, so a float written and read back is the same float; `FChar::GetHexValue` reads one hex digit.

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

`WriteTextFile` writes to a temporary file beside the target (`Rocks.txt.<guid>.tmp`) and then renames it over the target, so a crash or a full disk halfway through leaves the old file whole. On Linux, `MFileWatcher` asks the system to report every change in the folder and each folder under it, and `Poll` reads what came in since the last call; on other systems it compares each file's stamp, at most once a second. A file that came and went between two polls is not reported.

### The job system

Loading, decoding and the physics' inner work run on worker threads; [Jobs](Jobs.md) shows how.

## Next

[Coding Standard](CodingStandard.md) gives the naming rules behind these types; [Guide 6](../Guides/06-YourFirstBehavior.md) uses them in a behavior.
