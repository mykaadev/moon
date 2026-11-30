# Adding a Module

A module is a folder of code that compiles into one library. Modules keep code organized and control who can use what: other code only sees a module's `Public/` headers, and only if it lists the module as a dependency.

## The shape of a module

```text
Combat/
  CMakeLists.txt        one engine_module(...) call
  Public/               headers other modules may include
    Combat/Weapon.h
  Private/              everything else: .cpp files and internal headers
    Combat/Weapon.cpp
  Tests/                optional: unit tests
```

Every `.h` and `.cpp` under `Public/` and `Private/` is compiled automatically. Adding a file needs no build change; it is picked up on the next build.

A subfolder inside `Public/` (like `Combat/` above) is optional but keeps includes readable: `#include "Combat/Weapon.h"`.

## Adding a gameplay module to a project

1. Create the folder `Source/Combat` in the project, with `Public/` and `Private/`.

2. Write `Source/Combat/CMakeLists.txt`:

   ```cmake
   engine_module(Combat
       PUBLIC_DEPS   Core
       PRIVATE_DEPS  Engine
   )
   ```

3. Add it to the project's `CMakeLists.txt`:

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

Platform-only dependencies go in `LINUX_DEPS` or `WINDOWS_DEPS`.

## What you can depend on

| Name | What it is |
| --- | --- |
| `Core` | engine types, logging, files, math |
| `Engine` | application, input, rendering, ImGui, platform services |
| `Projects` | `.project` files and templates |
| any of your modules | by its name |
| `SDL3`, `ImGui`, `toml++`, `doctest` | third-party libraries |

A misspelled name stops the build with a message naming the module and the dependency it could not find.

## Adding an engine module

The same, inside the engine:

1. Create `Engine/Source/Runtime/<Name>` (runtime code) or `Engine/Source/Programs/<Name>` (a program's library).
2. Write its `CMakeLists.txt` with `engine_module(...)`.
3. Add `add_subdirectory(Source/Runtime/<Name>)` to `Engine/CMakeLists.txt`.

Engine modules that games use get built as part of each game; the rest are only built in engine builds.

## Adding a program

A program is an executable with its own `main`, such as the Launcher:

```cmake
engine_program(MyTool
    DEPS                  Engine Projects
    SMOKE_TEST_ARGUMENTS  -ExitAfterFrames=10
)
```

Its sources go in `Private/`. `SMOKE_TEST_ARGUMENTS` is optional and adds a test that starts the program with those arguments and an invisible window.
