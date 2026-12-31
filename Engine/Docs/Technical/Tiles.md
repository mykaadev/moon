# Tile Layers

A tile layer is a grid of small pictures from one texture. Use it for the ground, the walls and the background of a 2D level. A level can have a million tiles: the engine draws only the part that the camera sees, and tiles beside each other are one solid shape.

![A 2D level of grass, stone and planks in front of a brick wall with windows](../Toolkit/Images/Tiles-Level.png)

To paint a level with the mouse, refer to the [picture guide](../Toolkit/Tiles.md). This page is about what a layer is, and how your code reads and changes it.

A new project has tile layers. In an older one, add `Tiles` to the dependencies of your game module.

## Concepts

| Term | Meaning |
| --- | --- |
| Tile set | An asset: a texture that is cut into equal tiles, and what of each tile is solid |
| Tile | One picture of the set. Its number counts from 1 along the first row of the texture, then the next row |
| Tile layer | The **Tile Layer** component. It holds the grid and shows a tile set |
| Cell | One place of the grid. The cell `0, 0` has its bottom left corner at the entity. X counts to the right and Y up, also below zero |

## Change tiles in your game

`LTileLayersLibrary` reads and changes the cells of a layer. This code breaks the tile that a hammer hits:

```cpp
#include "Tiles/Components/CTileLayerComponent.h"
#include "Tiles/Libraries/LTileLayersLibrary.h"

void BHammerBehavior::Hit(FEntity Ground, const FVector& Place)
{
    const FTileCell Cell = LTileLayersLibrary::FindCell(Ground, Place);
    if (!LTileLayersLibrary::GetTile(Ground.GetComponent<CTileLayerComponent>(), Cell).IsEmpty())
    {
        LTileLayersLibrary::SetTile(Ground.EditComponent<CTileLayerComponent>(), Cell, FTile());
    }
}
```

The picture and the solid shape follow in the same step. What stood on the tile falls.

| Function | What it does |
| --- | --- |
| `GetTile` | The tile in a cell |
| `SetTile` | Puts a tile into a cell. `FTile()` empties it |
| `SetTiles` | Makes many changes at once. This is much faster than one call for each cell |
| `FillBox` | Fills a box of cells with one tile |
| `FindArea` | The cells that hang together with one and have the same tile |
| `FindCell` | The cell at a place of the world |
| `GetMiddle` | The place of the world in the middle of a cell |
| `FindBounds` | How far the layer goes |

Get the component with `EditComponent` when you change it, and with `GetComponent` when you only read it. The engine then knows which layers changed.

### Turn and mirror a tile

`FTile(12)` is the tile number 12 as it is in the texture. `FTile(12).Mirrored()` swaps its left and right, and `FTile(12).TurnedRight()` turns it a quarter to the right. Its solid shape turns with it.

### Make a level in code

```cpp
const FEntity Ground = World.CreateEntity("Ground");
Ground.AddComponent<CTransformComponent>();
CTileLayerComponent& Layer = Ground.AddComponent<CTileLayerComponent>();
Layer.TileSet = LevelTiles;
LTileLayersLibrary::FillBox(Layer, FTileCell(0, -3), FTileCell(200, -1), FTile(4));
```

## Reference

### Tile Layer

| Property | Default | Meaning |
| --- | --- | --- |
| `TileSet` | empty | The tiles that it shows |
| `TileSize` | `(100, 100)` | The size of a cell, in centimeters |
| `Tint` | white | Multiplies the colors of the tiles |
| `bLit` | on | The lights of a 2D scene light it |
| `DrawOrder` | `-10` | What has a higher number is drawn on top. Sprites with the same number are on top of the layer |
| `bVisible` | on | Off hides the layer. It stays solid |
| `bCollides` | on | Tiles that are solid in the set stop bodies and characters. Turn it off for a background |
| `Friction` | `0.6` | The grip. `0` is ice |
| `Restitution` | `0` | The bounce, from `0` to `1` |

### Tile Set

| Property | Default | Meaning |
| --- | --- | --- |
| `Texture` | empty | The texture with all tiles |
| `TileSize` | `(32, 32)` | The size of a tile, in pixels |
| `Spacing` | `(0, 0)` | The space between two tiles, in pixels |
| `Offset` | `(0, 0)` | Where the first tile starts, in pixels from the top left |
| `Tiles` | empty | The tiles that are solid. All others are only pictures |

Each entry of `Tiles` has these values:

| Property | Default | Meaning |
| --- | --- | --- |
| `Tile` | `1` | The number of the tile |
| `Solid` | `Whole` | `Whole` for the full tile, or `Outline` for the shape of `Points` |
| `Points` | empty | The corners of the shape, one after the other around it. `0, 0` is the bottom left of the tile and `1, 1` its top right |
| `bOneWay` | off | Stops only what comes from above, such as a platform to jump up through |

### Commands

| Command | What it does |
| --- | --- |
| `tiles.create` | Adds an empty layer to the scene |
| `tiles.brush` | Chooses the tiles to paint with |
| `tiles.paint` | Fills a box of cells |
| `tiles.fill` | Fills the cells that hang together and are alike |
| `tiles.pick` | Takes tiles from the layer to paint with |
| `tiles.tool` | Turns Tiles mode on with one of its tools |

## How it works

A layer is cut into chunks of 32 by 32 cells. Each one is drawn, saved and made solid on its own, so a change costs only the chunks that it touches.

**Drawing.** The engine sends the chunks that the camera sees to the graphics card, and draws them all at once. The graphics card finds the tile of each pixel by itself, so the number of tiles in the picture does not matter.

**Solid shapes.** The engine follows the border between solid and empty tiles, and joins the straight parts. A long floor is one line for each chunk. Lines know what comes before and after them, also in the next chunk, so nothing trips where two tiles meet. One-way tiles have only their top.

**Files.** The scene file holds each chunk as one line of text, such as `32*4 2 2 0 6x`: 32 times the tile 4, two times the tile 2, an empty cell, and the tile 6 mirrored. The letters are `x` for mirrored, `y` for upside down and `t` for turned.

## Give tiles bumps

In a scene with 2D lights, tiles can look round and rough. Give the texture of the set a normal map, as for [a sprite](Rendering.md#give-a-sprite-bumps): open the texture, and pick the map in **Normal Map**. A turned or mirrored tile gets its light from the right side.

## Debug

`show colliders` draws the outlines of all layers, in the editor's **Show** menu and in the command bar of a game.

## Limits

- A layer has no thickness. Something that gets inside of the ground is not pushed out, so set **Bullet** for small and fast bodies.
- A trigger does not find tiles. It finds bodies.
- The scale of the entity does not change the layer. Set the `TileSize` instead. Its rotation does turn it.
