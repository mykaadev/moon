# 15. Building Rooms

**Guide 15 of 26** · Previous: [Walking Around](14-WalkingAround.md) · Next: [Light and Sky](16-LightAndSky.md)

In this guide, you build a small house with a door, a window, a roof and stairs. You draw it with the mouse, in **Blockout** mode.

A **blockout** is a level in plain shapes. You find out if a place is fun before anybody makes it pretty.

## Before you start

- Make a player that walks, as in [guide 14](14-WalkingAround.md).
- Look at the panel of the mode in [Blockout](../Toolkit/Blockout.md), if you like. This guide uses only some of its buttons.

## 1. Draw the walls

1. Press `Alt 3`, or click the button with the cube at the top left of the Viewport. This starts **Blockout** mode, and its panel opens on the left.
2. Look at the ground beside the crates. In **Blockout** mode you still move the view with the right mouse button.
3. Click **Box** in the row **Draw**.
4. Drag over the ground: 6 m long and 6 m wide. Each square is one meter, and the panel shows the size.
5. Move the mouse up until the box is 3 m high, and click.

Now make it hollow:

6. Click **Faces** in the row **Change**, and click the top of the box.
7. Click **Inset**. A smaller face appears inside the top.
8. Drag that face down to the ground.

You have four walls, open to the sky. In the Outliner, call the entity `House`.

## 2. Cut a door and a window

1. Click **Box**, and click **Cut** in the row **Result**.
2. Drag on the wall that looks to the player: 1 m wide and 2 m high, from the ground up.
3. Push the shape into the wall with the mouse until it is through, and click.
4. Do the same on the next wall for a window: 1 m wide and 1 m high, one meter above the ground.

> [!TIP]
> The sizes keep to the **Grid**, 50 cm at first. The player is 1.8 m high and 0.7 m wide, so a door of 1 m by 2 m is large enough.

## 3. Put a roof on it

1. Click **New** in the row **Result**. The next shape is then a mesh of its own, and not a hole.
2. Click **Box**, and drag over the top of the walls, a little wider than the house.
3. Move the mouse up by 50 cm, and click. Call the new entity `Roof`.

The roof is an entity of its own for a reason: click the eye beside it in the Outliner to look into the house while you work.

## 4. Add stairs

1. Click **Stairs**.
2. Drag on the ground beside the house, from where the stairs begin to where they end: 3 m long and 1 m wide.
3. Move the mouse up to 3 m, and click.
4. Press `Esc` to put the shape away.

## 5. Walk through it

1. Press `Alt 1` to go back to **Select** mode, so that a click selects again.
2. Press `Ctrl S`, then `Alt P`.
3. Go through the door, look out of the window, and go up the stairs onto the roof.

![A gray house with a door, a window and a wide roof, beside two crates](Images/Guide-House.png)

All of it is solid by itself. Is the door too narrow, or the room too small? Press `Escape`, start **Blockout** mode, select the house, click **Faces**, and drag a wall. This is why you build with plain shapes first.

## When something is wrong

| You see | Do this |
| --- | --- |
| The next shape is a hole | Click **New** in the row **Result** |
| A click draws and does not select | Press `Esc` to put the shape away |
| The player cannot walk up the stairs | Make them longer. A step of up to 40 cm is no problem |
| Something went wrong | Press `Ctrl Z`. Each step undoes |

## Result

There is a house on the island. [Blockout](../Technical/Blockout.md) lists all buttons, and the commands that do the same.

## Next

[Guide 16: Light and Sky](16-LightAndSky.md)
