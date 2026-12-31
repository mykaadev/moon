# Core Types

`moon` has its own types for text, lists, errors and math, and all its functions use them. This page shows the ones that you use most. One line gives you almost all of them:

```cpp
#include "Core/CoreMinimal.h"
```

## Names

The first letter of a name tells you what the type is:

| Name | What it is | Example |
| --- | --- | --- |
| `C...Component` | Data on an entity | `CBody3DComponent` |
| `B...Behavior` | Game code on an entity | `BFollowCameraBehavior` |
| `S...Subsystem` | The engine makes one for each world or session | `SPhysics3DSubsystem` |
| `A...Asset` | An asset that is loaded and ready to use | `ASoundAsset` |
| `L...Library` | Static functions. It keeps nothing | `LMathLibrary` |
| `W...Widget` | Draws a part of a screen | `WPropertyGridWidget` |
| `F...` | Plain data, which you can copy | `FVector`, `FString`, `FEntity` |
| `M...` | An object that lives for a time and has state of its own | `MWorld` |
| `M...Tool`, `M...Registry` | A tool of the editor, and a list that modules add to | `MOutlinerTool`, `MCommandRegistry` |
| `T...` | A template | `TArray` |
| `E...` | A list of choices | `ELogLevel` |
| `I...` | Functions to override, and nothing else | `ILogListener` |
| `b...` | A `bool` variable | `bEnabled` |

The ending says the kind again. To choose between `F` and `M`, ask: if I copy it, do I have the same thing? A copied `FVector` is the same vector. A copied world would be a second world.

A concept for templates has no letter. Its name is a question: `IsSettingValue`.

Integers show their size: `int32`, `uint8`, `uint64`. Counts and indices are `int32`.

## Arrays

`TArray` is a list that can grow.

```cpp
TArray<int32> Scores;
Scores.Add(30);
Scores.Add(10);
Scores.Sort();

for (const int32 Score : Scores)
{
    LLogLibrary::Info(LogGame, "{}", Score);
}
```

| Function | Effect |
| --- | --- |
| `Add(Item)`, `AddUnique(Item)` | Add at the end. `AddUnique` adds only a new value |
| `Num()`, `IsEmpty()` | The number of items, and if there are none |
| `First()`, `Last()`, `Pop()` | The first item, the last item, or remove and return the last item |
| `Find(Item)` | The index of the item, or `IndexNone` |
| `Contains(Item)` | Tell if the item is in the array |
| `FindByPredicate(Test)` | A pointer to the first item that passes the test, or null |
| `RemoveAt(Index)` | Remove one item and keep the order |
| `RemoveAtSwap(Index)` | Remove one item quickly. The last item takes its place |
| `RemoveAll(Test)` | Remove all items that pass the test |
| `Sort()`, `Sort(Compare)` | Put the items in order |
| `Reserve(Count)` | Prepare the memory for this number of items |

Debug and Development builds stop when an index is wrong.

To give a function a list that it only reads, use `TArrayView<const T>`. To keep a fixed number of items, use `TStaticArray<T, 4>`.

CAUTION: When an array changes, a pointer to one of its items can become invalid. A pointer to a value in a map becomes invalid when you remove its key.

## Maps and sets

`TMap` finds a value by its key. `TSet` holds each value one time. Neither has an order.

```cpp
TMap<FString, int32> Scores;
Scores.Add("Ana", 120);

if (const int32* const Score = Scores.Find("Ana"))
{
    LLogLibrary::Info(LogGame, "Ana has {}.", *Score);
}

for (const auto& [Name, Score] : Scores)
{
    LLogLibrary::Info(LogGame, "{}: {}", Name, Score);
}
```

| Function | Effect |
| --- | --- |
| `Find(Key)` | A pointer to the value, or null |
| `FindRef(Key)` | A copy of the value, or a default value |
| `FindOrAdd(Key)` | The value, after it adds a default value if necessary |
| `Contains(Key)`, `Remove(Key)` | Look for a key, or remove it |

For a map that you search many times in each frame, use `TDenseMap` from `Core/Containers/Types/TDenseMap.h`. It has the same functions, but not `FindRef`. It finds a key much faster, because its pairs are side by side in memory.

CAUTION: When you add or remove a key, a `TDenseMap` can move its other values. Do not keep a pointer to a value.

A key type of your own needs `operator==` and a `GetTypeHash()` function.

## Strings

