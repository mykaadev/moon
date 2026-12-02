# 1. Getting Started

**Guide 1 of 18** · Next: [2. Creating a Project](02-CreatingAProject.md) · [All guides](../README.md#guides)

This guide takes you from a fresh checkout to a running game. It takes about ten minutes, most of it the first build.

## Step 1: Install the tools

| Tool | Version | Arch Linux |
| --- | --- | --- |
| GCC | 16.2 or newer | `pacman -S gcc` |
| CMake | 3.30 or newer | `pacman -S cmake` |
| Ninja | any recent | `pacman -S ninja` |
| ccache (optional, faster rebuilds) | any | `pacman -S ccache` |
| mold (optional, faster linking) | any | `pacman -S mold` |

The engine needs GCC because it uses C++26 reflection, which other compilers do not support yet. The libraries it uses (SDL3, Dear ImGui, EnTT, Box2D, toml++, stb, doctest) download automatically on the first build. [Libraries the engine is built on](../Reference/Architecture.md#libraries-the-engine-is-built-on) says what each one is for.

On Windows, use GCC from MSYS2's MinGW-w64 toolchain and `Engine\Build.bat` instead of `Engine/Build.sh`. Windows has not been tested yet.

## Step 2: Build the engine

From the repository root:

```sh
Engine/Build.sh
```

The first build takes a minute or two because it also compiles SDL. Later builds only recompile what changed.

This builds the **Launcher** and the engine's tests. To run the tests too:

```sh
Engine/Build.sh Debug --test
```

`Debug` is one of three [build configurations](../Reference/BuildSystem.md#build-configurations): Debug finds bugs, Development is for daily work, Shipping is what players get. Every option of the build script is in the [`Build.sh` reference](../Reference/BuildSystem.md#buildsh).

## Step 3: Open the Launcher

```sh
Engine/Build.sh --run
```

or run `Engine/Binaries/Development/Launcher` directly.

![The launcher](../Images/Launcher.png)

The [Launcher](../Reference/ProjectsAndLauncher.md#the-launcher) lists your projects. The first time, it finds the projects in the `Projects/` folder: the sample `Sandbox` and the game `MoonMiner`.

- **Build & Run** builds the selected project and starts its game. The build output appears at the bottom.
- **New Project** makes a new project from a template. [Guide 2](02-CreatingAProject.md) shows how.
- **Build configuration** picks Debug, Development or Shipping for the next build.
- **Documentation**, in the sidebar, opens these docs.

## Step 4: Play the sample

Select **Sandbox** and press **Build & Run**. When the build finishes, the game starts: move the square with the arrow keys or WASD, press F1 to toggle the debug panel, Escape to quit.

You can also build and run it from the terminal:

```sh
Engine/Build.sh --project Projects/Sandbox --run
```

For a real game, open **MoonMiner** the same way. It is a small mining game with sprites, text and a camera; its [README](../../../Projects/MoonMiner/README.md) has the controls.

## Step 5: Work in an IDE

Open the **project folder** (for example `Projects/Sandbox`) in CLion or VS Code. Both read `CMakePresets.json` and offer the Debug, Development and Shipping [presets](../Reference/BuildSystem.md#presets-and-ides). The game's code and the engine's code both show up, because [a project build includes the engine](../Reference/Architecture.md#how-a-game-is-built).

For VS Code with clangd: build the Debug configuration once (`Engine/Build.sh Debug --project Projects/Sandbox`) so the code database exists, then reload the window.

To work on the engine itself, open the `Engine` folder the same way.

### VS Code, whole repository

Opening the repository root also works. Its `.vscode/settings.json`:

- hides build output (`Intermediate/`, `Binaries/`, `Saved/`), caches and `graphify-out/` from the Explorer, searches and file watching;
- points the CMake Tools extension at `Projects/Sandbox`, which builds the engine too;
- turns off the Microsoft C++ extension's IntelliSense so it does not compete with clangd.

Add more folders to hide under `files.exclude` in that file.

## Where things end up

| Path | What |
| --- | --- |
| `<folder>/Intermediate/<Configuration>` | build files (safe to delete) |
| `<folder>/Binaries/<Configuration>` | programs: the Launcher, test programs, your game |

`<folder>` is `Engine` for engine builds and the project folder for game builds. Neither folder is tracked by git. The [output folders reference](../Reference/BuildSystem.md#output-folders) has the details.

## Next

[2. Creating a Project](02-CreatingAProject.md): make your own game project, from the Launcher or the terminal.
