# Coding Standard

Rules for all C++ and CMake in the engine and in each project. They keep the code easy to read, safe to change, and the same everywhere.

This page says how engine and game code looks and behaves. How the parts of the engine fit together is in [Build System](BuildSystem.md) and the other reference pages.

## Priorities

1. Correct behavior.
2. Small, reviewable changes.
3. Clear ownership and dependency direction.
4. Readable code over clever code.
5. Reusable systems in reusable modules.

## Language

- Use American spelling in identifiers, comments, logs, and docs: `Color`, `Behavior`, `Initialize`, `Optimize`.
- Write comments and docs in Simplified Technical English: short sentences, active voice, one instruction in each sentence.
- Use strict mode for errors, warnings, and logs.

## Code and Data

This rule has high priority.

- C++ holds the logic. Authored data holds the setup: tuning values, asset references, colors, sizes, layouts, sounds, and effects.
- Authored data is the prefab, entity, scene, and settings files. A person or an agent changes it through the editor's Details panel or a [command](Editor.md).
- A tuning value is an `MPROPERTY` with a default. Do not hard-code it in system code.
- Code refers to an asset with an `FAssetId` in an `MPROPERTY`, with `AssetType("Texture")` naming the kind it may hold. Code never contains a content path or a GUID literal.
- Use code for setup only when data cannot do it. Write the reason in a comment next to that code.

## No Temporary Tools

- Do not keep import scripts, generator scripts, one-off programs, or build helpers in the repository after they do their job.
- Run a temporary tool from a scratch location outside the repository. Delete it when the job is done. Keep only the result.
- A permanent tool is an authoring command or a program in `Programs/`. It has an owner module and tests.

## Naming

| Prefix | Use | Examples |
|---|---|---|
| `F` | Plain data (a struct of public fields), a small copyable value type, or a library of static functions | `FTransformComponent`, `FVector`, `FString`, `FGuid`, `FMath`, `FPath` |
| `M` | Any other class: one that keeps state and works on it, owns resources or has a lifecycle | `MApplication`, `MRenderer`, `MProcess`, `MCommandLine`, `MRandomStream`, `MMutex` |
| `S` | Class that builds UI: it draws widgets, panels, windows, dialogs or menus | `SUI`, `SUICanvas`, `SOutlinerPanel`, `SDeveloperConsole` |
| `T` | Template | `TArray`, `TOptional`, `TResult` |
| `E` | Enum, always `enum class` | `EKey`, `ELogLevel` |
| `I` | Abstract interface | `IAssetImporter` |
| `C` | Concept | `CHasTypeHash` |
| `b` | Boolean variable | `bIsVisible`, `bExitRequested` |

