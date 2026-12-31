# Blockout

Before a level is pretty, you want to know whether it is fun. In **Blockout** mode you draw its rooms, stairs and pillars with the mouse, press **Play**, and walk through them at once. All of it stays easy to change.

![A room with two walls, a door, a window, stairs, two pillars, an arch and a ramp, all in plain gray](Images/Blockout-Level.png)

## Start

In the bar at the top of the viewport, click the button with the cube, or press `Alt 3`. The **Blockout** panel opens on the left.

![The Blockout panel with the rows Draw, Result and Change](Images/Blockout-Panel.png)

| Row | What it is for |
| --- | --- |
| **Draw** | The shapes: box, ramp, stairs, cylinder, cone, arch and outline |
| **Result** | What becomes of the shape: a new mesh, a part of another mesh, or a hole in it |
| **Change** | What you drag: the whole object, its faces, its edges or its points |

Put the mouse on a button to read its name. The blue text at the bottom of the panel always says what the mouse does now.

## Draw a box

1. Click **Box**.
2. Drag over the ground for what the box covers, and release the button.
3. Move the mouse up for the height, and click.

![A gray box on the grid, drawn with the mouse](Images/Blockout-Box.png)

All sizes keep to the **Grid**, 50 centimeters at first. The lines on the surface are one meter apart, so you see how large everything is. Hold `Ctrl` while you draw to leave the grid.

## Pull and push faces

1. In the row **Change**, click **Faces**.
2. Drag a face. It moves in and out.
3. Hold `Shift` and drag to pull a new part out of it.

To make walls around a hollow, select the top, click **Inset** for a smaller face inside it, and drag that one down.

![The box with a face pulled down in its middle, so that it has walls](Images/Blockout-Face.png)

**Edges** and **Points** work the same way. They move over the ground, or up and down with `Shift`.

![The mesh with one side moved out](Images/Blockout-Room.png)

## Draw any outline

1. Click **Outline**.
2. Click each corner on the ground.
3. Click the first corner again, or press `Enter`.
4. Move the mouse up for the height, and click.

![A low block with four uneven corners beside the first mesh](Images/Blockout-Outline.png)

## Cut a door

1. Click **Box**, and in the row **Result** click **Cut**.
2. Drag on the wall for the size of the door.
3. Push the shape into the wall with the mouse, and click.

![A hole in the wall, seen from outside](Images/Blockout-Door.png)

Every shape can cut: a cylinder makes a round window. Click **New** afterwards, or the next shape cuts too.

## Walk through it

Press **Play**. Blockout meshes are solid, so characters stand on them and cannot walk through walls. To let something pass, select the mesh and turn off **Collides** in **Details**.

When you know that the level works, replace the plain meshes one by one with your real models.

## When something is wrong

| You see | Do this |
| --- | --- |
| A click draws and does not select | Press `Esc` to put the shape away. To leave Blockout mode, select **Select** in the menu at the top left of the viewport |
| The next shape is a hole | Click **New** in the row **Result** |
| The shape becomes part of another mesh | Click **New** in the row **Result** |
| **Cut** does not work | The mesh has a hole from a deleted face. Undo until it is closed |
| Sizes jump | Make the **Grid** smaller, or hold `Ctrl` while you draw |
| You went too far | Press `Ctrl Z`. Each step undoes |

## More

[Blockout](../Technical/Blockout.md) lists every button and command, and shows how to add a shape of your own. For ground with hills, see [Terrain](Terrain.md).
