# Tiles

Paint the ground, the walls and the background of a 2D level, one tile at a time or a whole wall at once. What you paint is solid at once, so a character can walk on it.

![A 2D level of grass, stone and planks in front of a brick wall with windows](Images/Tiles-Level.png)

The picture shows the scene `Physics2D/TileLevel` of the project Sandbox. Open it and press **Play** to walk through it.

## Make a tile set

A tile set is a texture that is cut into equal tiles.

1. Drop the picture with your tiles into the **Content Browser**. For pixel art, turn **Sharp Pixels** on when it asks.
2. In the **Content Browser**, right-click an empty place and select **New > Tile Set**.
3. Double-click the tile set. Choose your picture as its **Texture**, and set the **Tile Size** in pixels.

![The tab of a tile set, with the grid over its texture and the shapes that a tile can have](Images/Tiles-Set.png)

## Say what is solid

A new tile is only a picture. Click it in the tab of the set, or drag a box over many tiles, and click a shape:

| Shape | Use it for |
| --- | --- |
| Empty box | Grass, flowers and windows, which stop nothing |
| Full box | Ground and walls |
| Slopes | Hills. The gentle ones go up over two tiles |
| Halves | Low steps and ceilings |

Turn on **One Way** for planks that a character jumps up through. For any other shape, choose one that is near and change its **Points** under **Corners**.

## Paint

1. Click **Tiles**, the grid at the top left of the viewport. The panel of Tiles mode opens.
2. Click **Make a Tile Layer**.
3. Click a tile in the panel. Drag over the picture to take several tiles as one brush.
4. Hold the left button in the viewport and paint.

![Tiles mode, with the tools and the tiles at the left and the level in the viewport](Images/Tiles-Paint.png)

| Tool | What it does |
| --- | --- |
| **Paint** | Puts the tiles along the way of the mouse |
| **Erase** | Empties cells |
| **Rectangle** | Fills a box, from where you press to where you let go |
| **Fill** | Fills all cells that hang together and are alike |
| **Pick** | Takes tiles from the level to paint with |

| To | Do this |
| --- | --- |
| Erase with any tool | Hold `Shift` |
| Pick with any tool | Hold `Ctrl`, and click a tile or drag over many |
| Mirror the brush | Press `X` over the viewport |
| Turn the brush | Press `Z` over the viewport |
| Stop a stroke | Press `Esc` |
| Undo | Press `Ctrl+Z`. A stroke is one step |

A brush of several tiles repeats without a gap when you drag it or fill a box with it.

![A box over the level, which the tool Rectangle fills when the button goes up](Images/Tiles-Rectangle.png)

## Put a background behind it

Make a second layer. In **Details**, give it a lower **Draw Order** than the first one, and turn **Collides** off. Tiles mode paints the layer that is selected.

## See what is solid

Open **Show > Physics** in the viewport and turn on **Static Colliders**, or type `show colliders` while the game runs. Straight ground is one line, however many tiles it has.

![The level with the outline of its ground in green](Images/Tiles-Colliders.png)

## Change tiles while the game runs

Your code can break a wall or build a bridge. Refer to [Tile Layers](../Technical/Tiles.md#change-tiles-in-your-game).
