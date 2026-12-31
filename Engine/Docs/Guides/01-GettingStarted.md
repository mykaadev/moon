# 1. Getting Started

**Guide 1 of 26** · Next: [Creating a Project](02-CreatingAProject.md)

In this guide, you build moon and play a sample game. You need about half an hour, and most of it is the computer's work.

The guides are two courses. From guide 2 to guide 11, you make *CoinPilot*, a small 2D game. The player flies a ship and collects coins. From guide 13 on, you make *Island*, a 3D game, where the player explores a place that you built.

## Before you start

You need a Windows 10 or 11 computer with a graphics card that supports Vulkan, the graphics system that moon uses. Install the newest driver of the card.

There is nothing to install: the first build gets the tools that it needs.

You can make scenes without any code. From guide 5 you write C++, so you must know the basics of it. You do not need experience with a game engine.

## 1. Download moon

1. Open [moon on GitHub](https://github.com/mykaadev/moon).
2. Click **Code**, then **Download ZIP**.
3. Unpack the file, for example into your `Documents` folder. Keep the path short, such as `C:\moon`: Windows refuses paths over 260 letters, and the build's files sit deep inside. The build warns you when the path is too long.

The folder that contains `Engine` is the `moon` folder of this course. If you use Git, clone the repository instead.

## 2. Open the Launcher

The **Launcher** is the program that makes, builds and opens your games.

1. Open the `moon` folder in File Explorer, then the `Engine` folder.
2. Double-click `LaunchMoon.bat`.

The first time, moon is not built yet, so `LaunchMoon.bat` builds it first. It downloads the tools and some libraries, about 750 MB, and compiles the engine. This takes several minutes, and happens one time. After that, `LaunchMoon.bat` opens the Launcher at once.

When the build is complete, the Launcher opens. Its **Projects** page shows the sample games:

![The Launcher with a list of projects on the left and the selected project's buttons on the right](Images/Guide-Launcher.png)

If the build stops, its window stays open. Read the last lines: usually the network failed, and it is enough to run `LaunchMoon.bat` again.

## 3. Play a sample

1. Select **Playground** in the list.
2. Select **Development**. This is the usual type of build: fast, and with the tools to find mistakes.
3. Click **Build and Play Game**.

The **Output** area shows the build. Then the game opens, and the Launcher closes:

![A small blue figure in a green valley, with a rocket on its left and two huts on its right](Images/Guide-Playground.png)

4. Walk with `WASD` and look around with the mouse.
5. Go to the rocket and press `E` to get in. Hold `Space` to fly up, and press `R` to fly home.
6. Press `Escape` to leave.

To open the Launcher again, double-click `LaunchMoon.bat`.

## Result

You have a Launcher, and you played a game. Your computer is ready for the rest of the course.

## Next

[Guide 2: Creating a Project](02-CreatingAProject.md)
