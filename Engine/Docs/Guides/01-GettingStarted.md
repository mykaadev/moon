# 1. Getting Started

**Guide 1 of 13** · Next: [2. Creating a Project](02-CreatingAProject.md)

You will build the engine, open the Launcher, and play Moon Miner, the example game.

You need: Linux with GCC 16.2 or newer, CMake 3.30 or newer and Ninja. ccache and mold are optional and make rebuilds faster. On Windows, use the MinGW-w64 GCC from MSYS2 and `Engine\Build.bat` (not tested yet).

## 1. Build the engine

From the repository root:

```sh
Engine/Build.sh
```

The first build takes a few minutes: it downloads the libraries the engine uses and compiles them once. Later builds only compile what changed.

GCC is required because the engine uses C++26 reflection, which other compilers do not support yet.

## 2. Open the Launcher

```sh
Engine/Build.sh --run
```

![The Launcher](../Images/Guide-Launcher.png)

The Launcher lists your projects. The first time, it finds the two in `Projects/`: **MoonMiner** and **Sandbox**. The Toolchain box at the bottom left checks your compiler, CMake and Ninja.

## 3. Play Moon Miner

Select **MoonMiner** and press **Build & Run**. The build output appears under **Output**; when it succeeds, the game starts.

![Moon Miner](../Images/Guide-MoonMiner.png)

| Key | Does |
| --- | --- |
| W or Up | thrust |
| A / D or Left / Right | turn |
| S or Down | brake |
| Space | mine the rock in range |
| Enter | start, or play again |
| F1 | the developer overlay |
| Escape | quit |

Mine rocks, then fly home to bank the ore before the oxygen runs out.

The same from the terminal:

```sh
Engine/Build.sh --project Projects/MoonMiner --run
```

## 4. Open the editor

Select **MoonMiner** again and press **Open in Editor**. The Launcher builds the project's editor and opens its scene. [Guide 5](05-UsingTheEditor.md) shows how to use it.

## 5. Work in an IDE

Open a project folder, such as `Projects/MoonMiner`, in VS Code or CLion. Both read its `CMakePresets.json` and offer Debug, Development and Shipping. The game's code and the engine's code both show up.

With VS Code and clangd, build once (`Engine/Build.sh Debug --project Projects/MoonMiner`) so clangd finds the code, then reload the window.

## Next

[2. Creating a Project](02-CreatingAProject.md) makes your own game. [Build System](../Reference/BuildSystem.md) explains the build in detail.
