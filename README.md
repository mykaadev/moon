<h1 align="center">
  <br>
  <a href="https://mykaadev.github.io/moon/"><img src="Engine/Docs/Images/Banner.jpg" alt="moon" width="400"></a>
</h1>

<h4 align="center">A small game engine for 2D and 3D games, written from scratch in C++.</h4>

<div align="center">
    <a href="https://github.com/mykaadev/moon/commits/main"><img src="https://img.shields.io/github/last-commit/mykaadev/moon?style=plastic&logo=github&logoColor=white" alt="GitHub Last Commit"></a>
    <a href="https://github.com/mykaadev/moon/issues"><img src="https://img.shields.io/github/issues-raw/mykaadev/moon?style=plastic&logo=github&logoColor=white" alt="GitHub Issues"></a>
    <a href="https://github.com/mykaadev/moon/pulls"><img src="https://img.shields.io/github/issues-pr-raw/mykaadev/moon?style=plastic&logo=github&logoColor=white" alt="GitHub Pull Requests"></a>
    <a href="https://github.com/mykaadev/moon"><img src="https://img.shields.io/github/stars/mykaadev/moon?style=plastic&logo=github" alt="GitHub Stars"></a>
    <a href="https://twitter.com/mykaadev/"><img src="https://img.shields.io/twitter/follow/mykaadev?style=plastic&logo=x" alt="Twitter Follow"></a>

<p>
  <a href="#-summary">👀 Summary</a> •
  <a href="#-features">📦 Features</a> •
  <a href="#%EF%B8%8F-requirements">⚙️ Requirements</a> •
  <a href="#%EF%B8%8F-installation">🛠️ Installation</a> •
  <a href="#-getting-started">🚀 Getting Started</a> •
  <a href="#-project-structure">🧩 Project Structure</a> •
  <a href="#-limits">🚧 Limits</a> •
  <a href="#-documentation">📚 Documentation</a> •
  <a href="#%EF%B8%8F-credits">❤️ Credits</a> •
  <a href="#-support">📞 Support</a> •
  <a href="#-license">📃 License</a>
</p>
<a href="https://buymeacoffee.com/mykaadev"><img src="https://www.svgrepo.com/show/476855/coffee-to-go.svg" alt="Coffee" width="50px"></a>
<p><b>Buy me a coffee!</b></p>
</div>

## 👀 Summary
moon is a game engine with its own editor, renderer and physics. Games for it are written in C++.

<div align="center">
 <img src="Engine/Docs/Images/MoonlitYard.jpg" alt="Painted crates, lamps and rocks under moonlight, drawn by moon" width="750">
</div>

## 📦 Features
- **Renderer**: Vulkan, with lights in real-world units, sun shadows, exposure and bloom.
- **Big scenes**: Draws thousands of copies of a model, and skips what is hidden.
- **Editor**: Scenes, prefabs, undo, and a Play button that runs the game inside it.
- **Commands**: Every editor action is a command. Search it with **Ctrl K**, or run it from a script.
- **Behaviors**: Small C++ scripts that you attach to things in a scene.
- **Physics**: Bodies, colliders and triggers, in 2D and in 3D.
- **Terrain**: Ground from a height map, with layers of material and holes for caves.
- **Game basics**: Keyboard, mouse and gamepad input, sound, menus and saved games.
- **Insights**: A profiler that helps you debug performance.

<div align="center">
 <a href="Engine/Docs/Images/Editor.png"><img src="Engine/Docs/Images/Editor.png" alt="The editor" height="125"></a>
 <a href="Engine/Docs/Images/Terrain.jpg"><img src="Engine/Docs/Images/Terrain.jpg" alt="Rocky hills at sunset" height="125"></a>
 <a href="Engine/Docs/Images/Physics.jpg"><img src="Engine/Docs/Images/Physics.jpg" alt="A pile of tumbling crates" height="125"></a>
</div>

## ⚙️ Requirements
- Linux: GCC 16.2+, CMake 3.30+ and Ninja
- Windows: nothing to install. The first build downloads GCC, CMake and Ninja (about 270 MB, once) into `Engine\Intermediate\Toolchain`, unless they are already on PATH

## 🛠️ Installation
1. **Clone** or download this repository.
2. Open a terminal in its folder.
3. Build the engine and open the Launcher. The first build takes a few minutes:

```sh
Engine/Build.sh --run
```

On Windows:

```bat
Engine\Build.bat --run
```

## 🚀 Getting Started
The Launcher lists your games, and makes new ones. To build and run one of the samples without it:

```sh
Engine/Build.sh --project Projects/Sandbox --run    # a test scene for each feature
Engine/Build.sh --project Projects/MoonMiner --run  # a small 2D game
```

Then follow the [guides](https://mykaadev.github.io/moon/guides/), from your first build to your own game.

## 🧩 Project Structure
| Folder | Content |
|---|---|
| `Engine/Source` | The engine, the editor and the Launcher |
| `Engine/Docs` | The guides, the technical pages and the tour |
| `Engine/Templates` | What a new game starts from |
| `Projects/Sandbox` | The test scenes |
| `Projects/MoonMiner` | A small 2D game |
| `Projects/Playground` | A small 3D game |

## 🚧 Limits
- moon is still being made, so things change often.
- Windows has a build script, `Engine\Build.bat`, but it is not being actively tested, <i>I`m a linux user sorry guys</i>.

## 📚 Documentation
- [Guides](https://mykaadev.github.io/moon/guides/) – Short steps, in order, from the first build to your own game.
- [Tour](https://mykaadev.github.io/moon/tour/) – A walk through the engine's real source code.
- [Technical](https://mykaadev.github.io/moon/technical/) – How each part of the engine works.

## ❤️ Credits
<a href="https://github.com/mykaadev/moon/graphs/contributors"><img src="https://contrib.rocks/image?repo=mykaadev/moon"/></a>

## 📞 Support
Join the Discord, or reach out via the **[profile page](https://github.com/mykaadev)**.

<a href="https://discord.gg/pA5pJgSJb5"><img src="Engine/Docs/Images/Discord.png" alt="Join the moon Discord" width="320"></a>

## 📃 License
[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)
