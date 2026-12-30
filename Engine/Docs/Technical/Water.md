# Water

Rivers, lakes, an ocean and waterfalls. You see through the water to the ground below it. Your game can ask where the water is and how fast it flows.

## Put water in a scene

The [Terrain panel](Terrain.md#put-pieces-on-the-ground) has the water in its **Pieces**:

| Piece | How to place it |
| --- | --- |
| **River** | Click its points, from its spring down, and press `Enter`. It digs its own bed |
| **Lake** | Click along its shore, and click the first point again. It digs its own bed |
| **Ocean** | Click the ground. The water is as high as where you click, and reaches 10 km in every direction |
| **Waterfall** | Click the edge that the water falls from. It turns down the slope |

Water also works without a terrain. Make an entity, add a **Water** component and set its **Body**:

| Body | Surface |
| --- | --- |
| **Lake** | All that the entity's [spline](Splines.md) goes around, as high as its lowest point |
| **Rectangle** | Flat water around the entity: a pool, or an ocean with a large size |
| **River** | Along the entity's spline, as wide as its points |
| **Waterfall** | A sheet that falls from the entity, along its X |

## Put water in a 2D scene

The same component makes the water of a [2D scene](Rendering.md#make-the-scene-a-2d-scene). It covers what has its **Draw Order** or a lower one, and what is behind shows through it, bent by the waves.

![A lake between two shores in 2D, with a swimmer in it, a stream that flows into it and a lamp under water](Images/Water-2D.png)

In a scene seen from the side, you look at the water as if it were cut through, and the waves move its edge:

| Body | What you see |
| --- | --- |
| **Lake** | The spline is the bed, from one shore to the other. The water is as high as the lower shore |
| **Rectangle** | As wide as its **Size** along Y, and as deep as its **Depth** |
| **River** | A band along the spline, as deep as its points are wide |
| **Waterfall** | The sheet, as it faces you. Turn the entity so that its X points at the viewer |

The ground does not need to fit exactly. Give the ground a higher **Draw Order** than the water, and it hides what goes too far.

In a scene seen from above, all bodies have the same shape as in 3D. The water gets deeper with the distance from its shore, so you see the ground at the shore and foam along it. The lights of the scene shine on the waves.

![A pond in 2D seen from above, with a lamp that shines on its waves](Images/Water-2D-Above.png)

## Change how it looks

| Property | What it does |
| --- | --- |
| **Color** | The color of deep water |
| **Clearness** | How deep you see into it. Small for a muddy river, large for a clear lake |
| **Wave Height**, **Wave Length** | The size of the waves |
| **Flow** | How fast it flows down a river. `0` for a lake |
| **Foam** | Foam covers water less deep than this, and water that falls. `0` for no foam |
| **Roughness** | `0` for a mirror |
| **Level** | Moves the surface up or down |
| **Draw Order** | In a 2D scene, its place among the sprites: it covers those of the same order and of lower ones |

To make a mesh of your own look like water or glass, set the **Kind** of its material. See [glass and water](Rendering3D.md#glass-and-water).

## Ask for the water in code

```cpp
#include "Physics3D/Components/CBody3DComponent.h"
#include "Water/Subsystems/SWaterSubsystem.h"

const SWaterSubsystem* const Water = GetWorld().FindSubsystem<SWaterSubsystem>();
if (Water == nullptr)
{
    return;
}
const float Depth = Water->GetDepth(Location);
if (const TOptional<FWaterSurface> Surface = Water->FindSurface(Location); Surface.IsSet() && Depth > 0.0f)
{
    Body.Velocity += (Surface->Velocity - Body.Velocity) * DeltaTime;
}
```

`FindSubsystem` returns null until the world has its first water. `Body` is a **Body 3D** component that your code edits.

| Function | Result |
| --- | --- |
| `FindSurface(Point)` | The surface of the water that the point is in, or of the highest water below it |
| `GetDepth(Point)` | How deep the point is under water, in centimeters. `0` out of it |

Both work in a 2D scene too. Seen from above, a point has no height, so its depth is its distance from the shore.

Add `"Water"` to the `Dependencies` of your game module. To make a kind of water of your own, derive from `FWaterBody`. The [build finds it](Reflection.md#hold-a-value-of-any-type-of-a-kind), and it appears in **Body**. `GetPieces` and `MakePiece` give its surface, and `FindSurface` tells code where it is. For 2D scenes, `GetCuts` gives what one sees from the side, and `GetShoreDistance` how deep the water is from above.

## See where the water is

Turn on **Water Surfaces** in the **Show** menu, or type `show water` in the console. It draws where the surface of each water is and which way it flows, in 3D and in 2D scenes.

## How it works

The surface is a [mesh partition](MeshPartition.md): a long river has a piece about each 64 m, and all other water is one piece. The waves are only in the light, so also a large ocean needs few triangles. A river and a lake dig their beds with a [terrain modifier](Terrain.md#make-a-piece-of-your-own), so the ground follows when you move them.

The renderer draws water after all solid things. It copies the picture behind the water, bends it by the waves, and fades it into the color of the water with depth. The cost grows with the part of the picture that water fills.

In a 2D scene the water is drawn among the sprites. The renderer copies only the part of the picture that the water covers, just before it draws it. Water that follows other water uses the same copy when nothing was drawn between them.

## Limits

- The waves only tilt the surface for the light. They do not move it. In a 2D scene seen from the side they move its edge, but `FindSurface` does not know that.
- Water shows the solid things and the glass behind it, but no other water. In a 2D scene it shows all that was drawn before it.
- Water casts no shadow. The camera does not see a special picture under water.
- No foam appears where a waterfall lands.
- An ocean fills each hollow that lies below its surface.
- `FindSurface` and `GetDepth` do not find a waterfall.
- In a 2D scene seen from above, foam lies along the whole shore of a lake, also where a river flows into it.

## Source

The module is in `Engine/Source/Features/Water`, and its pieces for the Terrain panel are in `Engine/Source/Editor/WaterEditor`. The module does not need `Terrain`, so a game without a terrain can have water.
