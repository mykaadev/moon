<h1 align="center">
  <br>
  <a href="https://mykaadev.github.io/moon/"><img src="Engine/Docs/Images/Banner.jpg" alt="moon" width="400"></a>
</h1>

<h4 align="center">A game engine for 2D and 3D games, built in the open</h4>

<div align="center">
    <a href="https://github.com/mykaadev/moon/commits/main"><img src="https://img.shields.io/github/last-commit/mykaadev/moon?style=plastic&logo=github&logoColor=white" alt="GitHub Last Commit"></a>
    <a href="https://github.com/mykaadev/moon/issues"><img src="https://img.shields.io/github/issues-raw/mykaadev/moon?style=plastic&logo=github&logoColor=white" alt="GitHub Issues"></a>
    <a href="https://github.com/mykaadev/moon/pulls"><img src="https://img.shields.io/github/issues-pr-raw/mykaadev/moon?style=plastic&logo=github&logoColor=white" alt="GitHub Pull Requests"></a>
    <a href="https://github.com/mykaadev/moon"><img src="https://img.shields.io/github/stars/mykaadev/moon?style=plastic&logo=github" alt="GitHub Stars"></a>
    <a href="https://twitter.com/mykaadev/"><img src="https://img.shields.io/twitter/follow/mykaadev?style=plastic&logo=x" alt="Twitter Follow"></a>

<p>
  <a href="#-what-is-moon">🌙 What is moon</a> •
  <a href="#-why-moon">✨ Why moon</a> •
  <a href="#-whats-inside">📦 What's inside</a> •
  <a href="#-getting-started">🚀 Getting Started</a> •
  <a href="#-documentation">📚 Documentation</a> •
  <a href="#-where-moon-is-now">🧭 Where moon is now</a> •
  <a href="#%EF%B8%8F-credits">❤️ Credits</a> •
  <a href="#-support">📞 Support</a> •
  <a href="#-license">📃 License</a>
</p>
<a href="https://buymeacoffee.com/mykaadev"><img src="https://www.svgrepo.com/show/476855/coffee-to-go.svg" alt="Coffee" width="50px"></a>
<p><b>Buy me a coffee!</b></p>
</div>

## 🌙 What is moon
moon is a game engine, made with love and shared with everyone who wants to make games with it. It has its own editor, renderer and physics.

You build your game in the editor: scenes, sprites, lights, sound and screens. When you want more, you write a small C++ behavior, press `Ctrl Alt R`, and the editor builds it and opens again where you were.

<div align="center">
 <img src="Engine/Docs/Images/Editor.png" alt="The editor, with a rocket in a green valley" width="750">
</div>

