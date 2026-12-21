# Terrain

A terrain is a large area of ground, such as hills or the surface of a moon. You sculpt it with brushes in the viewport, start it from a grayscale image, or make it in code. You can see it and stand on it, and you can cut holes in it for caves.

## Make a terrain

1. In the editor, make an entity and add a **Terrain** component. It starts as flat ground.
2. Set **Size** to the width and length of the ground, in centimeters.
3. Set **Resolution** to the number of points along each side. More points give finer shapes.
4. Open **Window > Terrain**, and turn on **Sculpt in the viewport**.
5. Select a brush, and drag over the ground with the left button.

Set **Size** and **Resolution** before you sculpt. The sculpt keeps the number of points that it began with.

## Sculpt the ground

While **Sculpt in the viewport** is on, a ring shows the brush on the ground. The left button works the brush, and does not select. The right button and the wheel move the view as usual.

| Brush | What it does |
| --- | --- |
| **Raise** | Pushes the ground out |
| **Lower** | Pushes the ground in |
| **Smooth** | Evens out bumps |
| **Flatten** | Moves the ground to the plane where the stroke began |
| **Noise** | Adds bumps. **Bump Size** sets how large they are |
| **Erase** | Takes back what the brushes did, down to the height image or the flat ground |

| Setting | What it does |
| --- | --- |
| **Radius** | How far the brush reaches, in meters |
| **Strength** | How fast it works |
| **Falloff** | How much of the radius fades out. The inner ring shows where the fade begins |
| **Along the Ground** | On: pushes the way the ground faces, so that a cliff can lean out. Off: only up and down |

Hold the button to work longer on a place. Hold `Shift` to switch between **Raise** and **Lower**. Press `Esc` to take back the stroke before you release the button. `Ctrl Z` takes back a whole stroke.

With several terrains, the brush works on the one under the mouse. Select one to work only on it.

The first stroke makes a **Terrain Sculpt** asset beside the height image, or in `Content/Terrain`, and sets **Sculpt** to it. Each stroke saves this file at once. When you undo the first stroke, the empty file stays, and the next stroke uses it again.

Two terrains with the same **Sculpt** have the same shape. To change only one of them, duplicate the asset first.

## Start from an image

1. Make a 16-bit grayscale PNG in an image editor. Black is the lowest ground and white is the highest.
2. Put it in the `Content` folder of your project.
3. Set the **Heights** of the terrain to your image.
4. Set **Height Range** to the heights of black and white, in centimeters.

The image sets the number of points. You can sculpt on top of it: the image does not change, and the sculpt keeps only the difference.

Use an image with 257, 513 or 1025 pixels on each side. These sizes divide evenly into the squares that the engine draws.

An 8-bit image has only 256 heights, so its hills look like stairs. This is the reason for 16 bits.

## Common tasks

### Choose how detailed the ground is

The detail comes from the number of points and the size of the ground. For example, 513 points over 512 meters give one point each meter. For finer ground, use a larger image, a larger **Resolution** or a smaller size.

A large terrain with fine detail takes much memory. Set **Detail Distance**, such as to 20000, and the parts of the ground that are farther from the camera give up their finest detail while you play.

### Make the ground in code

A game can make its terrain when a level starts, such as from the noise of [Procedural Content](ProceduralContent.md):

```cpp
#include "Terrain/Library/FTerrainFill.h"
#include "Terrain/MTerrainSculpts.h"

MTerrainSculpts& Sculpts = GetSubsystem<MTerrainSculpts>();
TResult<FTerrainGround> Ground = Sculpts.GetGround(Terrain.GetComponent<FTerrainComponent>());
ENGINE_RETURN_IF_ERROR(Ground);

FTerrainFill::Shape(*Ground, [&](const FVector& Point)
{
    return FVector(Point.X, Point.Y, FNoise::Sample(Hills, Seed, FVector2(Point.X, Point.Y)) * 5000.0f);
}, Jobs);
FTerrainFill::Carve(*Ground, River, FTerrainCarve(), Jobs);
Sculpts.Show(Terrain, *Ground);
```

| Function | What it does |
| --- | --- |
| `FTerrainFill::Shape` | Moves each point to where your function says. It can move points to the side too |
| `FTerrainFill::SetHeights` | Takes the heights from a `TGrid2D<float>` |
| `FTerrainFill::Carve` | Cuts a tube of `FTubes` into the ground: a canyon, a river bed, or a road with `bFlat` |
| `FTerrainBrushes::Apply` | Works a brush at a place, such as for a crater |
| `MTerrainSculpts::Show` | Shows the ground on the terrain. It never changes the asset that you sculpted |

You can call `Show` again at any time. Only the parts of the ground that changed are built again, together with their collision.

### Give the ground a surface

Without a surface, the ground is white. In the **Material** properties of the terrain:

1. Add an item to **Layers**.
2. Set **Base Color** to an image of the surface, such as sand.
3. Set **Tiling** to the number of times that the image repeats across the terrain.

