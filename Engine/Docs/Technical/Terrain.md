# Terrain

A terrain is a large area of ground, such as hills or the surface of a moon. You sculpt and paint it with brushes, put hills, roads, rivers and caves on it that stay movable, start it from a grayscale image, or make it in code. You can see it and stand on it.

## Make a terrain

1. In the viewport, click the button with the mountain. This starts Terrain mode, and its panel opens on the left.
2. Set **Size** and **Points**, and click **Make a Terrain**.
3. Drag over the ground with the left button.

You can also press `Alt 2`, or type `mode.terrain` in the command bar. To stop, select **Select** in the menu at the top left of the viewport.

Put the mouse on a button to read what it does. The panel has three parts, each with a button at the top:

| Part | What you do there |
| --- | --- |
| **Sculpt** | Shape the ground with brushes |
| **Paint** | Paint surfaces, such as sand and rock |
| **Pieces** | Put hills, roads, caves and water on the ground. You can move them later |

**Size** is the length of each side, 500 m at first. **Points** is the number of points along each side: 513 of them over 500 m give a point about each meter. The new terrain is flat and has four plain surfaces: Grass, Rock, Sand and Dirt.

To change the two numbers later, select the terrain and set **Size** and **Resolution** in **Details**. Do this before you sculpt: the sculpt keeps the number of points that it began with.

## Sculpt the ground

A ring shows the brush on the ground. The left button works the brush, and does not select. The right button and the wheel move the view as usual.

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

## Paint the ground

1. In the Terrain panel, click **Paint**.
2. Select a surface in the list, or click **Add Surface** for a new one.
3. Drag over the ground.

The list shows the **Layers** of the terrain. A terrain can have 16 of them. The first one covers all ground that nothing else covers.

| Setting | What it does |
| --- | --- |
| **Steepest**, **Flattest** | Paint only ground whose slope is between these, in degrees. For example, paint rock only where it is steeper than 35 |

**Unpaint** takes back what the brush painted. Hold `Shift` to switch between **Paint** and **Unpaint**. The paint is in the same file as the sculpt.

## Put pieces on the ground

A piece is an entity that changes the ground while it is there. Move it, and the ground follows. Delete it, and the ground is as it was. It never changes your sculpt.

1. In the Terrain panel, click **Pieces**, and click a piece.
2. Click the ground.
3. For a piece that follows a line, such as a road, click each point of the line, and press `Enter`. For a lake, click the first point again.

| Group | Pieces |
| --- | --- |
| **Shape** | Hill, Mountain, Hollow, Flat Ground, Hills Everywhere, Road |
| **Caves and Arches** | Tunnel, Cave, Arch, Cellar |
| **Water** | River, Lake, Ocean, Waterfall. See [Water](Water.md) |

The line of a road, a river or a tunnel is a [spline](Splines.md). Select the entity to move its points, to add one or to set its width.

### Change the order

The panel lists the pieces that change the ground. They work from the top to the bottom, so a road below a mountain in the list cuts through it. Tunnels, caves, arches and cellars have a list of their own, and work after all the others. The arrows move a piece up or down. The switch turns it off, but keeps it.

### Make a piece of your own

A piece is an entity with a **Terrain Modifier**, under the terrain. The modifier has an area and a list of actions:

| Area | The ground that it works on |
| --- | --- |
| **Circle**, **Box** | Around the entity |
| **Along Spline** | A strip as wide as the points of the entity's spline say |
| **Inside Spline** | All that a closed spline goes around |
| **Everywhere** | The whole terrain |

| Action | What it does |
| --- | --- |
| **Raise** | Moves the ground up or down |
| **Flatten** | Moves the ground to the height of the entity or its spline. **Cut** and **Fill** set whether it takes ground away and adds it |
| **Carve** | Digs a bed below the entity or its spline |
| **Noise** | Adds hills or ridges |
| **Stamp** | Adds the shape of a height image |
| **Terrace** | Cuts slopes into steps |
| **Smooth** | Evens out bumps |
| **Paint** | Paints a surface, also only between two slopes |