## ✨ Why moon
- **Made to be understood.** Each part of the engine has its own page, and the [tour](https://mykaadev.github.io/moon/tour/) walks through the real source code, from `main()` to the first frame.
- **Docs that keep up.** The guides change with the engine, pictures included. A wrong step is a bug.
- **Everything is a command.** Each button in the editor is a command that you can find with **Search or run** in the top bar, run from a script, or test.
- **Built for speed.** Thousands of objects on screen, and a profiler inside the editor that shows where each millisecond goes.
- **Yours to keep.** MIT license. Make games with it, sell them, change the engine. No fees and no royalties.

<div align="center">
 <a href="Engine/Docs/Images/RocketNight.jpg"><img src="Engine/Docs/Images/RocketNight.jpg" alt="A rocket at night, under the moon and the Milky Way" height="125"></a>
 <a href="Engine/Docs/Images/LightShafts.jpg"><img src="Engine/Docs/Images/LightShafts.jpg" alt="Sunlight between tall trunks in fog" height="125"></a>
 <a href="Engine/Docs/Images/Sunset.jpg"><img src="Engine/Docs/Images/Sunset.jpg" alt="Clouds that glow at sunset" height="125"></a>
 <br>
 <a href="Engine/Docs/Images/Planet.jpg"><img src="Engine/Docs/Images/Planet.jpg" alt="The sun over the edge of a planet" height="125"></a>
 <a href="Engine/Docs/Images/AboveTheClouds.jpg"><img src="Engine/Docs/Images/AboveTheClouds.jpg" alt="A sea of clouds from above" height="125"></a>
 <a href="Engine/Docs/Images/Crates.jpg"><img src="Engine/Docs/Images/Crates.jpg" alt="Two thousand tumbling crates" height="125"></a>
 <br>
 <sub>Every picture here is drawn by moon, in real time.</sub>
</div>

## 📦 What's inside
**🛠️ Make it**
- **Editor**: Scenes, prefabs, undo, and a Play button that runs the game right there.
- **Blockout**: Rooms, walls and stairs that you draw in a scene to try a level early.
- **Asset editors**: Materials, sprites, animations, input keys, game screens and data of your own.
- **Behaviors**: Small C++ scripts that you attach to things in a scene. moon finds them on its own.

**🎨 See it**
- **Renderer**: Vulkan, with lights in real-world units, sun shadows, exposure and bloom.
- **Sky**: Sunsets, clouds, fog with light shafts, stars and a moon, from the ground up to space.
- **Terrain**: Hills that you sculpt with brushes, start from a height map or make in code, with layers of material and holes for caves.
- **Water**: Rivers, lakes, an ocean and waterfalls.
- **Big scenes**: Thousands of copies of a model on screen, and nothing drawn that is hidden.

**🎮 Play it**
- **Physics**: Bodies, colliders and triggers, in 2D and in 3D.
- **Game basics**: Keyboard, mouse and gamepad, sound, menus and saved games, ready to use.

**📤 Ship it**
- **Zip Project**: One click makes a zip that a friend can play.
- **Insights**: A profiler that shows each frame, and the parts that made it slow.

## 🚀 Getting Started
You need Windows 10 or 11 and a graphics card with Vulkan. Nothing else: the first build downloads its own C++ compiler, .NET and some libraries, about 750 MB, into `Engine\Intermediate`.

1. **Clone** or download this repository.
2. Double-click `Engine\LaunchMoon.bat`. The first time, it builds the engine, which takes a few minutes. Get a coffee; after that, the Launcher opens at once.
3. Click **New Project**, then **Open in Editor**.

That's it. The [guides](https://mykaadev.github.io/moon/guides/) take you from here to a small finished game, a ship that collects coins, one short step at a time.

Want to look around first? Two samples come with moon. **Playground** is a small 3D game where you find coins in a valley, and **Sandbox** has a test scene for each part of the engine:

```bat
Engine\Build.bat --project Projects\Playground --run
Engine\Build.bat --project Projects\Sandbox --run
```

<details>
<summary><b>What's in this repository</b></summary>

| Folder | Content |
|---|---|
| `Engine/Source` | The engine, the editor and the Launcher |
| `Engine/Docs` | The guides, the technical pages and the tour |
| `Engine/Templates` | What a new game starts from |
| `Projects/Playground` | A small 3D game |
| `Projects/Sandbox` | The test scenes |

`Engine\BuildEngine.bat` builds the engine again after a change, without opening anything.
</details>

## 📚 Documentation
| | |
|---|---|
| 🌒 [**Guides**](https://mykaadev.github.io/moon/guides/) | Short steps, in order, from the first build to your own game |
| 🌓 [**Tour**](https://mykaadev.github.io/moon/tour/) | A walk through the engine's real source code, starting at `main()` |
| 🌔 [**Technical**](https://mykaadev.github.io/moon/technical/) | How each part of the engine works, to look things up |

## 🧭 Where moon is now
moon is still young. That means:
- Things change often. The guides always follow the newest version.
- Only Windows works.
- The [commits](https://github.com/mykaadev/moon/commits/main) show each change, and the [issues](https://github.com/mykaadev/moon/issues) show the known problems and tasks.

## ❤️ Credits
Thank you to everyone who builds with moon, tests it, breaks it and tells us.

<a href="https://github.com/mykaadev/moon/graphs/contributors"><img src="https://contrib.rocks/image?repo=mykaadev/moon"/></a>

## 📞 Support
moon is better with people around it. Here is how to be part of it:
- **Join the Discord.** Show what you make, ask anything, and share ideas.
- **Found a bug?** [Open an issue](https://github.com/mykaadev/moon/issues/new/choose). The form asks only what is needed to fix it.
- **Want to write code?** Pull requests are welcome. For something big, talk about it on Discord first, so no work is lost.
- **Tell a friend.** A ⭐ or a post helps other people find moon.
- **Keep it going.** If moon helps you, [buy me a coffee](https://buymeacoffee.com/mykaadev).

You can also reach out via the **[profile page](https://github.com/mykaadev)**.

<a href="https://discord.gg/pA5pJgSJb5"><img src="Engine/Docs/Images/Discord.png" alt="Join the moon Discord" width="320"></a>

## 📃 License
moon is free and open source. Make games with it, sell them, change the engine: no fees and no royalties.

[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)
