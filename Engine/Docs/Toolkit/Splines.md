# Splines

A spline is a line through a few points that you place: the middle of a road, the course of a river, the shore of a lake. It bends smoothly from point to point. What uses the spline follows when you move a point.

![A river that follows its spline from a mountain down to a lake](Images/Splines-River.png)

The picture shows the scene `Terrain/LakeAndRiver` of the project Sandbox. Open it, select **River** in the **Outliner** and press `F`.

## Move the course of a river

1. Select the entity. Its line and its points show in the viewport.
2. Drag a point. It stays on the ground, and the river and its bed follow.
3. Hold `Shift` and drag to move the point up or down.
4. Click a point to select it. Two marks show beside it. Drag one to make the river wider there.

![A selected point with the marks of its width, and the Spline panel beside it](Images/Splines-Point.png)

| To | Do this |
| --- | --- |
| Add a point | Hold `Ctrl` and click the line |
| Delete a point | Select it and press `Del` with the mouse over the viewport |
| Make a sharp turn | Select the point and turn on **Sharp Corner** in the panel **Window > Spline** |
| Undo | Press `Ctrl+Z`. A drag is one step |

## Draw a new line

1. Make an entity and add a **Spline** component.
2. Open **Window > Spline** and turn on **Draw in the viewport**.
3. Click each point on the ground.
4. Press `Enter` to end the line. Or click the first point: then the line closes, as for a lake.

For a road, a river, a lake or a tunnel, you do not need these steps. The pieces of the [Terrain](Terrain.md) tool come with their spline.

## Let something move along it

A guard can walk along a spline, or a camera can fly along it. Your code asks for the place so many centimeters from the start. See [Use a spline in code](../Technical/Splines.md#use-a-spline-in-code).

## When something is wrong

| You see | Do this |
| --- | --- |
| No points in the viewport | Select the entity that has the **Spline** component, not its parent |
| A click selects something else | Click closer to the point, or select the entity again |
| The line jumps back at its end | Turn off **Closed** in the **Spline** panel |
| The river goes uphill | Hold `Shift` and drag its points, so that each one is lower than the one before |

## More

[Splines](../Technical/Splines.md) lists all properties and commands.