`FString` holds text in UTF-8. For words that players read, use `FText`: see [Localization](Localization.md#mark-a-text).

```cpp
const FString Line = FString::Format("{} has {} points", Name, Score);
const FString Time = FString::Format("{:.1f} s", Seconds);
```

| Function | Effect |
| --- | --- |
| `Len()`, `IsEmpty()` | The length in bytes, and if there is no text |
| `Contains`, `StartsWith`, `EndsWith` | Look for text |
| `Left(Count)`, `Right(Count)`, `Mid(Start)` | Copy a part |
| `Replace(From, To)` | Copy with other text in place of `From` |
| `Split(Delimiter)`, `FString::Join(Parts, Separator)` | Divide the text, or put it together |
| `ToUpper()`, `ToLower()`, `TrimStartAndEnd()` | Copy with a change |
| `ToInt32()`, `ToFloat()` | Read a number. The result is empty if the text is not a number |
| `ToBool()` | Read `true`, `1`, `on` or `yes`, and `false`, `0`, `off` or `no`, in any capitals. The result is empty for other text |

Text from Windows is UTF-8 too: `LSystemLibrary::GetEnvironmentValue()`, and the arguments that `FCommandLine::FromMain()` reads. If you call a function of Windows yourself, take the one that ends in `W`, and convert with `LWideTextLibrary::FromUtf8()` and `LWideTextLibrary::ToUtf8()`.

Use `FStringView` for a function parameter. It accepts an `FString` or text in quotes and does not copy it. Do not store it: the text must live longer than the view.

## A value that can be empty

`TOptional` holds a value or nothing.

```cpp
TOptional<int32> FindScore(FStringView Name);

if (const TOptional<int32> Score = FindScore("Ana"); Score.IsSet())
{
    Show(Score.GetValue());
}

const int32 ScoreOrZero = FindScore("Ana").Get(0);
```

To return nothing, write `return {};`.

## An operation that can fail

`TResult` holds a value or an error message. Functions that read files or load assets return it.

```cpp
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"

TResult<FString> ReadName(FStringView Path)
{
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(Path);
    ENGINE_RETURN_IF_ERROR(Text);
    if (Text->IsEmpty())
    {
        return MakeError("'{}' is empty.", Path);
    }
    return *Text;
}
```

`ENGINE_RETURN_IF_ERROR` gives the error to the caller and leaves the function. The caller examines the result:

```cpp
const TResult<FString> Name = ReadName("Name.txt");
if (Name.IsError())
{
    LLogLibrary::Error(LogGame, "{}", Name.GetError().Message);
    return;
}
Use(Name.GetValue());
```

A function with no value to return uses `TResult<void>` and ends with `return {};`. The compiler warns you if you ignore a result.

## Pointers

A smart pointer destroys its object when nothing needs it.

| Type | Use | Make it with |
| --- | --- | --- |
| `TUniquePtr<T>` | One owner | `MakeUnique<T>(...)` |
| `TSharedPtr<T>` | Many owners | `MakeShared<T>(...)` |
| `TWeakPtr<T>` | Refers to a shared object but does not own it | A `TSharedPtr` |
| `T*` | Refers to an object that other code owns | |

```cpp
TUniquePtr<FPathFinder> Finder = MakeUnique<FPathFinder>();
Finder->FindPath(Start, End);

TWeakPtr<FMap> Weak = SharedMap;
if (const TSharedPtr<FMap> Map = Weak.Pin(); Map.IsValid())
{
    Map->Draw();
}
```

Use `MoveTemp` to give a unique pointer to a new owner. To refer to an entity, use an `FEntity`. See [World](World.md).

## Functions and events

`TFunction` holds a function or a lambda:

```cpp
TFunction<int32(int32)> Double = [](int32 Value) { return Value * 2; };
const int32 Four = Double(2);
```

`TBehaviorEvent` is a list of behavior functions that run when something occurs. The engine uses it for collisions, and you can add one to a component of your own:

```cpp
#include "World/Types/TBehaviorEvent.h"

// In the header, in your component
TBehaviorEvent<int32> OnDamaged;

// In the OnStart of a behavior
Health.OnDamaged.Add(this, &BHealthBarBehavior::Show);

// When the damage occurs
Health.OnDamaged.Broadcast(World, 10);
```

When a behavior goes away, the event removes its function.

## Math

X is forward, Y is right and Z is up. One unit is 1 cm.

```cpp
const FVector ToTarget = Target - Location;
const float Distance = ToTarget.Length();
const FVector Direction = ToTarget.GetSafeNormal();
const FQuat Turn = FQuat::FromAxisAngle(FVector::Up(), LMathLibrary::DegreesToRadians(90.0f));
```

| Type | Use |
| --- | --- |
| `FVector`, `FVector2` | A point, a direction or a size |
| `FQuat` | A rotation that code uses |
| `FRotator` | A rotation for people: `Roll`, `Pitch` and `Yaw` in degrees |
| `FTransform` | A `Location`, a `Rotation` and a `Scale` |
| `FColor` | A color of the UI or a sprite, such as `FColor::FromHex(0xFF8000)` |
| `FLinearColor` | A color that the renderer calculates with, in `Core/Math/Types/FLinearColor.h` |
| `LMathLibrary` | `Clamp`, `Lerp`, `Min`, `Max`, `Abs`, `Sin`, `RoundToInt` and more |
| `LEasingLibrary` | Curves for smooth animation, in `Core/Math/Libraries/LEasingLibrary.h` |
| `FRandomStream` | Random numbers. The same seed always gives the same numbers |

`LMathLibrary` gives the same bits on every computer, so the same seed and the same input give the same game. Use `LMathLibrary::Sin` and not `std::sin` in a game: each system library rounds its own way.

Angles in `LMathLibrary` and `FQuat` are in radians. Use `LMathLibrary::DegreesToRadians`.

```cpp
FRandomStream Random(42);
const float Size = Random.FloatInRange(0.5f, 2.0f);
const bool bLucky = Random.Chance(0.1f);
```

## Files and paths

```cpp
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"

const FString Path = LPathLibrary::Combine(Folder, "Notes.txt");
const TResult<void> Written = LFileSystemLibrary::WriteTextFile(Path, "Hello");
```

| Function of `LFileSystemLibrary` | Effect |
| --- | --- |
| `ReadTextFile`, `WriteTextFile` | Read or write text |
| `AppendTextFile` | Add text at the end of a file |
| `ReadTextFiles(Paths, Jobs)` | Read many files on the worker threads |
| `GetChangeStamps(Paths, Jobs)` | Find out which of many files changed, without reading them |
| `ReadBinaryFile`, `WriteBinaryFile` | Read or write bytes |
| `Exists`, `IsFile`, `IsDirectory` | Examine a path |
| `ListFiles(Directory, bRecursive)` | List the files in a folder |
| `CreateDirectories`, `CopyFile`, `Move`, `DeleteFile` | Change files and folders |

| Function of `LPathLibrary` | Result for `Art/Ship.png` |
| --- | --- |
| `GetFileName` | `Ship.png` |
| `GetBaseFileName` | `Ship` |
| `GetDirectory` | `Art` |
| `IsSame(Path, "art/ship.png")` | `true`. Capitals do not count, as on Windows |
| `IsInside(Path, "Art")` | `true` |

Use `/` in paths on all systems. To read data in the TOML format, use `FTomlNode`, in `Core/Toml/Types/FTomlNode.h`. For files of your game, use [assets](Assets.md) and [save games](SaveGames.md).

## Logging

Make a category for your game, and write messages to it:

```cpp
inline constexpr FLogCategory LogGame("Game");

LLogLibrary::Info(LogGame, "Found {} coins.", Count);
```

```text
[   1.234] Game: Found 3 coins.
```

| Function | Use for |
| --- | --- |
| `LLogLibrary::Verbose` | Details. They are hidden unless you use `-Verbose` or `log.Level` |
| `LLogLibrary::Info` | Normal events |
| `LLogLibrary::Warning` | A problem that the game can continue from |
| `LLogLibrary::Error` | A failure |

## Checks

A check stops the program when your code has a mistake, and shows the file and the line:

```cpp
ENGINE_CHECK(Target != nullptr);
ENGINE_CHECKF(Count > 0, "Count must be above 0, not {}.", Count);
```

In a debugger, the program stops on the line of the check. A `Debug` build also shows the values that made it fail.

Use checks only for mistakes in code. For a missing file or bad input, use `TResult`.

CAUTION: Shipping builds do not run checks. Do not put code in a check that the game needs.

## Source

| Folder | Contents |
| --- | --- |
| `Containers` | `TArray`, `TMap`, `TSet` and others |
| `Strings` | `FString` and `FStringView` |
| `Templates` | `TOptional`, smart pointers and `TFunction` |
| `Misc` | `TResult`, checks and `FGuid` |
| `Math`, `FileSystem`, `Logging`, `Toml` | The types with these names |

They are in `Engine/Source/Engine/Core/Public`. `TBehaviorEvent` is in `Engine/Source/Engine/World`.
