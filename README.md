<h1 align="center">
  <br>
  <a href="https://mykaadev.github.io/moon/"><img src="Engine/Docs/Images/Banner.jpg" alt="moon" width="400"></a>
</h1>

<h4 align="center">A game engine for 2D and 3D games</h4>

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
moon is a game engine with its own editor, renderer and physics. You make a game in the editor, and add C++ code when you want more.

<div align="center">
 <img src="Engine/Docs/Images/Editor.png" alt="The editor, with a rocket in front of the sun" width="750">
</div>

## 📦 Features
- **Renderer**: Vulkan, with lights in real-world units, sun shadows, exposure and bloom.
- **Sky**: Sunsets, clouds, fog with light shafts, stars and a moon, from the ground up to space.
- **Big scenes**: Draws thousands of copies of a model, and skips what is hidden.
- **Editor**: Scenes, prefabs, undo, and a Play button that runs the game inside it.
- **Asset editors**: Materials, sprites, animations, input keys, game screens and your own data.
- **Share**: One click makes a zip that a friend can play.
- **Commands**: Every editor action is a command. Search it with **Ctrl K**, or run it from a script.
- **Behaviors**: Small C++ scripts that you attach to things in a scene.
- **Physics**: Bodies, colliders and triggers, in 2D and in 3D.
- **Terrain**: Ground from a height map, with layers of material and holes for caves.
- **Game basics**: Keyboard, mouse and gamepad input, sound, menus and saved games.
- **Insights**: A profiler that helps you debug performance.

<div align="center">
 <a href="Engine/Docs/Images/RocketNight.jpg"><img src="Engine/Docs/Images/RocketNight.jpg" alt="A rocket at night, under the moon and the Milky Way" height="125"></a>
 <a href="Engine/Docs/Images/LightShafts.jpg"><img src="Engine/Docs/Images/LightShafts.jpg" alt="Sunlight between tall trunks in fog" height="125"></a>
 <a href="Engine/Docs/Images/Sunset.jpg"><img src="Engine/Docs/Images/Sunset.jpg" alt="Clouds that glow at sunset" height="125"></a>
 <br>
 <a href="Engine/Docs/Images/Planet.jpg"><img src="Engine/Docs/Images/Planet.jpg" alt="The sun over the edge of a planet" height="125"></a>
 <a href="Engine/Docs/Images/AboveTheClouds.jpg"><img src="Engine/Docs/Images/AboveTheClouds.jpg" alt="A sea of clouds from above" height="125"></a>
 <a href="Engine/Docs/Images/Crates.jpg"><img src="Engine/Docs/Images/Crates.jpg" alt="Two thousand tumbling crates" height="125"></a>
</div>

## ⚙️ Requirements
- Windows 10 or 11
- A graphics card that supports Vulkan

There is nothing to install. The first build downloads the C++ compiler and .NET, about 560 MB, into `Engine\Intermediate\Toolchain`.

## 🛠️ Installation
1. **Clone** or download this repository.
2. Double-click `Engine\LaunchMoon.bat`. The first time, it builds the engine, which takes a few minutes; then it opens the Launcher.

`Engine\BuildEngine.bat` builds the engine again after a change, without opening anything.

## 🚀 Getting Started
Click **New Project** in the Launcher, then **Open in Editor**. A new project has no C++ code, so it opens at once. It can be in any folder, and a double click on its `.project` file opens it too.

To build and run one of the samples without the Launcher, open a terminal in the repository's folder:

```bat
Engine\Build.bat --project Projects\Playground --run
Engine\Build.bat --project Projects\Sandbox --run
```

Then follow the [guides](https://mykaadev.github.io/moon/guides/), from your first build to your own game.

## 🧩 Project Structure
| Folder | Content |
|---|---|
| `Engine/Source` | The engine, the editor and the Launcher |
| `Engine/Docs` | The guides, the technical pages and the tour |
| `Engine/Templates` | What a new game starts from |
| `Projects/Sandbox` | The test scenes |
| `Projects/Playground` | A small 3D game |

## 🚧 Limits
- moon is still being made, so things change often.
- Only Windows works for now. Linux comes later.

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
