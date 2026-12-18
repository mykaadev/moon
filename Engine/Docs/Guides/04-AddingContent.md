# 4. Adding Content

**Guide 4 of 12** · Previous: [Using the Editor](03-UsingTheEditor.md) · Next: [Your First Behavior](05-YourFirstBehavior.md)

In this guide, you give the game its pictures: a ship and a coin. At the end you see both of them on the screen.

## Before you start

- Make the scene from [guide 3](03-UsingTheEditor.md).

## 1. Copy the pictures

You do not have to draw anything. A ship and a coin come with this guide.

<img src="Images/G04-Import.png" align="right" width="300" alt="The Import 2 Files window, with Ship.png and Coin.png and the Import button">

1. In the Content Browser, press `Ctrl Shift N` and call the new folder `Sprites`.
2. Double-click `Sprites` to open it.
3. Open the folder `Engine\Docs\Guides\Files` in File Explorer.
4. Drag `Ship.png` and `Coin.png` from there onto the Editor.
5. The Editor lists the two files. Click **Import**.

<img src="Images/G04-Assets.png" align="right" width="300" alt="The Content Browser's Sprites folder, with the coin and the ship">

The two pictures are there. A file in `Content` is an **asset**. The **Import…** button brings files in too.

> [!NOTE]
> The Editor makes a `.meta` file for each asset. It holds the asset's id, which scenes use to find the asset. Always keep the two files together.

## 2. Place the ship

1. Drag `Ship` from the Content Browser into the Viewport.
2. Look at the Outliner. It has a new entity called *Ship*.
3. Set **Location** in Details to `0`, `0`, `0`.

The new entity has a **Sprite** component, which shows the picture. All sizes in moon are in centimeters, and one pixel of the picture becomes one centimeter.

## 3. Place the coin

<img src="Images/G04-Scene.png" align="right" width="300" alt="The ship in the middle of the Viewport and the coin to its right">

1. Drag `Coin` into the Viewport, to the right of the ship.
2. Make sure that the coin is inside the camera's frame. The frame shows what the player sees.
3. Press `Ctrl S` to save.

> [!TIP]
> Press `Ctrl Z` to undo a change. Press `F` to move the view to the selected entity.

## 4. Play

<img src="Images/G04-Play.png" align="right" width="300" alt="The game playing in the Viewport, with the ship and the coin">

1. Press `Alt P`.

You see the ship and the coin. They do not move yet, because nothing tells them to.

2. Press `Escape`.

You can also see them in the real game:

3. Click **Build & Run Game** at the top right.

## Result

The scene shows a ship and a coin. [Assets](../Technical/Assets.md) tells you which types of files moon can read.

## Next

[Guide 5: Your First Behavior](05-YourFirstBehavior.md)
