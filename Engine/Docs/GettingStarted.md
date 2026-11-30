# Getting Started

From a fresh checkout to a running game.

## 1. Install the tools

| Tool | Version | Arch Linux |
| --- | --- | --- |
| GCC | 16.2 or newer | `pacman -S gcc` |
| CMake | 3.30 or newer | `pacman -S cmake` |
| Ninja | any recent | `pacman -S ninja` |
| ccache (optional, faster rebuilds) | any | `pacman -S ccache` |
| mold (optional, faster linking) | any | `pacman -S mold` |

The engine needs GCC because it uses C++26 reflection, which other compilers do not support yet. The libraries it uses (SDL3, Dear ImGui, toml++, doctest) are downloaded automatically on the first build.

On Windows, use GCC from MSYS2's MinGW-w64 toolchain and `Engine\Build.bat` instead of `Engine/Build.sh`. Windows has not been tested yet.

## 2. Build the engine

From the repository root:

```sh
Engine/Build.sh
```

The first build takes a minute or two because it also compiles SDL. Later builds only recompile what changed.

This builds the **Launcher** and the engine's tests. To run the tests too:

```sh
Engine/Build.sh Debug --test
```

## 3. Open the Launcher

```sh
Engine/Build.sh --run
```

or run `Engine/Binaries/Development/Launcher` directly.

![The launcher](Images/Launcher.png)

The Launcher lists your projects. The first time, it finds the sample project `Projects/Sandbox`.

- **Open** builds the selected project and starts its game. The build output appears at the bottom.
- **Create Project** makes a new project from a template.
- **Build configuration** picks Debug, Development or Shipping for the next Open.

## 4. Play the sample

Select **Sandbox** and press **Open**. When the build finishes, the game starts: move the square with the arrow keys or WASD, press F1 to toggle the debug panel, Escape to quit.

You can also build and run it from the terminal:

```sh
Engine/Build.sh --project Projects/Sandbox --run
```

## 5. Work in an IDE

Open the **project folder** (for example `Projects/Sandbox`) in CLion or VS Code. Both read `CMakePresets.json` and offer the Debug, Development and Shipping presets. The game's code and the engine's code both show up, because a project build includes the engine.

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

`<folder>` is `Engine` for engine builds and the project folder for game builds. Neither folder is tracked by git.

## Next

- [Create your own project](Guides/CreatingAProject.md)
- [Write game code](Guides/WritingGameCode.md)
