# moon

A small native C++ game engine, built for learning, game development and AI-assisted authoring, plus the games made with it.

```text
Engine/      the engine: source, build scripts, templates, documentation
Projects/    game projects (Sandbox is the sample)
```

## Quick start

Needs GCC 16.2+, CMake 3.30+ and Ninja.

```sh
Engine/Build.sh --run                              # build the engine and open the Launcher
Engine/Build.sh --project Projects/Sandbox --run   # or build and play the sample directly
```

## Documentation

Everything is in [Engine/Docs](Engine/Docs/README.md). Start with [Getting Started](Engine/Docs/GettingStarted.md).
