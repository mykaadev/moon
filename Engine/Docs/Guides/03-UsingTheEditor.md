# 3. Using the Editor

**Guide 3 of 13** · Previous: [Creating a Project](02-CreatingAProject.md) · Next: [Adding Content](04-AddingContent.md)

In this guide, you open CoinPilot in the Editor and make its first scene. A **scene** is one place in your game, such as a level or a menu.

## Before you start

- Make the project from [guide 2](02-CreatingAProject.md).

## 1. Open the Editor

1. Select **CoinPilot** in the Launcher.
2. Click **Open in Editor**.

A window with four main panels opens:

![The editor, with the Viewport in the middle, the Outliner and Details on the right, and the Content Browser below](Images/Guide-Editor.png)

| Panel | What it shows |
| --- | --- |
| **Viewport** | The scene itself |
| **Outliner** | A list of everything in the scene |
| **Details** | The values of the thing that you selected |
| **Content Browser** | The files of your project, such as pictures and sounds |

If you close a panel by accident, open it again from the **Window** menu.

## 2. Look from above

CoinPilot is a 2D game that you see from above, so make the Viewport show that.

1. Click the view button in the Viewport's toolbar. It shows the current view, such as *Perspective*.
2. Select **Look at 2D Plane**.
3. Turn the mouse wheel to zoom.
4. Hold the right mouse button and drag to move the view.

In this view, the Y axis goes to the right and the X axis goes up.

## 3. Add a camera

Each thing in a scene is an **entity**. An entity has **components**, and each component gives it one ability. A Sprite component shows a picture, for example. A Camera component decides what the player sees.

1. Right-click in the Viewport.
2. Select **Place Here > Camera**.
3. Find **Transform** in Details. This component holds the place of the entity.
4. Set **Location** to `0`, `0`, `0`.

## 4. Save the scene

1. Press `Ctrl S`.
2. Type `Field` as the name.
3. Click **Save**.

Now tell moon to start the game in this scene:

4. Press `Ctrl K`. This opens one search for assets, commands, settings and entities.
5. Type `startup`.
6. Select **Set as Startup Scene** and press `Enter`.

## 5. Play

1. Click **Play** at the top of the window, or press `Alt P`.
2. Press `Escape` to stop.

Play runs the game inside the Editor. The Viewport is empty now, because the scene has only a camera.

> [!NOTE]
> When you stop, the Editor asks if you want to keep the values that you changed during Play. All other changes are gone.

## Result

CoinPilot has a scene and a camera, and the game starts there. You can read more about the panels in [Editor](../Technical/Editor.md).

## Next

[Guide 4: Adding Content](04-AddingContent.md)
