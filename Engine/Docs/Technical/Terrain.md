# Terrain

A terrain is a large area of ground, such as hills or the surface of a moon. You paint its height as a grayscale image, and the engine makes ground that you can see and stand on. You can also cut holes in it for caves.

## Make a terrain

1. Make a 16-bit grayscale PNG in an image editor. Black is the lowest ground and white is the highest.
2. Put it in the `Content` folder of your project.
3. In the editor, make an entity and add a **Terrain** component.
4. Set **Heights** to your image.
5. Set **Size** to the width and length of the ground, in centimeters.
6. Set **Height Range** to the heights of black and white, in centimeters.

The ground appears in the viewport, and bodies stand on it when you play.

Use an image with 257, 513 or 1025 pixels on each side. These sizes divide evenly into the squares that the engine draws.

An 8-bit image has only 256 heights, so its hills look like stairs. This is the reason for 16 bits.

## Common tasks

### Choose how detailed the ground is

The detail comes from the number of pixels and the size of the ground. For example, 513 pixels over 512 meters give one point each meter. For finer ground, use a larger image or a smaller size.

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

Bodies fall through the hole. Its edge follows the squares of the height image, so cover the edge with a mesh, such as rocks.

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
| `Heights` | empty | The 16-bit grayscale image. Its top row is at -X and its left column is at +Y |
| `Size` | `(10000, 10000)` | The size along X and Y, in centimeters. The entity is at the center |
| `HeightRange` | `(0, 1000)` | The heights of black and white, in centimeters, measured from the entity |
| `ChunkQuads` | `64` | The number of squares along one side of a chunk, as a power of two from 4 to 256 |
| `Material` | empty | The material under the layers. Without one, the ground is plain white |
| `Layers` | empty | Up to four surfaces |
| `LayerWeights` | empty | The image that mixes the layers |
| `ColorMap` | empty | The image that tints the whole terrain |
| `Friction` | `0.8` | The grip of the ground. `0` is ice |

### Area

| Property | Default | Meaning |
| --- | --- | --- |
| `Radius` | `1000` | The radius, or half the width of a strip, in centimeters |
| `Length` | `0` | The length of a strip, along the forward direction of the entity |

## How it works

1. The engine reads the image and cuts the holes into it.
2. It makes a [3D physics](Physics3D.md) collider from the result, before the first physics step.
3. It divides the ground into square chunks, and builds their meshes on worker threads.
4. It draws far chunks with fewer triangles.

The chunks are child entities. The engine makes them again when you change a setting, and a scene does not save them.

## Debug

Type `show areas` in the command bar to see the outline of each hole. `show colliders` draws the collision of the ground. If the ground does not appear, read the log. It tells you the cause.

## Limits

- Each point of the ground has one height, so a terrain cannot have an overhang. Use a mesh for one.
- A chunk with a hole always draws with full detail. Keep the number of those chunks small.
- A sensor does not find the ground.

## Source

| Type | Responsibility |
| --- | --- |
| `MTerrain` | Makes the ground |
| `FTerrainChunks` | Builds the mesh of one chunk |

The module is in `Engine/Source/Engine/Terrain`.
