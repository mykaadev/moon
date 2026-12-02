# Core Utilities

Services from the Core module that most code uses: logging, error handling, files, identifiers, the command line, threading and math.

## Logging

```cpp
static constexpr FLogCategory LogInventory{"Inventory"};   // at the top of a .cpp

FLog::Verbose(LogInventory, "Checking slot {}.", Slot);
FLog::Info(LogInventory, "Picked up {}.", ItemName);
FLog::Warning(LogInventory, "Bag is full ({} items).", Count);
FLog::Error(LogInventory, "Unknown item '{}'.", Id);
```

Output:

```text
[   1.234] Inventory: Picked up Sword.
[   1.240] Inventory: Warning: Bag is full (20 items).
```

The `{}` placeholders are [format strings](CoreTypes.md#format-strings). A message is a sentence and ends with a period ([Coding Standard](CodingStandard.md#errors-checks-and-logs)). [Guide 3](../Guides/03-WritingGameCode.md#logging) uses logging in a game.

- The number is seconds since the first log line.
- Info and Verbose go to standard output; Warning and Error to standard error.
- Verbose is hidden unless the program runs with `-Verbose` or `-log.Level=Verbose` (the [setting](Settings.md#the-engines-settings) `log.Level` can also be set in a settings file).
- Logging is safe from any thread.
- A category shared by several files goes in a header as `inline constexpr FLogCategory LogX{"X"};`.
- To receive every written line, for example to show the log in a panel, derive from `ILogListener`, implement `OnLogLine(const FLogLine&)`, and register with `FLog::AddListener(Listener)`; call `FLog::RemoveListener` before the listener is destroyed. Lines arrive on the thread that logs them, while the log is locked: keep the work short, guard shared data, and never write to the log or add or remove a listener from `OnLogLine`, or the thread waits on itself forever. The engine's Log panel works this way.

## Profiling: `FTrace`

Time regions of code and record values, for the Insights panel and the Insights viewer. The macros compile out of Shipping builds:

```cpp
void MPhysics::Step()
{
    ENGINE_TRACE_SCOPE("Physics.Step");                  // times the rest of this scope
    ENGINE_TRACE_COUNTER("Physics.Bodies", Bodies.Num());
}
```

- Names must be string literals; the macros refuse anything else. Use `Area.Name` names, such as `Physics.Step` or `MoonMiner.DrawWorld`.
- Zones nest: a scope inside another scope is drawn one row lower, and its time counts as the parent's child time.
- The application marks frames (`ENGINE_TRACE_FRAME()`) and records its own zones; game code only adds scopes and counters.
- `FTrace` keeps the last 600 frames. `SetRecording(false)` freezes them, `ReadFrames(Visitor)` reads them, and `FTrace::ComputeTimers(Frame)` sums the time per zone name: count, inclusive, exclusive (without child zones) and maximum.
- `MTraceRecording` copies frames out of the trace with names of its own, so they outlive it: `MTraceRecording::Capture()` takes the kept frames, `Save(Path)` writes an `.mtrace` file (binary: the names, then each frame's zones and counters), `MTraceRecording::Open(Path)` reads one back, and `ExportChromeTrace(Path)` writes the JSON that `chrome://tracing` and [Perfetto](https://ui.perfetto.dev) open: frames and zones as complete events in microseconds, counters as counter events. A damaged or foreign file fails with the reason.
- Any thread can record; the thread that marks frames is thread 0.



## Errors and checks

Two different tools for two different problems.

### Checks: bugs in the code

```cpp
ENGINE_CHECK(Index >= 0);
ENGINE_CHECKF(Health <= MaxHealth, "Health {} is above the maximum {}.", Health, MaxHealth);
```

A failed check logs the expression, file and line, then stops the program; a debugger stops right on it. Checks run in Debug and Development and are **compiled out of Shipping** ([build configurations](BuildSystem.md#build-configurations)). The expression is not evaluated there, so never put work with side effects inside a check.

The engine's own types use checks for misuse: an out-of-range [`TArray`](CoreTypes.md#tarrayt-a-resizable-list) index, `GetValue()` on an empty [`TOptional`](CoreTypes.md#optional-values-toptionalt), dereferencing an empty [`TUniquePtr`](CoreTypes.md#tuniqueptrt-one-owner).

### Results: things that can go wrong at run time

Missing files, bad input, a device that will not start. These are normal situations, so they are returned as a [`TResult`](CoreTypes.md#results-tresultt), not checked:

```cpp
TResult<FLevel> LoadLevel(FStringView Path)
{
    TResult<FString> Text = FFileSystem::ReadTextFile(Path);
    if (Text.IsError())
    {
        return Text.GetError();                       // pass the error on
    }
    if (Text->IsEmpty())
    {
        return MakeError("'{}' is empty.", Path);     // a new error
    }
    return ParseLevel(Text.GetValue());               // success
}
```

| Method | Does |
| --- | --- |
| `IsOk()`, `IsError()`, `if (Result)` | which one it holds |
| `GetValue()`, `*Result`, `Result->` | the value (checked) |
| `StealValue()` | moves the value out, for example a `TUniquePtr` |
| `GetError().Message` | the error text (checked) |

`TResult<void>` is for operations that return nothing on success: `return {};` means success.

Ignoring a returned `TResult` is a compiler warning. When you really mean to ignore it, write `(void)Function();`.

**Rule of thumb:** would a perfect program ever hit this? No → check. Yes → result.

## Files and paths

### `FPath`: path text

Pure text operations; nothing touches the disk. Paths use `/` on every platform.

| Call | Result |
| --- | --- |
| `FPath::Combine("Content", "Maps")` | `Content/Maps` |
| `FPath::GetFileName("Content/Maps/Main.scene")` | `Main.scene` |
| `FPath::GetBaseFileName("Content/Maps/Main.scene")` | `Main` |
| `FPath::GetExtension("Content/Maps/Main.scene")` | `scene` |
| `FPath::GetDirectory("Content/Maps/Main.scene")` | `Content/Maps` |
| `FPath::Normalize("Content/./Maps/../Textures/")` | `Content/Textures` |
| `FPath::IsAbsolute(Path)`, `FPath::MakeAbsolute(Path)` | absolute paths |

When the right side of `Combine` is absolute, it wins: `Combine("A", "/B")` is `/B`.

### `FFileSystem`: the disk

| Call | Returns |
| --- | --- |
| `Exists`, `IsFile`, `IsDirectory`, `IsDirectoryEmpty` | `bool` |
| `ReadTextFile(Path)` | `TResult<FString>` |
| `ReadBinaryFile(Path)` | `TResult<TArray<uint8>>`, for images, fonts and other non-text files |
| `WriteTextFile(Path, Text)` | `TResult<void>`; writes to a temporary file, then swaps it in, so a crash never leaves half a file |
| `WriteBinaryFile(Path, Bytes)` | `TResult<void>`; the same for bytes, such as a generated sound or image |
| `CreateDirectories(Path)` | `TResult<void>`; creates missing parents, succeeds if it exists |
| `CopyFile(From, To)` | `TResult<void>`; replaces the destination |
| `DeleteDirectoryRecursively(Path)` | `TResult<void>`; succeeds if it does not exist |
| `ListFiles(Directory, bRecursive)` | `TResult<TArray<FString>>`, sorted paths, each starting with `Directory` |
| `ListDirectories(Directory)` | `TResult<TArray<FString>>`, sorted paths, each starting with `Directory` |
| `GetChangeStamp(Path)` | `TOptional<uint64>`: the file's modification time and size in one number; two stamps differ when the file changed between them |
| `GetCurrentDirectory()`, `GetTempDirectory()` | `FString` |

Paths are UTF-8, so non-English file names work on every platform.

### `MFileWatcher`: changes on the disk

```cpp
TResult<TUniquePtr<MFileWatcher>> Watcher = MFileWatcher::Create(ContentDirectory);
for (const FFileChange& Change : Watcher.GetValue()->Poll())   // once a frame
{
    // Change.Path, and Change.Change: EFileChange::Added, Modified or Removed
}
```

A watcher watches a folder and every folder under it, including folders made later. `Poll` returns the changes since the last call, one per file: a file that came and went between two polls is not reported, and one that came and was then written is Added. On Linux the system reports changes (inotify), so they show at the next poll; elsewhere the watcher compares [change stamps](#ffilesystem-the-disk) at most once a second, and `Create(Directory, true)` makes it do so everywhere, as the tests do. `UsesSystemEvents()` says which. The [asset manager](EngineModule.md#massetmanager) watches the content folder with one.

## Writing TOML: `FTomlWriter`

Every TOML file the engine writes by hand (`.meta` files, `.project` files, settings layers, layouts, the Launcher's settings) goes through one writer, so they all read the same and stay valid. Reflected structs are written by [property text](Reflection.md#saving-as-text), which quotes through the same writer.

```cpp
FString Text = FTomlWriter::Table("Project", true);
Text += FTomlWriter::Line("Name", FTomlWriter::String(Descriptor.Name));
Text += FTomlWriter::Line("Recent", FTomlWriter::Strings(RecentFiles));
```

| Call | Writes |
| --- | --- |
| `Table(Name, bFirst)` | `[Name]`, with a blank line before it unless it is the first |
| `Line(Key, Value)` | `Key = Value`, with the key quoted only when it needs it |
| `String(Text)`, `Integer(Value)`, `Bool(bValue)`, `Strings(Values)` | values: strings in double quotes with escapes, numbers, `true` or `false`, and arrays of strings |

## Writing JSON: `FJsonWriter`

JSON for tools and agents (the [CLI](CLI.md)'s `-Json` results and trace exports, and later the test reporter and the MCP adapter) is written on one line by one writer. Values are written first, then put into arrays and objects:

```cpp
const TArray<FJsonField> Fields = {{"command", FJsonWriter::String(Line)}, {"ok", FJsonWriter::Bool(bOk)}};
const FString Json = FJsonWriter::Object(Fields);
```

`String` escapes quotes, backslashes and every control character; `Number` writes the shortest text that reads back the same, and `null` for a value JSON cannot hold. A JSON reader comes with the MCP adapter.

## GUIDs: `FGuid`

128-bit identifiers that are unique without any central registry. Used for [project ids](ProjectsAndLauncher.md#the-project-file), [asset ids](Assets.md#asset-ids-fassetid) and entity ids (`FEntityId`).

```cpp
const FGuid Id = FGuid::NewGuid();                     // random
const FString Text = Id.ToString();                    // "d477ab66-4a2a-49ed-8311-c837cbdae3e1"
const TOptional<FGuid> Parsed = FGuid::Parse(Text);    // empty if the text is malformed
Id.IsValid();                                          // false only for the all-zero GUID
```

`FGuid` can be a `TMap`/`TSet` key and can be logged directly.

## Command line: `MCommandLine`

```cpp
const MCommandLine CommandLine = MCommandLine::Parse(ArgumentCount, Arguments);
CommandLine.HasFlag("Verbose");                          // -Verbose
TOptional<FString> Map = CommandLine.GetValue("Map");    // -Map=Forest
TOptional<int64> Seed = CommandLine.GetInt("Seed");      // -Seed=42
TArray<FString> Names = CommandLine.GetNames();          // every argument's name, in order
```

Names are case-insensitive; `-Name` and `--Name` both work; a later `-Name=Value` overrides an earlier one.

A game does not parse the command line itself: it reads its own options with `Application.GetCommandLine()` ([guide 3](../Guides/03-WritingGameCode.md#useful-command-line-options)). The [options every application understands](EngineModule.md#command-line-options-every-application-understands) are handled before the game starts.

## Threading

```cpp
MMutex QueueMutex;
{
    MScopeLock Lock(QueueMutex);      // locked until the end of the scope
    Queue.Add(Item);
}

TAtomic<bool> bStopRequested = false; // safe to read and write from several threads
bStopRequested = true;
```

Gameplay runs on the main thread; these guard the places where other threads meet it: logging, callbacks such as [file dialogs](EngineModule.md#mfiledialog-native-file-and-folder-pickers), and jobs.

### Jobs: `MJobSystem`

Work that splits into independent items runs on worker threads. The application owns one job system (`Application.GetJobs()`), with one worker per core but one, at most 8; physics and texture loading use it.

```cpp
// Every item once, in batches of at least 64 (the last may be smaller), on every thread; returns when all are done
Jobs.ParallelFor(Rocks.Num(), 64, [&Rocks](int32 Begin, int32 End, int32 WorkerIndex)
{
    for (int32 Index = Begin; Index < End; ++Index) { Rocks[Index].Update(); }
});

// Started now, waited on later; the waiting thread takes batches too
const FJobHandle Job = Jobs.Start(Count, 16, Work);
DoSomethingElse();
Jobs.Wait(Job);
```

| Call | Does |
| --- | --- |
| `MJobSystem(WorkerCount)` | a job system with that many workers; 0 runs every job at once, on the calling thread |
| `Start(Count, MinBatch, Work)`, `Wait(Job)` | starts a job and returns at once; waits until it is done, running batches meanwhile |
| `ParallelFor(Count, MinBatch, Work)` | `Start` and `Wait` in one |
| `GetCurrentWorkerIndex()` | 0 on threads that are not workers, 1 to `GetWorkerCount()` on the workers; `Work` gets the same number, so it can keep data per thread without locks |

A job's work must touch only its own items, or data it locks. The rules that keep threads apart are in [Threads](Architecture.md#threads): gameplay stays on the main thread, and its results never depend on the number of workers.

## Math

| Type | Use |
| --- | --- |
| `FMath` | `Clamp`, `Min`, `Max`, `Abs`, `Lerp`, `IsNearlyEqual`, `IsNearlyZero`, `Sqrt`, `Sin`, `Cos`, `Atan2`, `Exp`, `Floor`, `DegreesToRadians`, `RadiansToDegrees`, `Pi` |
| `FVector2` | 2D vector: screen positions and sizes, and 2D world positions |
| `MRandomStream` | seeded random numbers: the same seed gives the same numbers on every platform |
| `FVector` | 3D vector in world space |
| `FRotator` | a rotation as people write it: `Pitch`, `Yaw`, `Roll` in degrees (Roll about X, Pitch about Y, Yaw about Z, applied in that order); `ToQuat()`, `GetForward()`, `NormalizeAxis` |
| `FQuat` | a rotation for runtime code: `FromAxisAngle`, `*` (applies the right one first), `RotateVector`, `Inverse`, `Slerp`, `ToRotator()` |
| `FTransform` | location, rotation and scale: `TransformPosition`, `Local * Parent` gives the world transform, `GetRelativeTo`, `Blend` |
| `FEasing`, `EEase` | the standard easing curves, for tweens and animation ([easing](#easing-feasing)) |
| `FCurve` | a value that changes over a range, set by people: keys of time and value joined by constant, linear or cubic segments ([curves](#fcurve)) |
| `FColor` | 8-bit RGBA color: `FromHex(0x86A9F4)` reads colors as design documents write them; `FromHsv(Hue, Saturation, Value)` makes heat colors; `WithAlpha`, `Lerp`; `GetContrastRatio(A, B)` gives the WCAG contrast (text needs 4.5) |

Vectors support `+ - * /`, `DotProduct`, `Length`, `GetSafeNormal()` (zero for a zero vector instead of dividing by zero), `Equals(Other, Tolerance)`. `FVector2` also has `Distance`, `DistanceSquared`, and angles: `FromAngle(Radians)` (a unit vector), `GetAngle()` and `Rotated(Radians)`. Angles turn counterclockwise from +X when Y points up, as in the 2D world.

### `MRandomStream`

```cpp
MRandomStream Random(Seed);
const float Speed = Random.FloatInRange(300.0f, 550.0f);   // Min <= value < Max
const int32 Size = Random.IntInRange(0, 2);                // 0, 1 or 2: both ends included
if (Random.Chance(0.15f)) { ... }                          // true 15% of the time
Random.Reset();                                            // replay from the seed
```

It uses SplitMix64, a small, fast generator with a fixed definition, so a saved seed replays the same level, run or test on every compiler. Use one stream for each thing that must replay on its own, such as one per level. It is not for security.

### Easing: `FEasing`

`FEasing::Apply(EEase::OutBack, Alpha)` shapes a change: it takes the time's progress from 0 to 1 and gives the change's progress, 0 at the start and 1 at the end. `EEase` has `Linear` and the usual families, each as In (starts slow), Out (ends slow) and InOut: Quad, Cubic, Sine, Expo and Back (overshoots), plus InElastic, OutElastic, InBounce and OutBounce. They are the standard easing curves, written from their math. [Tweens](World.md#tweens-mtweens) use them.

### `FCurve`

```cpp
FCurve Thrust = FCurve::MakeLine(0.0f, 1.0f, 800.0f, 0.25f);   // 1 at speed 0, down to 0.25 at 800
const float Strength = Thrust.Evaluate(Speed);                   // flat beyond the ends
Thrust.AddKey(400.0f, 0.9f);                                     // in order; cubic, with smooth slopes
```

A curve is a list of `FCurveKey`s sorted by `Time`, each with a `Value`, the slopes it arrives and leaves with, and the `ECurveMode` of the segment after it: `Constant` keeps the value, `Linear` draws a line, `Cubic` a smooth curve shaped by the slopes (Hermite). Before the first key the curve holds the first value, after the last the last; without keys it is 0. `MoveKey` and `RemoveKey` keep the keys in order, `SmoothKey` gives a key its neighbours' slope, and `GetRange` the keys' extent. As a [reflected property](Reflection.md#what-a-property-may-hold) it shows as a small graph in Details that opens the curve editor, and saves as one line of text, such as `"0 1 0 0 linear; 800 0.25 0 0 cubic"`: time, value, the two slopes and the mode for each key. `AddKey` makes a `Cubic` key unless it is given a mode; `MakeLine` gives both of its keys the line's slope.

**2D world space:** +X right, +Y up, one unit is one centimeter. [`FCamera2D`](EngineModule.md#fcamera2d) maps it to the screen.

**3D world space:** left-handed, +X forward, +Y right, +Z up, one unit is one centimeter. `FVector::CrossProduct(FVector::Forward(), FVector::Right()) == FVector::Up()`. A positive yaw turns forward toward right, a positive pitch turns it up, and a positive roll tilts the right side down. The [world](World.md#drawing-sprites-and-cameras) maps the top-down 2D plane onto this space.

`FMath::Clamp` and friends take three arguments of the same type: `FMath::Clamp(Value, 0.0f, 1.0f)`, not `FMath::Clamp(Value, 0, 1)` with a float value.
