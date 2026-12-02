# 7. Adding a Module

**Guide 7 of 18** · Previous: [6. Writing Tests](06-WritingTests.md) · Next: [8. Adding a Third-Party Library](08-AddingAThirdPartyLibrary.md) · [All guides](../README.md#guides)

A module is a folder of code that compiles into one library. Modules keep code organized and control who can use what: other code only sees a module's `Public/` headers, and only if it lists the module as a dependency. [Architecture: Modules](../Reference/Architecture.md#modules) shows the engine's modules and how they depend on each other.

You need: a project, as in [guide 2](02-CreatingAProject.md).

## The shape of a module

```text
Combat/
  CMakeLists.txt        one engine_module(...) call
  Public/               headers other modules may include
    Combat/FWeapon.h
  Private/              everything else: .cpp files and internal headers
    Combat/FWeapon.cpp
  Tests/                optional: unit tests (guide 6)
```

Every header under `Public/` and `Private/`, and every `.cpp` under `Private/`, is compiled automatically; a module needs at least one `.cpp`. Adding a file needs no build change; it is picked up on the next build.

A subfolder inside `Public/` (like `Combat/` above) is optional but keeps includes readable: `#include "Combat/FWeapon.h"`.

## Adding a gameplay module to a project

1. Create the folder `Source/Combat` in the project, with `Public/` and `Private/`.

2. Write `Source/Combat/CMakeLists.txt` with one [`engine_module`](../Reference/BuildSystem.md#engine_module) call:

   ```cmake
   engine_module(Combat
       PUBLIC_DEPS   Core
       PRIVATE_DEPS  Engine
   )
   ```

3. Add it to the [`engine_project`](../Reference/BuildSystem.md#engine_project) call in the project's `CMakeLists.txt`:

   ```cmake
   engine_project(MyGame
       MODULES  MyGame Combat
   )
   ```

4. Let the main module use it: in `Source/MyGame/CMakeLists.txt`, add `Combat` to its dependencies:

   ```cmake
   engine_module(MyGame
       PRIVATE_DEPS  Engine Combat
   )
   ```

## Public or private dependency?

| Write | When |
| --- | --- |
| `PUBLIC_DEPS X` | your **public headers** include headers from X. Modules that use yours then see X too. |
| `PRIVATE_DEPS X` | only your `.cpp` files and private headers use X. |

When in doubt, start with `PRIVATE_DEPS`; the compiler tells you if a public header needs more.

A module whose public headers use engine types, such as `FVector2` in a rules header, lists `Core` in `PUBLIC_DEPS`. Its tests then see `Core` too.

Platform-only dependencies go in `LINUX_DEPS` or `WINDOWS_DEPS`.

## What you can depend on

| Name | What it is |
| --- | --- |
| `Core` | engine types, logging, files, math, random numbers |
| `Assets` | asset ids, `.meta` files, the asset registry, data files ([Assets](../Reference/Assets.md)) |
| `World` | worlds, entities, components, behaviours, subsystems, scenes and prefabs ([World](../Reference/World.md)) |
| `Physics2D` | 2D bodies, colliders and contacts ([Physics2D](../Reference/Physics2D.md)) |
| `UI` | the UI layer: style, fonts, icons, widgets ([UI](../Reference/UI.md)); `Engine` brings it along |
| `Engine` | application, input, rendering, the asset manager, platform services ([Engine Module](../Reference/EngineModule.md)) |
| `Projects` | `.project` files and templates |
| `Authoring` | tools only: commands, undo and asset import. A shipped game never links it |
| any of your modules | by its name |
| `SDL3`, `ImGui`, `toml++`, `EnTT`, `Box2D`, `stb_truetype`, `stb_vorbis`, `doctest` | third-party libraries ([guide 8](08-AddingAThirdPartyLibrary.md) adds more) |

A misspelled name stops the build with a message naming the module and the dependency it could not find. [Dependency names](../Reference/BuildSystem.md#dependency-names) explains how names are found.

## Adding an engine module

The same, inside the engine:

1. Create the module folder:
   - `Engine/Source/Runtime/<Name>` for code that a shipped game uses;
   - `Engine/Source/Developer/<Name>` for code that only tools use;
   - `Engine/Source/Programs/<Name>` for a program's library.
2. Write its `CMakeLists.txt` with `engine_module(...)`.
3. Add `add_subdirectory(Source/Runtime/<Name>)` (or the `Developer` or `Programs` path) to `Engine/CMakeLists.txt`.

Engine modules that games use get built as part of each game; the rest are only built in engine builds. [The engine folder](../Reference/Architecture.md#the-engine-folder) shows where each kind of code lives, and the [Coding Standard](../Reference/CodingStandard.md#code-placement) says which module a piece of code belongs in.

## Adding a program

A program is an executable with its own `main`, such as the Launcher. It uses [`engine_program`](../Reference/BuildSystem.md#engine_program):

```cmake
engine_program(MyTool
    DEPS                  Engine Projects
    SMOKE_TEST_ARGUMENTS  -ExitAfterFrames=10
)
```

Its sources go in `Private/`. `SMOKE_TEST_ARGUMENTS` is optional and adds a test that starts the program with those arguments and an invisible window.

## Next

[8. Adding a Third-Party Library](08-AddingAThirdPartyLibrary.md): use an external library from a module.
