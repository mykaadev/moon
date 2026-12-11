# 4. Adding Content

**Guide 4 of 13** · Previous: [Using the Editor](03-UsingTheEditor.md) · Next: [Your First Behavior](05-YourFirstBehavior.md)

In this guide, you give the game its pictures: a ship and a coin. At the end you see both of them on the screen.

## Before you start

- Make the scene from [guide 3](03-UsingTheEditor.md).

## 1. Copy the pictures

You do not have to draw anything. The sample *MoonMiner* has a ship and a gold crystal, and the crystal makes a good coin.

1. Open a terminal in the `moon` folder.
2. Copy the two pictures into your project:

```sh
mkdir -p Projects/CoinPilot/Content/Sprites
cp Projects/MoonMiner/Content/Sprites/Ship.png Projects/CoinPilot/Content/Sprites/Ship.png
cp Projects/MoonMiner/Content/Sprites/Ore.png  Projects/CoinPilot/Content/Sprites/Coin.png
```

3. Go back to the Editor.
4. Open the `Sprites` folder in the Content Browser.

The two pictures are there. A file in `Content` is an **asset**. The Editor finds new files on its own, and the **Import…** button can also bring files in.

> [!NOTE]
> The Editor makes a `.meta` file for each asset. It holds the asset's id, which scenes use to find the asset. Always keep the two files together.

## 2. Place the ship

1. Drag `Ship` from the Content Browser into the Viewport.
2. Look at the Outliner. It has a new entity called *Ship*.
3. Set **Location** in Details to `0`, `0`, `0`.

The new entity has a **Sprite** component, which shows the picture. All sizes in moon are in centimeters, and one pixel of the picture becomes one centimeter.

## 3. Place the coin

1. Drag `Coin` into the Viewport, to the right of the ship.
2. Make sure that the coin is inside the camera's frame. The frame shows what the player sees.
3. Press `Ctrl S` to save.

> [!TIP]
> Press `Ctrl Z` to undo a change. Press `F` to move the view to the selected entity.

## 4. Play

1. Press `Alt P`.

You see the ship and the coin. They do not move yet, because nothing tells them to.

2. Press `Escape`.

You can also see them in the real game:

3. Click **Build & Run** at the top right.

## Result

The scene shows a ship and a coin. [Assets](../Technical/Assets.md) tells you which kinds of files moon can read.

## Next

[Guide 5: Your First Behavior](05-YourFirstBehavior.md)
