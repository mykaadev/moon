# Procedural Content

Procedural content is content that code makes from a seed: ground, forests, caves, rivers, villages, dungeons. The same seed always makes the same content, on every computer.

The module `ProceduralContent` gives you the parts that this kind of code is made of. Use them in the order that suits your game:

| Part | What it gives you | Example |
| --- | --- | --- |
| [Noise](#draw-noise) | Smooth random values at any place | Height, wetness, temperature |
| [Grids](#keep-a-field-in-a-grid) | Values on a grid, read at any place | A height map, a map of biomes |
| [Scatter](#scatter-points) | Points spread so that they look natural | Trees, rocks, pickups |
| [Tubes](#bore-a-tube) | Winding paths with a radius | Caves, rivers, canyons, roads |
| [Placement](#choose-where-sparse-things-start) | Starts of sparse things, the same for any part of the world | Villages, camps, dungeons |
| [Assembly](#assemble-a-structure-from-pieces) | Structures made of pieces that join at sockets | A village of streets and houses |

None of them knows what your game makes. They give you numbers, points and places, and your code decides what to make of them: tiles, a terrain, voxels, rooms or a star map. To use them, add `"ProceduralContent"` to the `Dependencies` of your game module.

## Draw noise

A noise gives a smooth random value from -1 to 1 at each place. Keep the settings of each field as a property, so that you can tune it in the editor:

```cpp
// In the header
#include "ProceduralContent/Noise/Libraries/LNoiseLibrary.h"

MPROPERTY(EditAnywhere)
FNoiseSettings Height;

// In the .cpp file
const float Value = LNoiseLibrary::Sample(Height, Seed, FVector2(X, Y)); // X and Y in centimeters
```

Give each field of a world its own `Salt`. Two fields of one seed with different salts share nothing, so height and wetness do not follow each other.

| Setting | Default | Effect |
| --- | --- | --- |
| `Type` | `Gradient` | `Gradient` for hills and hollows. `Cellular` for cells and pebbles. `CellEdges` for cracks between cells |
| `Fractal` | `Plain` | How the octaves add up. `Plain` for rolling ground, `Ridged` for sharp crests, `Billow` for soft lumps |
| `Scale` | 10000 cm | The size of the largest lumps |
| `Octaves` | 4 | How many layers of finer lumps it adds. More is rougher and slower |
| `Lacunarity` | 2 | How much finer each octave is |
| `Gain` | 0.5 | How much fainter each octave is |
| `WarpStrength` | 0 cm | How far a second noise pushes each point first. Coasts and ridges stop looking like noise |
| `WarpScale` | 20000 cm | The size of the lumps of the pushing noise |
| `Salt` | 0 | Sets the field apart from the others of the seed |

`LNoiseLibrary::Sample` also takes a point in space, for caves and other shapes with overhangs. The plain fields `LNoiseLibrary::Gradient` and `LNoiseLibrary::Cellular` change about once for each unit. `Cellular` also gives a number for the cell that a point is in, which is the same in all of the cell. Use it as the id of a region.

A noise settings struct can also be a data file, so that several generators share one field: make a **Data** asset and select **Noise**.

### Shape a value with a curve

A noise value is rarely the height that you want. To shape it, give it to a curve, such as flat plains below 0 and steep mountains above 0.5:

```cpp
// In the header
#include "Core/Math/Types/FCurve.h"

MPROPERTY(EditAnywhere)
FCurve HeightByNoise = FCurve::MakeLine(-1.0f, 0.0f, 1.0f, 5000.0f);

// In the .cpp file
const float Ground = HeightByNoise.Evaluate(LNoiseLibrary::Sample(Height, Seed, Location));
```

The **Details** panel edits the curve. Refer to [Properties](Reflection.md).

### Make random numbers from places

`LSeedLibrary` gives random numbers that depend only on what you ask about. Unlike `FRandomStream`, they have no order, so any part of the world can be made first:

| Function | Result |
| --- | --- |
| `LSeedLibrary::Combine(Seed, "Rivers")` | A seed for one use of the world's seed |
| `LSeedLibrary::Hash(Seed, X, Y)` | A random number for a whole-numbered place |
| `LSeedLibrary::ToFraction(Hash)` | The number from 0 up to, but not including, 1 |
| `LSeedLibrary::PickWeighted(Hash, Weights)` | An index, each picked as often as its weight |

## Keep a field in a grid

Noise costs time, so draw a field once and read it many times. `TGrid2D` holds a value at each point of a square grid:

```cpp
#include "ProceduralContent/Fields/Types/TGrid2D.h"

TGrid2D<float> Heights(257, 257, 400.0f, FVector2(-51200.0f, -51200.0f)); // 257 by 257 samples, 4 m apart
Heights.Fill(Jobs, [&](int32 X, int32 Y, FVector2 Location) { return LNoiseLibrary::Sample(Height, Seed, Location); });

const float Here = Heights.Sample(FVector2(1234.0f, 567.0f)); // Blends the four samples around the place
```

`Fill` with the job system fills the rows on the worker threads. The function must only read data that nothing changes meanwhile. Without the job system, it fills on the calling thread.

| Function | Result |
| --- | --- |
| `Get`, `Set`, `Edit` | One sample by its column and row |
| `GetLocation(X, Y)` | Where a sample is, in centimeters |
| `Sample(Location)` | The four samples around the place blended. For numbers, vectors and colors |
| `SampleNearest(Location)` | The nearest sample. For indices, such as biomes |

### See a field

`LFieldImagesLibrary` makes a picture of a field: `FromValues` in grays, `FromIndices` in a color for each index, and `FromNoise` for a noise settings struct. Save it with `LImageFileLibrary::SavePng` to look at it while you tune:

```cpp
#include "Assets/Images/Libraries/LImageFileLibrary.h"
#include "ProceduralContent/Fields/Libraries/LFieldImagesLibrary.h"

(void)LImageFileLibrary::SavePng("Saved/Height.png", LFieldImagesLibrary::FromValues(Heights, 0.0f, 5000.0f));
```

## Scatter points

`LScatterLibrary` spreads points over a rectangle of the ground. Each point has a location, a turn, a size, a density, an extent and a seed of its own:

```cpp
#include "ProceduralContent/Points/Libraries/LPointsLibrary.h"
#include "ProceduralContent/Points/Libraries/LScatterLibrary.h"

const FPointDensity Forest = [&](FVector2 Location) { return LNoiseLibrary::Sample(ForestNoise, Seed, Location) * 0.5f + 0.5f; };
TArray<FProceduralPoint> Trees = LScatterLibrary::PoissonDisk(Min, Max, 400.0f, Seed, Forest);
LPointsLibrary::Randomize(Trees, TreeJitter);
```

| Scatter | Use it for |
| --- | --- |
| `PoissonDisk(Min, Max, Spacing, Seed, Density)` | The most even look: no two points nearer than `Spacing`. Two rectangles side by side do not match at their border |
| `JitteredGrid(Min, Max, CellSize, Jitter, Seed, Density)` | One point in each square of a grid fixed on the world. Any two rectangles give the same points where they overlap, so it suits a world made region by region |

The density is optional. A point stays as likely as the density at it says, from 0 to 1, and the same points stay each time. Return 0 or 1 for a plain yes or no.

The steps of `LPointsLibrary` change the points after scatter, each by the points' own seeds:

| Step | Effect |
| --- | --- |
| `Thin(Points, Density)` | Multiplies the density by another one, and removes the points that it no longer keeps |
| `FilterByDensity(Points, Min, Max)` | Removes points outside a range of density |
| `SetExtent(Points, Extent)` | Gives each point the radius that it keeps free |
| `Prune(Points, Order)` | Removes points until no two overlap. `LargestFirst` keeps big trees and removes the bushes under them |
| `Subtract(Points, Others)` | Removes points that overlap others, such as rocks where trees already stand |
| `Randomize(Points, Jitter)` | Moves, turns and sizes each point at random within an `FPointJitter` |
| `PickWeighted(Point, Weights)` | An index for the point, such as which of several models it gets |

### Make a field of plants

Each plant is an entity with a **Static Mesh**. Half a million of them can stand in one scene, and each sways in the [wind](Wind.md) and casts a shadow. This behavior puts them there when the game starts:

```cpp
void BMeadowBehavior::OnStart()
{
    const FVector2 Half(Size * 0.5f, Size * 0.5f);
    TArray<FProceduralPoint> Points = LScatterLibrary::JitteredGrid(-Half, Half, Spacing, 0.8f, Seed);
    LPointsLibrary::Randomize(Points, Jitter);
    for (const FProceduralPoint& Point : Points)
    {
        FEntity Plant = GetWorld().CreateEntity("Plant");
        FTransform& Local = Plant.AddComponent<CTransformComponent>().Local;
        Local.Location = FVector(Point.Location.X, Point.Location.Y, 0.0f);
        Local.Rotation = FRotator(0.0f, Point.Yaw, 0.0f).ToQuat();
        Local.Scale = FVector(Point.Scale, Point.Scale, Point.Scale);
        CStaticMeshComponent& Shown = Plant.AddComponent<CStaticMeshComponent>();
        Shown.Mesh = Mesh;
        Shown.Material = Material;
    }
}
```

To keep a large field fast:

- Use few different meshes and materials. The GPU draws all copies of one together.
- Put a whole tuft in one mesh, not one blade of grass. A plant then costs one entity and not many.
- Give the plants no collider and no behavior. To let the grass give way, add a **Plant Pusher** to what walks through it, see [Wind](Wind.md).
- Make a very large field region by region, a few thousand plants in each frame.

You do not have to group the plants or make simpler copies of them. [Selene](Selene.md#leaves-and-grass) gives far plants fewer triangles, and the renderer skips whole [groups](Renderer.md#how-culling-works) that are out of view. For other limits, use [Detail Rules](DetailRules.md).

## Bore a tube

`LTubesLibrary::Walk` sends a walk from a start in a direction, and gives the tube that it leaves: a list of points, each with a radius. What the tube means is your choice: carve the ground below it, hollow voxels inside it, or lay a road along its middle.

```cpp
#include "ProceduralContent/Carving/Libraries/LTubesLibrary.h"

const FTubeSteer Downhill = [&](const FVector& Location) { return GetDownhill(Location); };
const TArray<FTubePoint> River = LTubesLibrary::Walk(Source, FVector::Forward(), RiverSettings, Seed, Downhill);

const FTubeNearest Near = LTubesLibrary::FindNearestFlat(River, FVector2(X, Y));
if (Near.Distance < 0.0f)
{
    // In the river: Near.Along says how far from the source, Near.Radius how wide it is here
}
```

The steer is optional. It bends the walk toward the direction that it returns, by at most `Steering` degrees for each meter. A last function can stop the walk early, such as where a river reaches the sea. For a branch, walk again from a point of the tube.

| Setting | Default | Effect |
| --- | --- | --- |
| `Length` | 20000 cm | How long the tube runs |
| `Step` | 200 cm | How far apart its points are |
| `Radius` | 300 cm | Its radius |
| `RadiusVariation` | 0.3 | How much the radius swells and narrows, as a share of `Radius` |
| `Turn` | 6° | The sharpest bend for each meter |
| `BendLength` | 4000 cm | How far it runs before it bends the other way |
| `MaxPitch` | 0° | How steeply it may climb or fall. 0 keeps it level, as a river |
| `Steering` | 3° | How hard it bends toward the steer for each meter |
| `bTaper` | true | Narrows both ends to a point |

`GetDistance` and `FindNearest` measure in space, for caves. `FindNearestFlat` leaves out heights, for rivers and canyons on the ground. Each distance is below 0 inside the tube.

## Choose where sparse things start

`LPlacementGridLibrary` divides the world into squares of `Spacing`, and gives each square at most one start, at least `Separation` from the starts of its neighbors. A square's start depends only on the seed and the square:

```cpp
#include "ProceduralContent/Placement/Libraries/LPlacementGridLibrary.h"

for (const FPlacementSite& Site : LPlacementGridLibrary::FindSites(Villages, Seed, WorldMin, WorldMax))
{
    // Check the ground and the biome at Site.Location, then build a village there
}
```

A finite world asks for all its starts at once. An endless world asks only near the player, and gets the same starts. Give each kind of thing its own `Salt`. `Chance` leaves some squares without a start, and `Spread` set to `Centered` keeps starts nearer the middle of the free part of their squares.

### Make a world region by region

`LRegionsLibrary` lays a grid of square regions over the world. A world that you make one region at a time is the same in any order:

| Function | Result |
| --- | --- |
| `GetRegion(Location, Size)` | The region of a place |
| `GetRegionsInBox(Min, Max, Size)` | The regions of a rectangle, such as all of a finite world |
| `GetRegionsInRadius(Center, Radius, Size)` | The regions near a place, the nearest first |
| `GetSeed(Seed, Region)` | A seed of the region's own |

## Assemble a structure from pieces

An assembly builds a structure, such as a village or a dungeon, from pieces that join at sockets. A **Piece Set** data asset holds the pieces in pools. Make one with **New > Data** in the **Content Browser**, then select **Piece Set**.

A piece has a box of room that it takes, sockets where other pieces join it, and what it is made of: a prefab, items that your game places, or both. A socket has three names:

| Name | Meaning |
| --- | --- |
| `Name` | What the socket is, such as `street` or `door` |
| `Target` | The name of the sockets that may join it |
| `Pool` | The pool that the joining piece comes from. Empty for a socket that only receives |

`LAssemblyLibrary::Build` places a piece of the start pool. Then it fills each open socket with a piece of the socket's pool, through a socket of the piece whose name is the open socket's `Target`. The new piece turns so that the two sockets face each other. A piece is kept only if its room overlaps no other piece's room:

```cpp
#include "ProceduralContent/Assembly/Libraries/LAssemblyLibrary.h"
#include "ProceduralContent/Assembly/Libraries/LAssemblyPrefabsLibrary.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"

const FPieceSet* const Village = Data->Find<FPieceSet>(VillageSet);
const FPieceSet Pieces = LAssemblyPrefabsLibrary::Resolve(*Village, Prefabs); // Reads the sockets of prefab pieces
const FAssemblyAccept OnLand = [&](const FAssemblyPlacement& Placement, const FAssemblyPiece&) { return IsDryLand(Placement.Location); };
const FAssemblyResult Result = LAssemblyLibrary::Build(Pieces, "squares", Site, Yaw, Limits, Seed, OnLand);

LAssemblyPrefabsLibrary::Spawn(World, Prefabs, Pieces, Result);                    // The pieces made of prefabs
for (const FAssemblyPlacedItem& Item : LAssemblyLibrary::GetItems(Pieces, Result)) // The items, for your game
{
    PlaceProp(Item.Kind, Item.Location, Item.Yaw);
}
```

`Data` is the `SDataLibrarySubsystem*` from `GetWorld().FindSubsystem<SDataLibrarySubsystem>()`. `Prefabs` is the `SPrefabLibrarySubsystem&` from `*GetWorld().FindSubsystem<SPrefabLibrarySubsystem>()`. A pool's `Fallback` names a pool that closes its sockets where the structure is as deep as it may grow, or where none of its own pieces fits, such as dead ends for streets. `Weight` makes a piece more common than the others of its pool, and `MaxCount` limits how many of it one structure has.

| Limit | Default | Effect |
| --- | --- | --- |
| `MaxDepth` | 5 | How many joins from the first piece the pools reach. Past it, only the fallback pools add pieces, and those add no more |
| `MaxPieces` | 64 | The most pieces in one structure |
| `MaxDistance` | 0 cm | How far from the start any part of a piece may reach. 0 for any distance |

`Result.OpenSockets` lists the sockets that nothing joined. Close them in your game, for example with a wall over a door.

### Make a piece from a prefab

1. Make a prefab of the piece. Its root is the piece's origin.
2. For each socket, add a child entity with an **Assembly Socket** component, where the socket is. Turn it so that its forward faces out of the piece.
3. In the piece set, set the piece's **Prefab**, and leave its **Sockets** empty.
4. Set **Bounds Min** and **Bounds Max** to the room that the piece takes, from its origin.

`LAssemblyPrefabsLibrary::Resolve` then reads the sockets from the prefab.

## Debug

- Draw a field into a picture with `LFieldImagesLibrary`, and save it as a PNG.
- If an assembly makes fewer pieces than you expect, read the log. It names a pool that a socket names and that the set does not have. Also check that the rooms of two joined pieces only touch, and that the sockets of a piece face out of it.
- A different result on the next run means that the code used something other than the seed, such as the time or the order of a map.

## Limits

- Everything runs on the CPU. Draw a field once into a grid when you read it often, and use the job system for large grids.
- Noise is precise to about a centimeter up to 100 km from the origin. Farther away, it becomes blocky.
- Poisson disk does not match at the border of two rectangles. For a world made region by region, use a jittered grid, or scatter fixed regions.
- Assembly pieces turn only about up, and the overlap test uses their boxes, not their shapes.

## Source

| Type | Responsibility |
| --- | --- |
| `LNoiseLibrary`, `FNoiseSettings` | Seeded gradient and cellular noise, with octaves and warp |
| `LSeedLibrary` | Random numbers from a seed and a place or a name |
| `TGrid2D`, `LFieldImagesLibrary` | Values on a grid, and their pictures |
| `LScatterLibrary`, `LPointsLibrary`, `FProceduralPoint` | Scatters points, and the steps that change them |
| `LTubesLibrary`, `FTubeSettings` | Walks that bore tubes, and the distances to them |
| `LPlacementGridLibrary`, `LRegionsLibrary` | Starts of sparse things, and the grid of regions |
| `LAssemblyLibrary`, `LAssemblyPrefabsLibrary`, `FPieceSet` | Assembles structures from pieces, makes their prefabs, and the data asset of the pools |
| `CAssemblySocketComponent` | Marks a socket in a piece's prefab |

The module is in `Engine/Source/Features/ProceduralContent`.
