# Outlines

Some shapes are not a box or a circle: a hill, a rock, a slope with a dent. You give such a shape its corners in the viewport.

![A hill in the viewport with a square on each corner of its outline](Images/Outlines-Hill.png)

The picture shows the scene `Physics2D/Platforms` of the project Sandbox. Open it, select **Hill** in the **Outliner** and press `F`.

## Give a collider the shape of a hill

1. Select an entity of a 2D scene.
2. Click **Add Component** and choose **Collider 2D**.
3. Set **Shape** to **Polygon**. A square shows in the viewport.
4. Drag its corners to where the ground is.
5. Hold `Ctrl` and click a side to add a corner there. You can drag it at once.

![The mouse on a side, where Ctrl and a click add a corner](Images/Outlines-Add.png)

| To | Do this |
| --- | --- |
| Move a corner | Drag it |
| Add a corner | Hold `Ctrl` and click a side |
| Delete a corner | Click it, keep the mouse over the viewport and press `Delete`. The last three stay |
| Stop a drag | Press `Esc` |
| Undo | Press `Ctrl+Z`. A drag is one step |

When the location snap of the viewport is on, corners land on its grid. So the corners of two entities can meet exactly.

> [!NOTE]
> The sides must not cross each other. The collider has no shape before you move or add the first corner.

## Let characters jump up through it

Turn on **One Way** in the **Collider 2D**. A character then jumps through from below, and stands on it when it comes down. This works with every shape, such as the box of a ledge.

## Type the corners

**Points** in the **Details** panel lists the same corners as numbers, in centimeters from the entity.

## Make it work for your own component

Give a list of points the marker `Outline`, and it has the same handles:

```cpp
MPROPERTY(EditAnywhere, Outline, Units("cm"))
TArray<FVector2> Points;
```

The points are on the 2D plane of the scene, and turn with the entity. The scale of the entity does not change them.
