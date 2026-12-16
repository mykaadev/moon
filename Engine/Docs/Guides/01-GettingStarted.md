# 1. Getting Started

**Guide 1 of 13** · Next: [Creating a Project](02-CreatingAProject.md)

In this guide, you build moon and play a sample game. You need about half an hour, and most of it is the computer's work.

The thirteen guides are one course. From guide 2 to guide 11, you make *CoinPilot*, a small 2D game. The player flies a ship and collects coins.

## Before you start

You need a Linux computer with:

- A graphics card and a driver that supports Vulkan, the graphics system that moon uses.
- Git.
- GCC 16.2 or newer, a C++ compiler.
- CMake 3.30 or newer, and Ninja. These two tools run the build.

You must also know basic C++. You do not need experience with a game engine.

> [!NOTE]
> On Windows, use `Engine\Build.bat` with the same options. You do not need to install GCC, CMake or Ninja: the first build downloads them. This course uses Linux.

## 1. Download moon

1. Open a terminal.
2. Download moon and go into its folder:

```sh
git clone https://github.com/mykaadev/moon.git
cd moon
```

Stay in this folder. Each terminal command in the course starts from here.

## 2. Build the Launcher

The **Launcher** is the program that makes, builds and opens your games.

1. Build the Launcher and open it:

```sh
Engine/Build.sh --run
```

The first build downloads some libraries and compiles the engine, so it takes several minutes. Later builds are much faster.

When the build is complete, the Launcher opens. Its **Projects** page shows the sample games:

![The Launcher with a list of projects on the left and the selected project's buttons on the right](Images/Guide-Launcher.png)

If the build stops, look at the **Toolchain** card or at the last lines in the terminal. Usually a tool is missing or too old.

## 3. Play a sample

1. Select **Playground** in the list.
2. Select **Development**. This is the usual type of build: fast, and with the tools to find mistakes.
3. Click **Build & Run**.

The **Output** area shows the build. Then the game opens:

![A small blue figure in a green valley, with a rocket on its left and two huts on its right](Images/Guide-Playground.png)

4. Walk with `WASD` and look around with the mouse.
5. Go to the rocket and press `E` to get in. Hold `Space` to fly up, and press `R` to fly home.
6. Press `Escape` to leave.

## Result

You have a Launcher and a game that runs. Your computer is ready for the rest of the course.

## Next

[Guide 2: Creating a Project](02-CreatingAProject.md)
