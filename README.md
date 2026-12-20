<h1 align="center">
  <br>
  <a href="https://mykaadev.github.io/moon/"><img src="Engine/Docs/Images/Banner.jpg" alt="moon" width="400"></a>
</h1>

<h4 align="center">A handmade game engine for 2D and 3D games, built in the open</h4>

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
moon is an indie game engine, made by one developer and shared with everyone who wants to make games with it. It has its own editor, renderer and physics, and it grows a little every day.

You build your game in the editor: scenes, sprites, lights, sound and screens. When you want more, you write a small C++ behavior, press `Ctrl Alt R`, and the editor builds it and opens again where you were.

moon is made to be understood. Each part has its own page, the guides change with the engine, and the tour walks through the real source code, from `main()` to the first frame.

<div align="center">
 <img src="Engine/Docs/Images/Editor.png" alt="The editor, with a rocket in front of the sun" width="750">
</div>

## 📦 Features
- **Editor**: Build your world in scenes and prefabs, undo anything, and press Play to test the game right there.
- **Asset editors**: Materials, sprites, animations, input keys, game screens and data of your own, each with its own editor.
- **Behaviors**: Small C++ scripts that you attach to things in a scene. moon finds them on its own.
- **Commands**: Every button in the editor is a command. Search it with **Ctrl K**, run it from a script, or test it.
- **Renderer**: Vulkan, with lights in real-world units, sun shadows, exposure and bloom.
- **Sky**: Sunsets, clouds, fog with light shafts, stars and a moon, from the ground up to space.
- **Big scenes**: Thousands of copies of a model on screen, and nothing drawn that is hidden.
- **Terrain**: Hills from a height map, with layers of material and holes for caves.
- **Physics**: Bodies, colliders and triggers, in 2D and in 3D.
- **Game basics**: Keyboard, mouse and gamepad, sound, menus and saved games, ready to use.
- **Insights**: A profiler that shows each frame, and the parts that made it slow.
- **Zip Project**: One click makes a zip that a friend can play.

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

That's all. You don't install a compiler or an SDK: the first build downloads its own C++ compiler and .NET, about 750 MB, into `Engine\Intermediate\Toolchain`.

## 🛠️ Installation
1. **Clone** or download this repository.
2. Double-click `Engine\LaunchMoon.bat`. The first time, it builds the engine, which takes a few minutes. Get a coffee; after that, the Launcher opens at once.

`Engine\BuildEngine.bat` builds the engine again after a change, without opening anything.

## 🚀 Getting Started
Click **New Project** in the Launcher, then **Open in Editor**. A new project has no C++ code, so it opens at once. It can live in any folder, and a double click on its `.project` file opens it too.

From there, the [guides](https://mykaadev.github.io/moon/guides/) take you to a small finished game: a ship that collects coins, with a score and a sound, one short step at a time.

Want to look around first? Two samples come with moon. **Playground** is a small 3D game where you find coins in a valley, and **Sandbox** has a test scene for each part of the engine. Open a terminal in the repository's folder:

```bat
Engine\Build.bat --project Projects\Playground --run
Engine\Build.bat --project Projects\Sandbox --run
```

## 🧩 Project Structure
| Folder | Content |
|---|---|
| `Engine/Source` | The engine, the editor and the Launcher |
| `Engine/Docs` | The guides, the technical pages and the tour |
| `Engine/Templates` | What a new game starts from |
| `Projects/Sandbox` | The test scenes |
| `Projects/Playground` | A small 3D game |

## 🚧 Limits
moon is young and changes fast. That is the fun part, and it also means:
- A change can sometimes break a project. The guides always follow the newest version.
- Only Windows works for now. Linux comes later.
- The [commits](https://github.com/mykaadev/moon/commits/main) and [issues](https://github.com/mykaadev/moon/issues) show what is being made right now.

## 📚 Documentation
The docs are part of the engine: when moon changes, they change with it, pictures included. A wrong step is a bug.
- [Guides](https://mykaadev.github.io/moon/guides/) – Short steps, in order, from the first build to your own game.
- [Tour](https://mykaadev.github.io/moon/tour/) – A walk through the engine's real source code, starting at `main()`.
- [Technical](https://mykaadev.github.io/moon/technical/) – How each part of the engine works, to look things up.

## ❤️ Credits
Thank you to everyone who builds with moon, tests it, breaks it and tells us.

<a href="https://github.com/mykaadev/moon/graphs/contributors"><img src="https://contrib.rocks/image?repo=mykaadev/moon"/></a>

## 📞 Support
moon is better with people around it. Here is how to be part of it:
- **Join the Discord.** Show what you make, ask anything, and share ideas for what comes next.
- **Found a bug?** [Open an issue](https://github.com/mykaadev/moon/issues/new/choose). The form asks only what is needed to fix it.
- **Want to write code?** Pull requests are welcome. For something big, talk about it on Discord first, so no work is lost.
- **Tell a friend.** A ⭐ or a post helps other people find moon.
- **Keep it going.** If moon helps you, [buy me a coffee](https://buymeacoffee.com/mykaadev).

You can also reach out via the **[profile page](https://github.com/mykaadev)**.

<a href="https://discord.gg/pA5pJgSJb5"><img src="Engine/Docs/Images/Discord.png" alt="Join the moon Discord" width="320"></a>

## 📃 License
moon is free and open source. Make games with it, sell them, change the engine: no fees and no royalties.

[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)
