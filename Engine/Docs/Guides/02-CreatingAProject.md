# 2. Creating a Project

**Guide 2 of 12** · Previous: [Getting Started](01-GettingStarted.md) · Next: [Using the Editor](03-UsingTheEditor.md)

In this guide, you make a new project called *CoinPilot* and open it. It is an empty game for now, but it is yours.

## Before you start

- Finish [guide 1](01-GettingStarted.md).
- Open the Launcher: double-click `Engine\LaunchMoon.bat`. It closes each time that it starts a game or the Editor.

## 1. Make the project

1. Click **New Project** in the Launcher.
2. Click the **Blank** template. The other one starts with a 3D level, and this game is in 2D.
3. Type `CoinPilot` in **Name**.
4. Keep the **Folder** that the Launcher gives. It is the `Projects` folder of moon.
5. Click **Create Project**.

![The New Project page, with the name, the folder and the files that it will create](Images/Guide-NewProject.png)

> [!NOTE]
> Use the name `CoinPilot` exactly. The code in the next guides uses it.

## 2. Run it

1. Select **CoinPilot** on the **Projects** page.
2. Click **Play Game**.

A dark, empty window opens. That is correct: a new game has nothing to show.

3. Press `Escape` to close it.

## 3. Look at the files

Open the folder `Projects\CoinPilot`. A new project is small:

```
CoinPilot/
├─ CoinPilot.project          the name and the settings of the game
└─ Content/                   pictures, sounds and everything that is not code
   ├─ Input/Play.asset        the keys of the player
   └─ README.md               which files you can put in Content
```

The files whose names start with a dot, such as `.gitignore`, are for Git and for code editors.

There is no code yet, so there is nothing to build. You add code in [guide 5](05-YourFirstBehavior.md).

> [!TIP]
> Double-click `CoinPilot.project` to open the game in the Editor, without the Launcher. You can also move the folder to any other place.

## Result

You have a project that runs. Next, you open it in the Editor and put something in it.

## Next

[Guide 3: Using the Editor](03-UsingTheEditor.md)
