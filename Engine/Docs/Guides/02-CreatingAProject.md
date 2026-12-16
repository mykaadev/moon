# 2. Creating a Project

**Guide 2 of 13** · Previous: [Getting Started](01-GettingStarted.md) · Next: [Using the Editor](03-UsingTheEditor.md)

In this guide, you make a new project called *CoinPilot* and run it. It is an empty game for now, but it is yours.

## Before you start

- Finish [guide 1](01-GettingStarted.md).
- Open the Launcher. If you closed it, run `Engine/Build.sh --run` again.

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
2. Select **Development**.
3. Click **Build & Run**.

A dark, empty window opens. That is correct: a new game has nothing to show.

4. Press `Escape` to close it.

## 3. Look at the files

Open the folder `Projects/CoinPilot`. These are the parts that you will use:

```
CoinPilot/
├─ CoinPilot.project                  the name and the settings of the game
├─ Content/                           pictures, sounds and everything that is not code
│  ├─ Input/Play.input                the keys of the player
│  └─ Shapes/                         a box, a ball and more, to build a 3D level with
└─ Source/CoinPilot/Private/
   ├─ MCoinPilotModule.cpp            the list of the types that your code adds
   └─ Game/
      ├─ MCoinPilotGame.h
      └─ MCoinPilotGame.cpp           the code that starts with the game
```

The build adds two more folders, `Intermediate` and `Binaries`. You never change files there.

Open `MCoinPilotGame.cpp` in your code editor. It has two functions:

| Function | When moon calls it |
| --- | --- |
| `OnStart` | One time, when the game starts |
| `OnUpdate` | Many times each second, while the game runs |

The `OnUpdate` function is the one that closes the game:

```cpp
if (Application.GetSubsystem<MInput>().WasKeyPressed(EKey::Escape))
{
    Application.RequestExit();
}
```

> [!TIP]
> Names in moon start with a letter that shows their type. `M` is a class with its own state, `F` is plain data, and `E` is a list of choices.

## Result

You have a project that builds and runs. Next, you open it in the Editor and put something in it.

## Next

[Guide 3: Using the Editor](03-UsingTheEditor.md)
