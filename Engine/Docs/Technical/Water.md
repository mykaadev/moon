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

Add `"Water"` to the `Dependencies` of your game module. To make a kind of water of your own, derive from `FWaterBody` and [register it](Reflection.md#hold-a-value-of-any-type-of-a-kind) in your module. It then appears in **Body**.

## How it works

The surface is a [mesh partition](MeshPartition.md): a long river has a piece about each 64 m, and all other water is one piece. The waves are only in the light, so also a large ocean needs few triangles. A river and a lake dig their beds with a [terrain modifier](Terrain.md#make-a-piece-of-your-own), so the ground follows when you move them.

The renderer draws water after all solid things. It copies the picture behind the water, bends it by the waves, and fades it into the color of the water with depth. The cost grows with the part of the picture that water fills.

## Limits

- The waves only tilt the surface for the light. They do not move it.
- Water shows the solid things behind it, but no other water and no glass.
- Water casts no shadow. The camera does not see a special picture under water.
- No foam appears where a waterfall lands.
- An ocean fills each hollow that lies below its surface.
- `FindSurface` and `GetDepth` do not find a waterfall.

## Source

The module is in `Engine/Source/Features/Water`, and its pieces for the Terrain panel are in `Engine/Source/Editor/WaterEditor`. The module does not need `Terrain`, so a game without a terrain can have water.
