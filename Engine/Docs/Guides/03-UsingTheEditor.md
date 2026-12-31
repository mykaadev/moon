# 3. Using the Editor

**Guide 3 of 26** · Previous: [Creating a Project](02-CreatingAProject.md) · Next: [Adding Content](04-AddingContent.md)

In this guide, you open CoinPilot in the Editor and make its first scene. A **scene** is one place in your game, such as a level or a menu.

## Before you start

- Make the project from [guide 2](02-CreatingAProject.md).

## 1. Open the Editor

1. Open the Launcher and select **CoinPilot**.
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

<img src="Images/G03-View.png" align="right" width="240" alt="The view menu, with Look at 2D Plane ticked">

CoinPilot is a 2D game that you see from above. A new 2D project already shows it that way: rest the mouse on the film camera at the right of the Viewport's toolbar, and it says **View: 2D Plane**.

1. If it says *View: Perspective*, click it and select **Look at 2D Plane**.
2. Turn the mouse wheel to zoom.
3. Hold the right mouse button and drag to move the view.

In this view, the Y axis goes to the right and the X axis goes up.

## 3. Make a camera

Each thing in a scene is an **entity**. An entity has **components**, and each component gives it one ability. A Sprite component shows a picture, for example. A Camera component decides what the player sees.

Make an entity, then give it a camera:

<img src="Images/G03-PlaceHere.png" align="right" width="240" alt="The Place Here menu, with Empty Entity at the top">

1. Right-click in the Viewport.
2. Select **Place Here > Empty Entity**. The Outliner shows a new entity called *Entity*.
3. Press `F2`, type `Camera` and press `Enter`.
4. Find **Transform** in Details. Each entity has this component, which holds its place.
5. Set **Location** to `0`, `0`, `0`.
6. Click **Add Component** and select **Camera**.

<img src="Images/G03-AddComponent.png" align="right" width="300" alt="The Add Component list, with Sprite and Camera at the top">

<img src="Images/G03-Camera.png" align="right" width="300" alt="The camera's frame in the Viewport, 1778 by 1000">

The entity now has two components, and the Viewport shows the camera's frame. The frame is what the player sees.

> [!TIP]
> **Place Here > Camera** does steps 2 and 6 in one click.

## 4. Save the scene

1. Press `Ctrl S`.
2. Replace the name with `Field`.
3. Click **Save**.

## 5. Choose the first scene

A game starts in one scene, its **startup scene**. Make it *Field*:

<img src="Images/G03-StartupScene.png" align="right" width="400" alt="Settings, Scenes & Startup, with the Startup Scene picker open on Field">

1. Select **Edit > Settings**, or press `Ctrl ,`.
2. Click **Scenes & Startup** on the left.
3. Click the box next to **Startup Scene** and select **Field**.
4. Close Settings.

> [!TIP]
> Each button and menu item in the Editor is a **command**. Click **Search or run** in the top bar to search them all by name. Type `startup` and you find **Set as Startup Scene**, which does steps 1 to 3 for the open scene.

## 6. Play

1. Click **Play** at the top of the window, or press `Alt P`.
2. Press `Escape` to stop.

Play runs the game inside the Editor. The Viewport is empty now, because the scene has only a camera.

> [!NOTE]
> When you stop, the Editor asks if you want to keep the values that you changed during Play. All other changes are gone.

## Result

CoinPilot has a scene and a camera, and the game starts there. You can read more about the panels in [Editor](../Technical/Editor.md).

## Next

[Guide 4: Adding Content](04-AddingContent.md)
