# 19. Making the Land

**Guide 19 of 26** · Previous: [Crates, Doors and Lifts](18-CratesDoorsAndLifts.md) · Next: [Adding Water](20-AddingWater.md)

In this guide, you turn the flat ground into an island, with a mountain, a cave, a road and a beach.

The land is a **terrain**: ground that you can shape at any place. You shape it in two ways. **Brushes** work like a hand in the sand. **Pieces**, such as a hill or a road, are entities: you can move, change and delete them later, and the ground follows.

## Before you start

- Open the scene from [guide 13](13-ANewPlaceIn3D.md) and make sure that the player walks, as in [guide 14](14-WalkingAround.md). The house from [guide 15](15-BuildingRooms.md) is welcome.
- At the least, you need a 3D scene with a light.

## 1. Make a terrain

1. Press `Alt 2`, or click the button with the mountain at the top left of the Viewport. This starts **Terrain** mode. Its panel opens on the left.
2. Keep **Size** and **Points**, and click **Make a Terrain**. The new ground is 500 m long and wide.
3. Set the third number of **Location** in Details to `-1500`. This flat ground will be the bottom of the sea.
4. Hold `Alt` and drag down with the left mouse button until you look at the land from above. Turn the wheel to come closer.

## 2. Raise an island

The panel has three buttons at the top: **Sculpt**, **Paint** and **Pieces**. Put the mouse on a button to read its name.

1. Click **Pieces**, then **Hill**, then the middle of the land.
2. Set these values of the hill in Details:

| Field | Value |
| --- | --- |
| **Location** | `0`, `0`, `0` |
| **Radius** | `9000` |
| **Height**, in the action **Raise** | `1500` |
| **Falloff** | `8000` |

This hill is so wide that it is an island: its top is 180 m across, and its sides go down over 80 m. It is round like a cake, so make it uneven:

3. Click **+** beside **Actions** and select **Noise**.
4. Set the **Height** of the noise to `700`.

A piece does its **Actions** from the top to the bottom. **Noise** adds hills and bays of every size.

## 3. Make room for the house

The house needs level ground.

1. Delete the entity `Ground`. The terrain takes its place.
2. Click **Flat Ground** in the panel, then the land beside the house.
3. Set its **Location** to `0`, `0`, `1500` and its **Size** to `4000`, `4000`.

Why 1500? A piece is a child of the terrain, and the terrain is at -1500. So the flat ground is at height 0 of the scene, exactly below the house and the player.

## 4. Add a mountain, a cave and a road

1. Click **Mountain**, then the land about 100 m from the house.
2. Click **Cave**, then the slope of the mountain that you see from the house, near its foot.
3. Click **Road**. Click a point beside the house, some points on the way to the cave, and a last one in front of it. Press `Enter`.

The road evens out the ground below it. Its line is a [spline](../Technical/Splines.md): select `Road` and drag a point to move the road.

The panel lists the pieces that change the ground. They work from the top to the bottom, so the road cuts into the mountain, because it is below it in the list.

## 5. Use the brushes

1. Click **Sculpt**, then **Raise**. The ring on the ground shows how far the brush reaches.
2. Set **Radius** to `15`. Hold the left mouse button over the land and drag, to make a hill or two. Hold `Shift` to push the ground down.
3. Click **Smooth** and drag over places that are too rough.
4. Click **Paint**, then **Sand** in the list. Drag along the coast to paint a beach.

`Ctrl Z` takes back a whole stroke. The brushes and the pieces do not disturb each other: when you move the mountain, your hills stay.

## 6. Walk over it

1. Press `Ctrl S`.
2. Press `Alt 1` to go back to **Select** mode, so that a click selects again.
3. Press `Alt P`, and walk along the road to the cave.

You did not add a collider. A terrain is solid by itself, also in the cave.

## Result

![A mountain with a cave behind the house, and a road between them](Images/Guide-Land.png)

Island has its land. [Terrain](../Technical/Terrain.md) explains all brushes and pieces, how to start from a height image, and how to make a piece of your own.

## Next

[Guide 20: Adding Water](20-AddingWater.md)
