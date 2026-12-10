<h1 align="center">
  <a href="https://mykaadev.github.io/moon/">
    <img src="Engine/Docs/Images/Banner.jpg" width="640" alt="moon">
  </a>
  <br>
  moon
</h1>

<h4 align="center">A small native C++ engine for 2D and 3D games, written from scratch, with its own editor.</h4>

<div align="center">
  <a href="https://mykaadev.github.io/moon/"><img src="https://img.shields.io/badge/website-moon-86a9f4?style=flat-square" alt="Website"></a>
  <img src="https://img.shields.io/badge/C%2B%2B-26-86a9f4?style=flat-square&logo=cplusplus&logoColor=white" alt="C++26">
  <img src="https://img.shields.io/badge/Vulkan-renderer-c2a6f4?style=flat-square&logo=vulkan&logoColor=white" alt="Vulkan renderer">
  <img src="https://img.shields.io/badge/status-in%20progress-e6b061?style=flat-square" alt="In progress">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-7dcb9a?style=flat-square" alt="MIT license"></a>
</div>

<p align="center">
  <a href="https://mykaadev.github.io/moon/guides/">🌒 Guides</a> •
  <a href="https://mykaadev.github.io/moon/tour/">🌓 Tour</a> •
  <a href="https://mykaadev.github.io/moon/technical/">🌔 Technical</a>
  <br><br>
  <a href="#-quick-start">Quick Start</a> •
  <a href="#-screens">Screens</a> •
  <a href="#-features">Features</a> •
  <a href="#-project-structure">Project Structure</a> •
  <a href="#-contributing">Contributing</a>
</p>

<p align="center">
  <a href="https://discord.gg/pA5pJgSJb5"><img src="Engine/Docs/Images/Discord.png" width="480" alt="Join the moon Discord"></a>
</p>

![Painted crates, lamps and rocks under moonlight, drawn by moon](Engine/Docs/Images/MoonlitYard.jpg)

## 👀 Summary

moon is my own game engine. It has its own renderer, editor, asset pipeline and game UI, and every game made with it is a plain folder of files that you can read, search and keep in git.

It is made for learning and for making games. Everything in the pictures on this page is drawn by it, in the sample project that comes with it.

## 🚀 Quick Start

You need Linux with **GCC 16.2+**, **CMake 3.30+** and **Ninja**.

```sh
Engine/Build.sh --run                               # build the engine and open the Launcher
Engine/Build.sh --project Projects/Sandbox --run    # build and run the sample
Engine/Build.sh --project Projects/MoonMiner --run  # build and play Moon Miner
```

The first build takes a few minutes. Then follow the [Getting Started](https://mykaadev.github.io/moon/guides/getting-started/) guide.

> [!NOTE]
> Windows has a build script, `Engine\Build.bat`, but it is not being actively tested, <i>I`m a linux user sorry guys</i>.

## 📷 Screens

### Build a scene

Place, move and edit things, then press Play to try the game inside the editor.

![The editor with a scene open](Engine/Docs/Images/Editor.png)

### Grow a landscape

Terrain comes from a height map, and rocks are scattered over it by rules: how steep, how dense, how big.

![Rocky hills at sunset](Engine/Docs/Images/Terrain.jpg)

### Knock things over

Thousands of bodies can fall, stack and roll at once, in 2D and in 3D.

![A pile of tumbling crates and wedges](Engine/Docs/Images/Physics.jpg)

### Look under the hood

View modes show what the engine is doing: the light alone, the shadow ranges, or how often each pixel is drawn.

| Lighting | Shadow ranges | Complexity |
| --- | --- | --- |
| ![The light alone](Engine/Docs/Images/ViewLighting.jpg) | ![A color for each shadow range](Engine/Docs/Images/ViewShadows.jpg) | ![Brighter where more is drawn](Engine/Docs/Images/ViewComplexity.jpg) |

### Check every asset

Open a model, texture or sound to see what is in it and which scenes use it.

![A crate in the Asset Viewer](Engine/Docs/Images/AssetViewer.png)

## ✨ Features

### Picture

- A Vulkan renderer with lights in real-world units
- Sun shadows, point and spot lights, sky light, exposure and bloom
- Thousands of copies of a model, with hidden ones skipped on the GPU
- Sprites and flipbook animation for 2D games

### Editor

- Scenes and prefabs, with undo
- Every action is a command: search it with <kbd>Ctrl</kbd> <kbd>K</kbd>, or run it from a script
- An Insights window that finds slow frames

### Gameplay

- Small C++ scripts that you attach to things in a scene
- 2D and 3D physics
- Keyboard, mouse and gamepad input
- Sound, menus and saved games

## 📚 Documentation

| | |
| --- | --- |
| 🌒 [**Guides**](https://mykaadev.github.io/moon/guides/) | Short steps, in order, from the first build to your own game |
| 🌓 [**Tour**](https://mykaadev.github.io/moon/tour/) | A walk through the engine's real code, starting at `main()` |
| 🌔 [**Technical**](https://mykaadev.github.io/moon/technical/) | How each part works, to look things up |

The same pages are in [Engine/Docs](Engine/Docs/README.md).

## 🧩 Project Structure

```text
Engine/
  Source/       the engine, the editor and the Launcher
  Docs/         guides, technical pages and the tour
  Templates/    what a new project starts from
  ThirdParty/   the licenses of the libraries it uses
Projects/
  Sandbox/      the sample: a test scene for each feature
  MoonMiner/    a small 2D game
  Outpost/      a 3D sample
```

## 🐞 Contributing

Found a bug or have an idea? Open an [issue](https://github.com/mykaadev/moon/issues/new/choose). Before changing code, read the [coding standard](https://mykaadev.github.io/moon/technical/coding-standard/).

## 📃 License

moon uses the [MIT License](LICENSE).

<div align="center">
  <a href="https://buymeacoffee.com/mykaadev">Buy me a coffee</a>
</div>