- Order of precedence: a template is `T`, an interface `I`, an enum `E`. A class that draws UI is `S`, and only such a class: a registry, a loader, the state behind the UI or a helper that computes is not `S`, even in the UI module. Otherwise plain data, value types and libraries of static functions are `F`, and every other class is `M`.
- A value type is small, copied freely, and compared by its value: math types, strings, ids, colors and handles (`FVector`, `FString`, `FAssetId`, `FEntityId`). Its functions work on the value itself, and never change anything outside it. A class whose functions change state it keeps for longer, such as a camera that moves, a random stream, a parsed command line, a lock, or an entity handle whose functions add and remove components, is not a value type: it is `M`, even when it is small.
- The data that UI classes use stays `F`: `FUIStyle`, `FUIColumn`, `FUILayout`, `FUIPanelDesc`. A class that draws and also owns other things, such as the Launcher's client, which owns its settings file and build tasks, keeps `M`; its drawing moves into an `S` class of its own, and its logic into a library ([Module layout](#module-layout)).
- Use PascalCase for types, functions, variables, parameters, constants, and enum values. Exceptions: `main`, and the functions that the standard library calls (`begin`, `end`, `format`, `parse`).
- Name a file after its main type, with the prefix: `FProjectDescriptor` goes in `Projects/Data/FProjectDescriptor.h`, `SProjectBrowser` in `SProjectBrowser.cpp`. One main type goes in each header. A few files have no main type and keep a plain name: program entry points (`GameProgram.cpp`, `LauncherMain.cpp`), test files (`StringTests.cpp`), umbrella headers (`CoreMinimal.h`), and headers that gather several small types of equal weight (`Components/Data/Components.h`, `UI/UITypes.h`, `Input/InputTypes.h`).
- End a template parameter name with `Type`: `ElementType`, `ArgTypes`, `PredicateType`.
- Use `In` for a parameter that would hide a member: `MApplication(const FApplicationDesc& InDesc) : Desc(InDesc)`. The build uses `-Wshadow`, so the compiler enforces this. Use `Out` for an output reference parameter.
- Name a function that returns `bool` as a question: `IsValid`, `HasFlag`, `CanJump`, `WasKeyPressed`.
- Name a command after its intent: `RequestExit`, `AddScore`, `StartMatch`. Do not use a raw setter such as `SetItems` for owned data.
- Use the semantic suffixes: `Component`, `System`, `Subsystem`, `Behavior`, `Module`, `Registry`, `Command`, `Event`, `Settings`, `Desc` (creation parameters), `Id`, `Ref`, `Handle`, `Importer`, `Task`.
- Name a log category `Log<Area>`.
- Name a macro in `UPPER_SNAKE_CASE` with the `ENGINE_` prefix: `ENGINE_CHECK`. Exceptions: a declaration that a project writes once (`IMPLEMENT_GAME`), and the reflection markers (`MSTRUCT`, `MPROPERTY`).
- Name the last enum value `Count` when code needs the number of values. Say in its comment that it is not a value.

## Formatting

- `.clang-format` at the repository root formats each `.h` and `.cpp` file. Run `clang-format -i` on your files before each commit. Do not discuss format in a review.
- Use 4 spaces for one indent level, no tabs, in C++, CMake, Python, and config files.
- Put each brace on its own line. Use braces for every `if`, `for`, and `while` body, also for one line.
- A lambda body also starts on its own line, also when the lambda is short. `clang-format` does this.
- Write one statement on each line.
- A short inline function in a class can stay on one line: `int32 Num() const { return Count; }`.
- Wrap a line by hand at about 120 characters. A continuation line gets 4 more spaces.
- Use `// clang-format off` and `// clang-format on` only around a table that is easier to read when aligned, such as a key map.

## Headers and Includes

- Start each header with `#pragma once`.
- Keep headers small. Use forward declarations whenever possible, inline at each place that uses the type. Do not write a separate `class MExample;` line.

```cpp
int32 Run(class MApplicationClient& Client);

TUniquePtr<class MRenderer> Renderer;

struct SDL_Window* Window = nullptr;
```

- Include a header by its path under `Public/`: `#include "Logging/Library/FLog.h"`.
- A header includes `CoreMinimal.h` for the Core types, and the exact header for each other type that it needs complete.
- A public header never includes a third-party header. Use an inline forward declaration (`struct SDL_Window*`) when a public function must pass a third-party type.
- Order the includes of a `.cpp` file in groups, with one blank line between groups: the matching header, engine and project headers, third-party headers, standard library headers. `clang-format` sorts each group.

## Header Organization

Functions come first, then variables. In the public functions, the factory and the constructor come first, then the destructor and the copy operations, then the overrides in the order of the base classes, from top to bottom, then the own functions. Remove each access section that has no declarations.

Write the `// Functions` and `// Variables` markers on the first access specifier of each group: `public: // Functions`, `private: // Variables`. A marker never stands on its own line, because `clang-format` indents a comment line to the member level.

```cpp
// Short description: what the class is, what it owns, the order of its calls
class MExampleGame final : public MApplicationClient
{
public: // Functions
    /** Constructor */
    MExampleGame();

    //~ Begin MApplicationClient
    void OnStart(class MApplication& Application) override;
    void OnFixedUpdate(class MApplication& Application, float FixedDeltaTime) override;
    void OnRender(class MRenderer& Renderer) override;
    //~ End MApplicationClient

    /** Adds Amount to the score and sends OnScoreChanged */
    void AddScore(int32 Amount);

private:
    /** Puts the score and the timer back to their start values */
    void Reset();

private: // Variables
    /** Player speed in pixels per second */
    static constexpr float Speed = 500.0f;

    /** Points in the current match */
    int32 Score = 0;
};
```