To mix up to four surfaces, add more layers. Then set **Layer Weights** to an image that covers the whole terrain. Its red channel shows where layer 1 is, green shows layer 2, blue shows layer 3, and alpha shows layer 4.

To put a grid on the ground, or to choose how it shines, set **Material** to a [material file](Rendering3D.md#give-a-mesh-another-material), such as `Blockout`. The layers multiply its color, so use a light one. A terrain without layers also shows the images of the material, repeated `Tiling` times across it.

To add color that changes over a large distance, set **Color Map** to an image that covers the whole terrain. It tints the layers.

### Cut a hole

For a cave or a tunnel:

1. Make an entity as a direct child of the terrain.
2. Add an **Area** component.
3. Set **Radius** to the size of the hole. For a long hole, also set **Length**.

Bodies fall through the hole. Its edge follows the squares of the ground, so cover the edge with a mesh, such as rocks.

### Find the ground below a point

Use a ray from above:

```cpp
const FVector Down = Location - FVector::Up() * 10000.0f;
const TOptional<FHit3D> Hit = Physics->CastRay(Location, Down);
```

`Hit->Entity` is a child that the terrain makes for its collision. `Hit->Entity.GetParent()` is the terrain. See [3D Physics](Physics3D.md).

## Reference

### Terrain

| Property | Default | Meaning |
| --- | --- | --- |
| `Heights` | empty | The 16-bit grayscale image. Its top row is at -X and its left column is at +Y. Without one, the ground is flat |
| `Sculpt` | empty | What the brushes changed. The first stroke makes it |
| `Resolution` | `257` | The points along each side of ground without a height image, from 5 to 4097 |
| `Size` | `(10000, 10000)` | The size along X and Y, in centimeters. The entity is at the center |
| `HeightRange` | `(0, 1000)` | The heights of black and white, in centimeters, measured from the entity |
| `ChunkQuads` | `64` | The number of squares along one side of a chunk, as a power of two from 4 to 256 |
| `DetailError` | `0` | Far chunks leave detail out of memory when it changes a large picture by less than this many pixels. `1` looks the same as full detail. `0` keeps all of it |
| `Material` | empty | The material under the layers. Without one, the ground is plain white |
| `Layers` | empty | Up to four surfaces |
| `LayerWeights` | empty | The image that mixes the layers |
| `ColorMap` | empty | The image that tints the whole terrain |
| `Friction` | `0.8` | The grip of the ground. `0` is ice |

### Commands

| Command | What it does |
| --- | --- |
| `terrain.sculpt --on=true` | Turns sculpting in the viewport on or off |
| `terrain.brush --kind=Noise --radius=500 --strength=0.5` | Sets the brush. Also takes `--falloff`, `--bumps` and `--along-ground` |
| `terrain.stroke --entity=Ground --from=0,-800 --to=0,800 --time=2` | Works the brush along a line, in the space of the terrain. It is one step to undo |

### Area

| Property | Default | Meaning |
| --- | --- | --- |
| `Radius` | `1000` | The radius, or half the width of a strip, in centimeters |
| `Length` | `0` | The length of a strip, along the forward direction of the entity |

## How it works

1. The engine takes the height image or the flat ground, moves the points by the sculpt, and cuts the holes.
2. It makes [3D physics](Physics3D.md) colliders from the result, before the first physics step.
3. It divides the ground into square chunks, the pieces of a [mesh partition](MeshPartition.md), and builds their meshes on worker threads.
4. It draws far chunks with fewer triangles.

A sculpt holds how far each point moved, in tiles of 16 by 16 points. A tile that nobody touched takes no memory. A stroke builds only the chunks that its tiles touch, and the others keep their meshes. Undo keeps the old tiles, not a copy of the whole ground.

The chunks are child entities. A scene does not save them.

## Debug

Type `show areas` in the command bar to see the outline of each hole. `show colliders` draws the collision of the ground. If the ground does not appear, read the log. It tells you the cause.

## Limits

- A cliff can lean out, but the ground is one sheet: it cannot have a tunnel or an arch. Cut a hole and use a mesh for one.
- No brush paints the layers. Paint **Layer Weights** in an image editor.
- The brush measures in the space of the terrain. On a terrain with a scale, its radius scales too.
- The sculpt keeps its own number of points. A height image of another size gets less exact below it.
- A chunk with a hole always draws with full detail. Keep the number of those chunks small.
- A sensor does not find the ground of a height image without a sculpt.

## Source

| Type | Responsibility |
| --- | --- |
| `MTerrain` | Makes the ground |
| `MTerrainSculpts` | Keeps the sculpts, and shows ground made in code |
| `FTerrainBrushes` | The brushes |
| `FTerrainFill` | Shapes ground from code |
| `FTerrainSurface` | Points, heights and rays on the ground |
| `FTerrainChunks` | Builds the mesh of one chunk |
| `STerrainPanel` | The Terrain panel of the editor |

The module is in `Engine/Source/Engine/Terrain`, and the panel is in `Engine/Source/Editor/TerrainEditor`.