**Falloff** sets how far the edge fades out. In C++, derive a type from `FTerrainArea` or `FTerrainAction`. The [build finds it](Reflection.md#hold-a-value-of-any-type-of-a-kind), and it appears in these lists. To add a button to the panel, register an `FTerrainPieceDesc` in `MTerrainPieceRegistry`. The water does this from its own module.

## Dig caves and tunnels

**Tunnel**, **Cave**, **Arch** and **Cellar** make ground that one sheet of heights cannot have: you walk through it, and there is ground over your head. Physics, shadows and rays all use the same shape.

To make a tunnel through a hill:

1. Click **Tunnel**.
2. Click the ground in front of the hill, and then behind it.
3. Press `Enter`.

Each one is an entity with a **Terrain Volume**. Change it in **Details**:

| Property | What it does |
| --- | --- |
| **Shape** | Tunnel, Cave, Box or Arch, each with its own sizes |
| **Use** | Take ground away, or add it |
| **Blend** | How round the edge is where it meets the ground. `0` gives a sharp edge |
| **Roughness**, **Bumps** | How far the walls go in and out, and how large the bumps are. `0` gives smooth walls |
| **Surface** | The number of the layer that the walls show. `0` shows what the ground above shows |
| **Seam** | How far around its openings the ground shows that surface too |

**Cave Detail** of the terrain sets how far apart the points of the walls are. Smaller values show finer walls and take longer to build. The rest of the ground keeps its own points.

To find the floor of a cave, cast a ray. `FindHeight` gives the height of the ground above.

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

To round off the edges between the points you have, set **Ground Detail**, such as to 50 cm. The terrain then gets more points along curves through yours. Your points stay where they are, a step stays a step, and brushes still work on your points. Set it as large as looks right: half as far makes four times as many triangles.

[Selene](Selene.md) draws far ground with fewer triangles, so finer ground costs little time. It does take memory. For a large terrain, set **Detail Error** to `1`: the parts of the ground that are far from the camera then leave the detail that nobody can see out of memory while you play.

### Make the ground in code

A game can make its terrain when a level starts, such as from the noise of [Procedural Content](ProceduralContent.md):

```cpp
#include "ProceduralContent/Noise/Libraries/LNoiseLibrary.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "Terrain/Libraries/LTerrainFillLibrary.h"
#include "Terrain/Subsystems/STerrainSculptsSubsystem.h"

STerrainSculptsSubsystem& Sculpts = *GetWorld().FindSubsystem<STerrainSculptsSubsystem>();
TResult<FTerrainGround> Ground = Sculpts.GetGround(Terrain.GetComponent<CTerrainComponent>());
if (Ground.IsError())
{
    return;
}

LTerrainFillLibrary::Shape(*Ground, [&](const FVector& Point)
{
    return FVector(Point.X, Point.Y, LNoiseLibrary::Sample(Hills, Seed, FVector2(Point.X, Point.Y)) * 5000.0f);
}, Jobs);
LTerrainFillLibrary::Carve(*Ground, River, FTerrainCarve(), Jobs);
Sculpts.Show(Terrain, *Ground);
```

`Terrain` is the entity with the **Terrain** component. `Jobs` is the `MJobSystem*` from `GetWorld().FindSubsystem<MJobSystem>()`.

| Function | What it does |
| --- | --- |
| `LTerrainFillLibrary::Shape` | Moves each point to where your function says. It can move points to the side too |
| `LTerrainFillLibrary::SetHeights` | Takes the heights from a `TGrid2D<float>` |
| `LTerrainFillLibrary::Carve` | Cuts a tube of `LTubesLibrary` into the ground: a canyon, a river bed, or a road with `bFlat` |
| `LTerrainBrushesLibrary::Apply` | Works a brush at a place, such as for a crater |
| `STerrainSculptsSubsystem::Show` | Shows the ground on the terrain. It never changes the asset that you sculpted |

You can call `Show` again at any time. Only the parts of the ground that changed are built again, together with their collision.

### Find the surface under a place

`LTerrainPaintsLibrary::FindSurface` tells you which surface is painted at a place, such as to play the correct sound for a footstep:

```cpp
#include "Terrain/Libraries/LTerrainPaintsLibrary.h"
#include "Terrain/Libraries/LTerrainSurfaceLibrary.h"
#include "Terrain/Subsystems/STerrainSubsystem.h"

int32 BFootstepsBehavior::FindSurface(FEntity Terrain, FVector2 Point) const
{
    const TSharedPtr<const FTerrainGround> Ground = GetWorld().FindSubsystem<STerrainSubsystem>()->FindGround(Terrain);
    if (Ground == nullptr || Ground->Sculpt == nullptr || !Ground->Sculpt->HasGrid())
    {
        return IndexNone;
    }
    const FVector2 Grid = LTerrainSurfaceLibrary::ToGrid(*Ground, Point);
    const int32 Column = LMathLibrary::Clamp(LMathLibrary::RoundToInt(Grid.X), 0, Ground->Columns - 1);
    const int32 Row = LMathLibrary::Clamp(LMathLibrary::RoundToInt(Grid.Y), 0, Ground->Rows - 1);
    return LTerrainPaintsLibrary::FindSurface(*Ground->Sculpt, Column, Row);
}
```

`Point` is in the space of the terrain. The result is the number of the layer, and the first layer is 0. It is `IndexNone` where paint covers less than half of the ground. It knows only what is painted: it does not read the images of **Layer Weights**.

### Give the ground a surface

A terrain from the panel has four plain surfaces. Without a surface, the ground is white. To add one, go to the **Material** properties of the terrain:

1. Add an item to **Layers**.
2. Set **Base Color** to an image of the surface, such as sand.
3. Set **Tiling** to the number of times that the image repeats across the terrain.

To mix surfaces, add more layers, up to 16, and [paint them](#paint-the-ground).

You can also set where the surfaces are with images that cover the whole terrain. The red channel of **Layer Weights** shows where layer 1 is, green shows layer 2, blue shows layer 3, and alpha shows layer 4. The images in **More Layer Weights** do the same for layers 5 to 8, 9 to 12, and 13 to 16. What the brush paints covers the images.

**Height Blend** sharpens the seams: stones of one surface stand out of the sand of the next. The height is in the alpha of the layers' ORM images.

To put a grid on the ground, or to choose how it shines, set **Material** to a [material file](Rendering3D.md#give-a-mesh-another-material), such as `Blockout`. The layers multiply its color, so use a light one. A terrain without layers also shows the images of the material, repeated `Tiling` times across it.

To add color that changes over a large distance, set **Color Map** to an image that covers the whole terrain. It tints the layers.

**Color Map** and **Layer Weights** can also be an image that your game paints while it runs, such as for worn paths or for ground that nobody has seen yet. See [Make an image in code](Assets.md#make-an-image-in-code).

### Cut a hole

To cut a hole without walls, such as above a mesh of your own:

1. Make an entity as a direct child of the terrain.
2. Add an **Area** component.
3. Set **Radius** to the size of the hole. For a long hole, also set **Length**.

Bodies fall through the hole. Its edge follows the squares of the ground, so cover the edge with a mesh, such as rocks.

### Find the ground below a point

Use a ray from above:

```cpp
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"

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
| `GroundDetail` | `0` | How far apart the points of the ground are at most, in centimeters. Between the points of the heights it bends smoothly. `0` keeps straight triangles between them |
| `CaveDetail` | `50` | How far apart the points of caves, tunnels and arches are at most, in centimeters |
| `DetailError` | `0` | Far chunks leave detail out of memory when it changes a large picture by less than this many pixels. `1` looks the same as full detail. `0` keeps all of it |
| `Material` | empty | The material under the layers. Without one, the ground is plain white |
| `Layers` | empty | Up to 16 surfaces |
| `LayerWeights` | empty | The image that mixes layers 1 to 4 |
| `MoreLayerWeights` | empty | The images that mix layers 5 to 8, 9 to 12, and 13 to 16 |
| `HeightBlend` | `0` | How much the height of the layers sharpens their seams, from 0 to 1 |
| `ColorMap` | empty | The image that tints the whole terrain |
| `Friction` | `0.8` | The grip of the ground. `0` is ice |

### Commands

| Command | What it does |
| --- | --- |
| `mode.terrain` | Starts Terrain mode |
| `terrain.create --size=50000 --points=513` | Makes a terrain. The size is in centimeters |
| `terrain.add Mountain --at=0,0` | Puts a piece on the ground |
| `terrain.sculpt --on=true` | Turns sculpting in the viewport on or off |
| `terrain.brush --kind=Noise --radius=500 --strength=0.5` | Sets the brush. Also takes `--falloff`, `--bumps`, `--along-ground`, `--surface`, `--flattest` and `--steepest` |
| `terrain.stroke --entity=Ground --from=0,-800 --to=0,800 --time=2` | Works the brush along a line, in the space of the terrain. It is one step to undo |

### Area

| Property | Default | Meaning |
| --- | --- | --- |
| `Radius` | `1000` | The radius, or half the width of a strip, in centimeters |
| `Length` | `0` | The length of a strip, along the forward direction of the entity |

## How it works

1. The engine takes the height image or the flat ground, and moves the points by the sculpt.
2. The modifiers work on the result in their order, and then the volumes dig and add.
3. It divides the ground into square chunks, the pieces of a [mesh partition](MeshPartition.md), and builds their meshes on worker threads.
4. It makes [3D physics](Physics3D.md) colliders from the same shape, before the first physics step.
5. [Selene](Selene.md) draws the chunks, with fewer triangles for what is far away. Nothing turns this on or off, also not for ground that a game makes or changes while it runs.

A sculpt holds how far each point moved, in tiles of 16 by 16 points. A tile that nobody touched takes no memory. A stroke or a moved piece builds only the chunks that it touches, and the others keep their meshes. Undo keeps the old tiles, not a copy of the whole ground.

Where a cave is, the ground is worked out in all three directions, and its mesh follows the walls. Its points lie on the sharp edges of the shape, so a cellar has straight corners. The ground beside it stays the same squares.

The chunks are child entities. A scene does not save them.

## Debug

Type `show areas` in the command bar to see the outline of each hole. `show colliders` draws the collision of the ground. If the ground does not appear, read the log. It tells you the cause.

## Limits

- Brushes work on the ground, not on the walls of a cave. Paint the walls with **Surface**, and shape them with **Roughness**.
- A wall shows one surface, and does not blend several.
- `FindHeight` and `LTerrainSurfaceLibrary::SampleHeight` give the height of the open ground, without caves and arches. Cast a ray to find the floor of a cave.
- In a corner of a sharp box, the edge can be cut off a little. A smaller **Cave Detail** makes this smaller.
- Only a height image without a sculpt, pieces or caves uses its heights for collision. All other ground uses triangles, which take more memory.
- The brush measures in the space of the terrain. On a terrain with a scale, its radius scales too.
- The sculpt keeps its own number of points. A height image of another size gets less exact below it.
- A sensor does not find the ground.

## Source

| Type | Responsibility |
| --- | --- |
| `STerrainSubsystem` | Makes the ground |
| `STerrainSculptsSubsystem` | Keeps the sculpts, and shows ground made in code |
| `MTerrainModifiers` | Works out the ground with all modifiers and volumes |
| `FTerrainArea`, `FTerrainAction`, `FTerrainShape` | The kinds that a module can add types to |
| `LTerrainBrushesLibrary` | The brushes |
| `LTerrainFillLibrary` | Shapes ground from code |
| `LTerrainSurfaceLibrary` | Points, heights and rays on the ground |
| `LTerrainChunksLibrary` | Builds the mesh of one chunk |
| `MTerrainVolumeMesher` | Builds the walls of caves, tunnels and arches |
| `MTerrainTool`, `MTerrainPieceRegistry` | The Terrain panel of the editor, and the pieces in it |

The module is in `Engine/Source/Features/Terrain`, and the panel is in `Engine/Source/Editor/TerrainEditor`.
