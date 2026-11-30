# Engine documentation

Start with **[Getting Started](GettingStarted.md)**: it takes you from a fresh checkout to a running game in a few minutes.

## Guides: how to do things

| Guide | Read it when you want to... |
| --- | --- |
| [Getting Started](GettingStarted.md) | build the engine, open the launcher, run the sample |
| [Creating a Project](Guides/CreatingAProject.md) | start a new game, from the launcher or the terminal |
| [Writing Game Code](Guides/WritingGameCode.md) | move things, read input, draw, log, add a debug panel |
| [Adding a Module](Guides/AddingAModule.md) | split code into a new module, in a game or in the engine |
| [Writing Tests](Guides/WritingTests.md) | add unit tests to a module and run them |
| [Adding a Third-Party Library](Guides/AddingAThirdPartyLibrary.md) | use an external library |

## Reference: how things work

| Reference | Covers |
| --- | --- |
| [Architecture](Reference/Architecture.md) | folders, modules, programs, how a game build includes the engine, the frame loop |
| [Build System](Reference/BuildSystem.md) | `engine_module`, `engine_program`, `engine_project`, configurations, `Build.sh` |
| [Core Types](Reference/CoreTypes.md) | `TArray`, `FString`, `TMap`, `TOptional`, `TUniquePtr`, `TResult`... and why the engine has its own |
| [Core Utilities](Reference/CoreUtilities.md) | logging, checks, errors, files and paths, GUIDs, command line, threading, math |
| [Engine Module](Reference/EngineModule.md) | application, input, rendering, ImGui, processes, file dialogs |
| [Projects and the Launcher](Reference/ProjectsAndLauncher.md) | `.project` files, templates, how the launcher opens a project |
| [Coding Standard](Reference/CodingStandard.md) | naming, formatting, comments, header layout, types, ownership, errors versus checks, code placement, tests |

## Design

[Engine Guide](Design/EngineGuide.md) is the long-term design: principles, the planned systems, and the order they are built in.
