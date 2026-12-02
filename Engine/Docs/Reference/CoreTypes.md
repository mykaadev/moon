# Core Types

The engine gives you its own types for everything everyday code needs: containers, strings, optional values, ownership, callbacks and results. Engine headers use only these in their public functions, so game code never needs `std::`.

Include everything at once with:

```cpp
#include "CoreMinimal.h"
```

## Why the engine has its own types

- **One vocabulary.** The same names and method style everywhere: `Num()`, `Add()`, `IsEmpty()`, `IsSet()`.
- **Checked in development.** Out-of-range indices, empty optionals and null pointers stop the program with the file and line, in Debug and Development builds. Shipping builds skip the [checks](CoreUtilities.md#checks-bugs-in-the-code) ([build configurations](BuildSystem.md#build-configurations)).
- **Game-friendly defaults.** Sizes and indices are `int32`, so loops and arithmetic never mix signed and unsigned numbers.

Under the hood, each type wraps the matching standard-library type, so it is as fast and as well tested. You may still use `std::` in your own code when you need something the engine does not offer.

## Numbers

| Type | Size |
| --- | --- |
| `int8`, `int16`, `int32`, `int64` | signed, 1 to 8 bytes |
| `uint8`, `uint16`, `uint32`, `uint64` | unsigned, 1 to 8 bytes |

`IndexNone` (`-1`) is what search functions return when nothing was found.

## Containers

### `TArray<T>`: a resizable list

```cpp
TArray<int32> Scores = {10, 20};
Scores.Add(30);                          // returns the new index
Scores.Emplace(40);                      // builds the element in place, returns it
int32 First = Scores[0];                 // checked index
for (int32 Score : Scores) { ... }

Scores.Contains(20);                     // true
Scores.Find(20);                         // 1, or IndexNone
Scores.RemoveAt(0);                      // keeps order
Scores.RemoveAtSwap(0);                  // faster, changes order
Scores.Remove(30);                       // removes all equal elements, returns how many
Scores.RemoveAll([](int32 S) { return S < 15; });
Scores.Sort();
Scores.Sort([](int32 A, int32 B) { return A > B; });
```

| Method | Does |
| --- | --- |
| `Num()`, `IsEmpty()`, `IsValidIndex(i)` | size queries |
| `Add`, `Emplace`, `AddUnique`, `Insert(Item, Index)`, `Append(Other)` | add |
| `RemoveAt`, `RemoveAtSwap`, `Remove`, `RemoveAll(Pred)`, `Pop()`, `Clear()` | remove |
| `Find`, `IndexOfByPredicate`, `FindByPredicate`, `Contains`, `ContainsByPredicate` | search |
| `First()`, `Last()`, `GetData()` | access |
| `Reserve(n)`, `SetNum(n)` | capacity and size |
| `Sort()`, `Sort(Less)`, `StableSort(Less)` | order |
| `==` | the same elements in the same order. It exists only when the elements can be compared with `==` |

`TArray<bool>` is not allowed (the standard library stores bools as bits, which breaks references). Use `TArray<uint8>` or a struct.

### `TStaticArray<T, N>`: fixed size, no heap

```cpp
TStaticArray<float, 4> Weights;    // all zero
Weights.Fill(0.25f);
Weights[3] = 1.0f;                 // checked index
```

### `TArrayView<T>`: a view of someone else's elements

Pass arrays to functions without copying:

```cpp
float Sum(TArrayView<const float> Values);
Sum(MyArray);                       // a TArray, a TStaticArray, or (pointer, count)
```

A view also takes a built-in array, such as a table of constants: `static constexpr FStringView Modes[] = {"Lit", "Unlit"};` passes as a `TArrayView<const FStringView>`. The elements must outlive the view. `Slice(Start, Count)` gives part of it.

### `TMap<K, V>`: look up values by key

```cpp
TMap<FString, int32> Ages;
Ages.Add("Alice", 30);                         // adds or replaces
if (int32* Age = Ages.Find("Alice")) { ... }   // null when missing
int32 Bob = Ages.FindRef("Bob");               // copy, or 0 when missing
Ages.FindOrAdd("Carol") += 1;                  // adds a default value if missing
int32& Known = Ages.FindChecked("Alice");      // checked: the key must exist
Ages.Remove("Alice");
for (const auto& [Name, Age] : Ages) { ... }
```

Iteration order is unspecified.

### `TSet<T>`: unique values

```cpp
TSet<FString> Visited;
Visited.Add("Start");               // false if it was already there
Visited.Contains("Start");
TArray<FString> All = Visited.ToArray();
```

### Your own types as keys

A key type needs `operator==` and a hash. Engine types such as `FString`, [`FGuid`](CoreUtilities.md#guids-fguid) and [`FAssetId`](Assets.md#asset-ids-fassetid) are keys already. For your own type, add a `GetTypeHash()` member:

```cpp
struct FCell
{
    int32 X = 0;
    int32 Y = 0;

    bool operator==(const FCell&) const = default;
    uint64 GetTypeHash() const { return HashCombine(X, Y); }
};

TMap<FCell, FString> Labels;
```

## Strings

### `FString`: owned text

UTF-8 text. Lengths and indices count bytes.

```cpp
FString Name = "Alice";
FString Line = FString::Format("{} has {} points", Name, Score);   // checked at compile time
Line += "!";
const char* ForCApis = Line.GetCStr();
```

| Group | Methods |
| --- | --- |
| size | `Len()`, `IsEmpty()`, `Clear()` |
| compare | `==`, `<`, `Equals(Other, ECaseSensitivity::Insensitive)` |
| search | `StartsWith`, `EndsWith`, `Contains`, `Find`, `FindLast` (all take an optional case sensitivity) |
| pieces | `Left(n)`, `Right(n)`, `Mid(Start, n)`, `LeftChop(n)`, `RightChop(n)`, `TrimStartAndEnd()` |
| change | `Append`, `+=`, `+`, `Replace(From, To)`, `ToUpper()`, `ToLower()` |
| split and join | `Split(",")`, `Split(",", true)` drops empty parts, `FString::Join(Parts, ", ")` |
| numbers | `ToInt64()`, `ToDouble()` return a `TOptional` (empty when the text is not a number) |

### `FStringView`: text you do not own

Cheap to pass by value. Use it for function parameters that only read text; it accepts literals and `FString`s alike:

```cpp
void Greet(FStringView Name);
Greet("World");
Greet(PlayerName);
```

The text must outlive the view, and it does not always end with a null character. Convert with `FString(View)` when you need to keep it.

### Format strings

`FString::Format`, [`FLog::*`](CoreUtilities.md#logging) and [`MakeError`](CoreUtilities.md#results-things-that-can-go-wrong-at-run-time) use `{}` placeholders:

| Placeholder | Output |
| --- | --- |
| `{}` | the value |
| `{:.2f}` | float with 2 decimals |
| `{:5}` | padded to width 5 |
| `{:08x}` | hex, 8 digits, zero-padded |
| `{{` and `}}` | literal braces |

Engine types (`FString`, `FStringView`, `FGuid`, `FAssetId`, and the [math types](CoreUtilities.md#math) `FVector`, `FVector2`, `FRotator`, `FColor`) can be formatted directly. Too few arguments, or a placeholder that does not fit its argument, is a compile error; extra arguments are ignored.

## Optional values: `TOptional<T>`

```cpp
TOptional<int32> FindLevel(FStringView Name);

TOptional<int32> Level = FindLevel("Forest");
if (Level.IsSet()) { Load(Level.GetValue()); }   // GetValue is checked
int32 LevelOrZero = Level.Get(0);
```

Return `{}` to mean "no value".

## Ownership

### `TUniquePtr<T>`: one owner

```cpp
TUniquePtr<MEnemy> Enemy = MakeUnique<MEnemy>(SpawnPoint);
Enemy->Update(DeltaTime);
TUniquePtr<MEnemy> Other = MoveTemp(Enemy);   // Enemy is now empty
Enemy.IsValid();                               // false
```

The object is destroyed with its last owner. `TUniquePtr<Derived>` converts to `TUniquePtr<Base>`. This is the default way to own heap objects.

### `TSharedPtr<T>` and `TWeakPtr<T>`: shared ownership

```cpp
TSharedPtr<MTexture> Texture = MakeShared<MTexture>(Size);
TSharedPtr<MTexture> Also = Texture;          // two owners
TWeakPtr<MTexture> Cache = Texture;           // does not keep it alive
if (TSharedPtr<MTexture> Alive = Cache.Pin()) { ... }
```

Use shared ownership only when several parts of the code really co-own something.

A `TUniquePtr` converts to a `TSharedPtr` when ownership becomes shared: `TSharedPtr<MTexture> Shared(MoveTemp(Unique));`. The [asset manager](EngineModule.md#massetmanager) does this: the renderer creates each texture with one owner, and the asset manager shares it.

### `MoveTemp`, `Forward`, `Swap`

`MoveTemp(X)` lets X's contents be taken instead of copied. `Forward<T>(X)` is for templates that pass arguments on. `Swap(A, B)` exchanges two values.

## Callbacks: `TFunction<Signature>`

```cpp
TFunction<int32(int32, int32)> Combine = [](int32 A, int32 B) { return A + B; };
int32 Sum = Combine(2, 3);
if (OnDeath.IsSet()) { OnDeath(); }            // calling an empty one is a checked error
```

## Results: `TResult<T>`

For operations that can fail: it holds a value or an error message. [Results](CoreUtilities.md#results-things-that-can-go-wrong-at-run-time) shows how to return and pass on errors, and [guide 3](../Guides/03-WritingGameCode.md#when-something-goes-wrong) shows when to use a result instead of a check.

## How to choose

| You need | Use |
| --- | --- |
| a list | `TArray` |
| a list whose size never changes | `TStaticArray` |
| to pass a list to a function | `TArrayView<const T>` |
| lookup by key | `TMap` |
| "have I seen this?" | `TSet` |
| text you keep | `FString` |
| text a function only reads | `FStringView` |
| maybe a value | `TOptional` |
| a value or an error | `TResult` |
| to own a heap object | `TUniquePtr` |
| to co-own a heap object | `TSharedPtr` |
| to store a callback | `TFunction` |