- Put `friend` declarations first in the private functions section. Write a comment that says why the friend is necessary.
- A struct with only data needs no `// Functions` and `// Variables` markers.

## Comments

- Give each new function and variable a descriptive `/** */` comment. Interface implementations and virtual overrides get no comment.
- A constructor comment is exactly `/** Constructor */`. Deleted copy and move operations get no comment.
- A code comment does not end with a period. In a comment with more than one sentence, only the last sentence has no period.
- A comment says what the code is for, or why it works this way. It does not repeat what the next line clearly does.
- A comment describes only the code that it is attached to. It never points to other files, the internals of other classes, documents, or plans ("see X.cpp", "filled in by Y", "will be replaced later"), because those references go stale. Put an explanation that crosses many files in `Engine/Docs`.
- The comment of a class says what it is and what it owns. The comment of a public engine type also shows a short use example, as `TArray`, `FLog`, and `MProcess` do.
- The comment of a public function says what it does, what it changes, and which event it sends.
- Log, error, and check messages are full sentences and end with a period. They are not code comments.

## Types

- Public headers use engine types, never `std` types: `TArray`, `TArrayView`, `TMap`, `TSet`, `FString`, `FStringView`, `TOptional`, `TResult`, `TUniquePtr`, `TSharedPtr`, `TFunction`, `TAtomic`, `MMutex`. Core wraps the `std` types, so only Core headers include them.
- A `.cpp` file can use a `std` type or function when the engine has no equivalent.
- Use `int32` for sizes and indices. Use the sized types (`int32`, `uint8`, `uint64`) for all integers, not `int` or `long`. Use plain `int` only where an outside API requires it, such as `main`.
- Use `float` for gameplay math and `double` for long time sums.
- A parameter that only reads text is an `FStringView`. A parameter that only reads a list is a `TArrayView<const T>`.
- Pass a small value type (`int32`, an enum, `FVector2`, `FColor`, `FStringView`) by value. Pass other types by `const&`.

## C++ Rules

- Use C++26 with GCC. Do not use C++ modules or `import std`.
- Prefer plain, readable code: classes, structs, engine containers, and smart pointers. Templates and compile-time tricks stay inside Core, where they are written once and documented.
- Engine and game code do not throw. Catch an exception from a third-party library at the boundary.
- No engine namespaces. No anonymous namespaces. A helper is a private static member of the class that the file implements.
- A helper with no owner class goes in an `F` class of static functions with a deleted constructor. Give it a name that is unique in the program, because two classes with the same name in different files break the One Definition Rule without an error.
- A file-private constant, such as a log category, is `static constexpr` at file scope.
- Never write `using namespace` in a header. The only engine namespace is the reflection specifier namespace inside Core.
- Write the type. Use `auto` only for an iterator, a lambda, or when the type is already on the same line.
- Mark each getter `const`. Mark a local `const` when it does not change.
- Mark a query and a factory `[[nodiscard]]`.
- Write `override` on each override, without `virtual`. Mark a class `final` when no class derives from it.
- Give each variable its default where you declare it: `int32 Score = 0;`. Reflection reads the defaults from there. Use the constructor initializer list only for values that come from constructor parameters.
- A class that owns a resource deletes its copy constructor and copy assignment.
- Use `static_cast`. Do not use a C-style cast. A `(void)` cast that discards a value is permitted.
- Name each capture of a lambda. Do not use `[&]` or `[=]` in a lambda that is stored.
- Use a macro only when a function or a template cannot do the job: it needs `__FILE__`, it must compile out, it declares code, or it returns from the caller.
- Prefer direct, obvious code over defensive clutter. Remove duplicated code when a clear shared helper exists.
- No mutable global state and no singleton managers. A system gets an explicit context. Accepted globals: logging, and libraries that are global by design (SDL, the ImGui context).
- Register modules and types explicitly. Do not use static objects that register themselves at startup, because the linker can drop them from static libraries.
- Text is UTF-8 everywhere.

