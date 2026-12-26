# Splines

A spline is a line through points that you place, such as the middle of a road, the course of a river or the path of a guard. It bends smoothly from point to point.

## Draw a spline

1. Make an entity and add a **Spline** component. A road, a river, a lake or a tunnel from the [Terrain panel](Terrain.md#put-pieces-on-the-ground) has one already.
2. Select the entity. Its line and its points show in the viewport.
3. Drag a point to move it. A point on the ground follows it. Hold `Shift` to move a point up or down.

| To | Do this |
| --- | --- |
| Draw a new line | Open **Window > Spline** and turn on **Draw in the viewport**. Click each point, then press `Enter`. Click the first point to close the line |
| Add a point | Hold `Ctrl` and click the line |
| Delete a point | Select it and press `Del` with the mouse over the viewport |
| Make a sharp turn | Select the point and turn on **Sharp Corner** in the **Spline** panel |
| Set how wide a road is there | Select the point and drag one of the marks beside it. Or change its **Width** in **Details** |

Each change is one step to undo.

## Use a spline in code

`MSplinePath` works out places along the line:

```cpp
#include "World/Objects/MWorld.h"
#include "World/Splines/Components/CSplineComponent.h"
#include "World/Splines/Objects/MSplinePath.h"

const MSplinePath Path(Entity.GetComponent<CSplineComponent>());
const FVector Place = Path.GetPlace(DistanceWalked).Location;
```

The places are in the space of the entity. Give the constructor a transform to get them in another space.

| Function | Result |
| --- | --- |
| `GetPlace(Along)` | The place so many centimeters from the start |
| `FindNearest(Point)` | The place nearest to a point |
| `GetLength()` | How long the line is, in centimeters |

A place has a `Location`, a `Direction` and a `Width`. A path never changes, so workers can share one. Keep it, and do not make one each frame.

## Reference

### Spline

| Property | Default | Meaning |
| --- | --- | --- |
| `Points` | empty | The points, in order |
| `bClosed` | `false` | True when the line goes from the last point back to the first |

### Spline Point

| Property | Default | Meaning |
| --- | --- | --- |
| `Location` | `(0, 0, 0)` | Where it is, in the space of the entity |
| `Width` | `400` | How wide what follows the spline is here, in centimeters |
| `bCorner` | `false` | True for a sharp turn |

### Commands

| Command | What it does |
| --- | --- |
| `spline.draw` | Turns drawing on or off for the selected entity: each click adds a point at the end |
| `spline.addPoint --entity=Road --location=[0, 120, 0]` | Adds a point at the end, in the space of the entity. Inputs: `--width`, and `--point` for another place in the line, counted from 1 |
| `spline.deletePoint Road --point=2` | Deletes a point. Without `--point`, the last one |

## Source

The component and `MSplinePath` are in the module `World`, in `Engine/Source/Engine/World`. The tool is in `Engine/Source/Editor/SplineEditor`.
