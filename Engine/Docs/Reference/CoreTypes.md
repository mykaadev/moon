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

The Platform module wraps the operating system: `MWindow` (`Application.GetWindow()`, its size and whether it is minimized), `MFileDialog` (`Dialog.OpenFolder(Application.GetWindow())`, then `TakeResult()` each frame, without blocking), `MProcess` (runs a program and reads its output), `FPlatformPaths` (the program's and the user's folders) and `FPlatformShell` (opens a file or a web page in the program the user chose).

## Rules of thumb

- **Checks are for bugs, `TResult` for life.** A missing file or a bad value from a person is an error to report, never a check.
- **Gameplay stays on the main thread.** Jobs are for loading and heavy, independent work. Random numbers come from a seeded `MRandomStream`, so a run can be repeated exactly.
- **Units:** centimeters and seconds; people read rotations in degrees (`FRotator`). Name the unit of every number in its comment.

## Next

[Coding Standard](CodingStandard.md) gives the naming rules behind these types; [Guide 6](../Guides/06-YourFirstBehavior.md) uses them in a behavior.