## Ownership and Lifetime

- Each object has exactly one owner: a `TUniquePtr`, or a value in a container or in another object. Other code refers to it with a reference, a pointer, or a handle, and must not outlive the owner.
- Use a reference for an object that must exist, a pointer for an object that can be null, and a handle for an object with its own lifetime.
- A pointer member that borrows has a comment that names the owner.
- Use `TSharedPtr` only for real shared ownership, such as a loaded asset with many users.
- Use `MakeUnique`. Use `new` only in a static `Create` factory of a class with a private constructor.
- A creation that can fail is a static `Create` that returns `TResult<TUniquePtr<MExample>>`.
- A destructor releases resources (RAII), in the reverse order of creation.
- Only the owner writes its data. Other code calls a named command, reads a `const` getter, or listens to an event of the owner.
- An `M` class has no public mutable variable. An `F` struct and a component are plain data with public fields. The system that owns them writes them.
- Write every system so work can later run on other threads ([Core Types](CoreTypes.md)): data has one owner per frame, rendering reads a per-frame snapshot rather than the live world, and loading is a request that hands back a result. Gameplay stays on the main thread, and its results never depend on the number of threads.
- When many systems request one state (a hold, a pause, a lock, an input block), use a set of reasons on the owner: `AddHold(Reason)`, `RemoveHold(Reason)`. Never use one `bool` with a setter, because the last writer wins.
- An event carries the new value or the id. Bind to an event in `OnStart`. Unbind in `OnDestroy` or `OnShutdown`. Never bind in a constructor.
- A class comment says only what the class is and what it is for, in a few lines. It does not list what the class owns, writes, reads or uses, because such lists repeat the members and go stale. Each function and each variable has its own comment instead ([Comments](#comments)).

## Errors, Checks, and Logs

| Situation | Use |
|---|---|
| A programmer mistake: a state that a correct program never reaches, such as a bad index, a null that must not be null, or a call in the wrong state | `ENGINE_CHECK` or `ENGINE_CHECKF`. It stops the program in Debug and Development |
| A rule that breaks at runtime, and the code can recover. For example, the owner rejects a command | `FLog::Error`, then return or recover |
| A situation that can happen: bad input, a missing file, an invalid asset, a failing device, a platform call | Return a `TResult<T>` with `MakeError(...)`. The caller decides if it logs |
| An expected gameplay denial, optional data that is absent, a normal fallback | No error log. Use `FLog::Verbose` if necessary |

- A check expression has no side effects. Shipping does not compile it.
- Ignoring a returned `TResult` is a compiler warning. When you ignore it on purpose, write `(void)Call();`.
- Pass an error up unchanged with `ENGINE_RETURN_IF_ERROR(Result);` or `ENGINE_RETURN_IF_ERROR(Call());`, never with a hand-written `if (Result.IsError()) { return Result.GetError(); }`. Write the `if` only when you add to the message or recover. The call form drops a successful value on purpose; name the result when its value matters.
- Declare one `FLogCategory` for each area: `static constexpr FLogCategory LogSandbox{"Sandbox"};` at the top of the `.cpp` file. Use `inline constexpr` in a header when many files share it.
- A message is written for a person. It says what failed, names the file or item in quotes, and tells the reader what to do: `"Cannot open '{}'. Make sure that the file exists."`
- Debug tools, cheats, and debug panels are not in Shipping builds. Put them in `#if !ENGINE_BUILD_SHIPPING`.
- Editor and authoring code are not linked into Shipping. Do not use a runtime flag to remove them.

## Frame Loop

- `OnFixedUpdate` holds simulation that must be the same at each frame rate: movement, physics, timers.
- `OnUpdate` holds logic that follows real time: the camera, input feel, debug UI.
- `OnRender` only draws. It does not change game state.
- Do not poll in an update function for a change that the owner can send as an event.

## Data and Configuration

- Use typed data: enums, structs, settings, and reflected components.
- Use an `FGuid`, an `FAssetId`, an `FEntityId`, or an enum for identity. Use strings only for user-facing text and logs.
- Settings and authored data are read-only at runtime. Code that changes a setting at runtime is a bug.
- Game config stays in the project. Engine defaults stay in the engine module that owns them.
- Write the unit in the name or the comment of each number: centimeters, degrees, seconds, pixels.

## Code Placement

Classify each part of a change before you edit:

| Classification | Home |
|---|---|
| Game characters, locations, content, one-off behavior | A gameplay module of the project |
| Engine types, logging, checks, results, files, GUIDs, math, reflection, serialization primitives | `Core` |
| Worlds, entities, components, behaviors, subsystems, scenes, prefabs | `World` |
| Generic runtime: application loop, window, input, rendering, debug UI, platform services, asset loading, audio | `Engine`, or a new runtime module for a large feature with its own library, as `Physics2D` |
| Project descriptors and templates | `Projects` |
| Editable documents, commands, import, validation, cooking | `Authoring` |
| Program entry and application setup | `Programs/<Name>/` |
| An optional engine feature | A plugin, or an optional module |
| Unclear | Report the decision point and propose the smallest clean option |

- Engine code has no game names, no content paths, and no project assets.
- Every engine module lives in `Source/Engine/<Name>`, depends only on modules listed before it in [Modules](BuildSystem.md#modules), and owns its public folder names: no two modules have the same folder under `Public/`. A cycle between modules is a bug. Game code never includes authoring or editor code.
- A core runtime module has no optional plugin dependency.
- Each engine feature names the game or the tool that needs it.

## Module Layout

Every module (in `Source/Engine/`, `Source/Editor/`, `Source/Programs/` and a project's `Source/`) is split into **areas**: one folder per system or tool, with the same name under `Public/` and `Private/`. What other code may use goes under `Public/`; the rest under `Private/`. Both are include roots, so a file is included by the same path from either side, such as `"Audio/MAudio.h"` or `"OutlinerPanel/Library/FOutliner.h"`.

Inside an area, each kind of code has one place:

```text
Engine/Audio/Public/Audio/
    AudioTypes.h             the area's enums and small structs
    MAudio.h                 MAudio: a system that owns state or resources and has a lifecycle
    Data/FSoundSettings.h    F structs: plain data
    Library/FSoundMath.h     F classes of static functions: the logic over the data
Engine/Audio/Private/Audio/
    MAudio.cpp               the system's code
    Library/FSoundMath.cpp   the library's code, and headers of internal steps no other code needs
    UI/SSoundPanel.h, .cpp   S classes that draw
```

| Place | Holds | Rules |
| --- | --- | --- |
| `<Area>Types.h` | the area's enums, small plain structs and constants | Includes only `CoreMinimal.h`, other `Types` headers, and the header of a small type that one of its structs holds by value (such as `World/MEntity.h`). Code that only names a type includes this header, not the header of a whole system, so each file includes little. Other types it only refers to are declared inline where they are used (`class MWorld&`), as everywhere |
| area root | `M` classes, and value types that are the area's main subject (`FVector`, `FString`, `TArray`) | An `M` class owns its state and changes it through its own functions |
| `Data/` | `F` structs: plain data, the single source of truth of a tool or a library | No logic beyond trivial accessors. Only the area's library writes it |
| `Library/` | `F` classes of static functions: the public header under `Public/`, the code and internal headers under `Private/` | Takes the data it works on as a parameter and keeps no state of its own. Reading and writing a file of some data (`FLauncherSettingsFile` reads and writes `FLauncherSettings`) is library work, not a function of the data |
| `UI/` | `S` classes, under `Private/` (or `Public/` when other modules draw them) | Draw, and pass what the user did to the library or the system. They never read or write data themselves |

- An area has only the places it needs. A small area may be one `M` class and its `Types` header.
- What another area needs goes through its library or its system, never its `Data/` or its `UI/`.
- A data struct does not load, save or validate itself; a library does. Value types keep the operations on their own value (`FVector::Length`, `FString::Split`).
- A struct used only by one class's private members stays nested in that class: it is part of the class's implementation, and moving it out would make a public header include a private one.
- Tests stay in the module's `Tests/` folder.
- A runtime module's panels and commands for developers only go in `Private/Developer/<Tool>/`, which Shipping builds leave out; the module class registers them through `F<Module>Developer::Register` ([Modules](Modules.md#developer-panels)).
- An editor tool is an area like any other: `Programs/Editor/Public/OutlinerPanel/` holds `OutlinerPanel/Library/FOutliner.h` and `OutlinerPanel/Data/FOutlinerData.h`, and `Private/OutlinerPanel/UI/` holds `SOutlinerPanel`, which draws the tool and reads and changes it only through the library.

## Licenses

- Code, libraries, fonts, icons, sounds and art come in only under a license on the allowed list in [Licenses](Licenses.md#licenses-that-may-come-in): MIT, BSD, zlib, ISC, Boost, Apache 2.0, public domain, and the SIL Open Font License for fonts. Never copyleft, non-commercial, proprietary or unlicensed.
- A library's license text goes into `Engine/ThirdParty/Licenses/` in the same change that adds it.
- Writing our own from a model means no copied code ([Writing our own from a model](Licenses.md#writing-our-own-from-a-model)).

## CMake

- The `CMakeLists.txt` of a module is one `engine_module(...)` call. The file of a project is one `engine_project(...)` call. Raw CMake stays in `Engine/CMake/`.
- A new source file needs no CMake change. The module helper finds it.
- Declare each third-party library once in `Engine/ThirdParty/ThirdParty.cmake`, with a pinned version. Add it with the work that needs it, not before.
- Name a public CMake function `engine_<name>` and an internal one `_engine_<name>`. Name a global variable `ENGINE_<NAME>` and a local variable in PascalCase.
- New code builds with no warnings under `-Wall -Wextra -Wshadow`.

## Engine API Simplicity

- One or two clear calls cover the common use of an engine system. Do not force gameplay code through setup chains.
- Keep complex orchestration inside the module, or behind explicit advanced functions.
- A gameplay-facing function states intent, not internal plumbing.
- Do not add a public function only for a test or a cheat. Test through the public API.

## Tests

A test protects behavior. A test is not a goal. When an agent must add tests, it can write tests that prove nothing, or change a test until it passes, in place of a good decision. These rules stop that.

### When to add a test

- Add a test only when it protects something real:
  - An invariant that is easy to break and hard to see: math and coordinate conventions, a save and reload round trip, a parser, a lifetime rule.
  - A bug that you fixed and that can come back. The test fails before the fix and passes after it.
  - A public contract that other code depends on.
- Do not add a test only because the code changed, a checklist asks for one, or the report has a field for it. "No test" is a correct answer. Write the reason in the report.
- Do not write a test that repeats the implementation, tests a trivial getter, or only shows that the code runs without a crash.

### How to write a test

- Take the expected values from the design, the math, or a known reference, such as a result worked out by hand. Never copy them from the current output of the code.
- Test through the public API. Production code never contains a special case, a flag, or a public function only for a test.
- Use doctest. Put the tests of a module in its `Tests/` folder, in a file named `<Thing>Tests.cpp`.
- The name of a `TEST_CASE` states the behavior: `"FVector2::GetSafeNormal returns zero for a zero vector"`.
- A unit test does not need a window. A smoke test runs a program with `-ExitAfterFrames=N`.

### When a test fails

- Fix the code. A failing test is information about the code, not an obstacle.
- Do not weaken an assertion, widen a tolerance, change an expected value, skip a test, or delete a test only to make it pass.
- If the test itself is wrong, show why from the design, then change it. Write the reason in the report.
- Build Debug and run all tests before each commit. Debug uses AddressSanitizer and UndefinedBehaviorSanitizer.

## Implementation Report

Every implementation report includes:

```text
Files Changed:
Behavior Changed:
Tests Added/Updated:
Tests Run:
Manual Validation:
Game-specific code kept:
Reusable code moved to engine modules:
Optional modules created/updated:
Unclear placement decisions:
Risks:
Next Step:
```

- For each test in `Tests Added/Updated`, name the behavior that it protects. "None" is a correct value when you give the reason.
- For each test that you changed or deleted, give the reason from the design.
