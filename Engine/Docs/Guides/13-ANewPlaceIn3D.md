# 13. A New Place in 3D

**Guide 13 of 26** · Previous: [Automating the Editor](12-AutomatingTheEditor.md) · Next: [Walking Around](14-WalkingAround.md)

In this guide, you start *Island*, a small 3D game. You make its first place: ground, two crates, sunlight and a camera.

Guides 13 to 26 are the second course. Island grows from guide to guide, until the player explores a place that you made.

## Before you start

- Build moon, as in [guide 1](01-GettingStarted.md).
- Know the panels of the Editor from [guide 3](03-UsingTheEditor.md).

You do not need the CoinPilot project.

## 1. Make the project

1. Click **New Project** in the Launcher.
2. Click the **Blank** template and type `Island` in **Name**.
3. Click **Create Project**.
4. Select **Island** on the **Projects** page, then click **Open in Editor**.

> [!TIP]
> The **3D Third Person** template starts with a finished level and a character. In this course you make both yourself, so that you know each part.

## 2. Look in 3D

An empty scene shows the flat view of a 2D game. Change that first.

1. Click the film camera at the right of the Viewport's toolbar and select **Perspective**.
2. Try these ways to move the view:

| To | Do this |
| --- | --- |
| Look around | Drag with the right mouse button |
| Fly | Hold the right mouse button and press `W` `A` `S` `D`. `E` goes up and `Q` goes down |
| Turn around a point | Hold `Alt` and drag with the left mouse button |
| Go closer or farther | Turn the mouse wheel |
| Go to the selected entity | Press `F` |

In 3D, X goes forward, Y goes to the right and Z goes up. All sizes are in centimeters.

## 3. Add sunlight

A 3D game without light is black, so begin with the light.

1. Right-click in the Viewport and select **Place Here > Light > Directional Light**. The Outliner calls it *Sun*.
2. Right-click again and select **Place Here > Light > Sky Light**. It lights the places that the sun does not reach.

It makes no difference where you put these two. They light the whole scene, and only the **Rotation** of the sun counts.

## 4. Lay the ground

Each project has some simple shapes to build with.

1. In the Content Browser, click `Prefabs` below `Blockout`.
2. Drag **Block** into the Viewport.
3. Press `F2`, type `Ground` and press `Enter`.
4. Set its values in Details:

| Field | Value |
| --- | --- |
| **Location** | `0`, `0`, `-50` |
| **Scale** | `40`, `40`, `1` |
| **Material**, in **Static Mesh** | `Ground` |

A block is 1 m wide. The ground is now 40 m wide and 1 m thick, and its top is at height 0. Each square on it is 1 m.

## 5. Put two crates on it

1. Drag **Block** onto the ground and call it `Crate`.
2. Press `End`. The crate now stands on the ground, and not halfway in it.
3. Set its **Tint** to `#D98E4A`, a light brown.
4. Press `F` to go to it.
5. Press `Ctrl D` to make a copy. Drag the blue arrow up until the copy stands on the first crate.
6. Press `E`. Rings replace the arrows. Drag the blue one to turn the copy a little.

`W`, `E` and `R` change between moving, turning and scaling.

## 6. Add a camera

1. Move the view until you like the picture.
2. Click the film camera in the toolbar and select **Add Camera Here**.

The new camera sees what you see. The game shows the scene through it.

## 7. Save and play

1. Press `Ctrl S`, type `Island` and click **Save**.
2. Select **File > Set as Startup Scene**, so that the game starts here.
3. Press `Alt P`.

![Two brown crates on a green field, one turned on top of the other](Images/Guide-NewPlace.png)

4. Press `Escape` to stop.

## Result

You have a 3D scene with ground, light and a camera. [3D Rendering](../Technical/Rendering3D.md) tells you more about meshes, and [Gameplay Parts](../Technical/Gameplay.md#basic-shapes) about the simple shapes and their colors.

## Next

[Guide 14: Walking Around](14-WalkingAround.md)
