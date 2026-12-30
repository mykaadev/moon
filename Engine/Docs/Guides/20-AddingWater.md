# 20. Adding Water

**Guide 20 of 26** · Previous: [Making the Land](19-MakingTheLand.md) · Next: [Growing a Forest](21-GrowingAForest.md)

In this guide, you put the sea around the island, a lake on it, and a river between the two. Then you let a crate float down the river.

## Before you start

- Make the land from [guide 19](19-MakingTheLand.md). At the least, you need a scene with a terrain, from `Alt 2` and **Make a Terrain**.

## 1. Fill the sea

Water is a group of the terrain's **Pieces**, like the hills and the roads.

1. Press `Alt 2`, and click **Pieces** in the Terrain panel.
2. Click **Ocean**, then the deep ground beside the island.
3. Set its **Location** to `0`, `0`, `1200`.

The sea reaches 10 km in every direction. Its surface is 3 m below the house and 12 m above its bottom. Where the ground comes near the surface, the water is lighter and foam lies on it.

## 2. Dig a lake

You draw a lake: each click is a point of its shore.

1. Click **Lake**.
2. Click about six points in a ring, between the mountain and the coast. Make it about 30 m wide.
3. Click the first point again to close the line.

The lake digs its own bed and paints it with sand.

## 3. Draw a river

1. Click **River**.
2. Click the first point in the lake, near its shore.
3. Click some more points on the way down to the coast, and the last one in the sea.
4. Press `Enter`.

Water flows from the first point to the last one. The river is an entity with a [spline](../Technical/Splines.md), so you can change it later: select `River` and drag its points. Hold `Ctrl` and click the line to add one.

> [!TIP]
> Does the road cross the river? Select `Road` and move its points, or give the player a bridge: a **Block** from `Blockout/Prefabs`.

## 4. Change how it looks

1. Select `Lake`, and find **Water** in Details.
2. Change these values, one after the other:

| Field | What it does |
| --- | --- |
| **Color** | The color of deep water |
| **Clearness** | How deep you see into it |
| **Wave Height** | The size of the waves. Small for a lake behind hills |
| **Foam** | How far foam lies along the shore. `0` for none |

3. Select `River` and set **Flow** to `300`. This is its speed, in centimeters per second. The next part uses it.

## 5. Let a crate float

1. Drag `Block` from `Blockout/Prefabs` into the river, near the lake. Call it `Raft`.
2. Drag it up until it is above the water.
3. Add a **Body 3D**, so that it falls.
4. Add a **Floating**. This component makes water carry it.
5. Press `Ctrl S`, then `Alt P`.

The crate falls into the river, comes up, and drifts down to the sea. The waves lift and tilt it.

| Field | What it does |
| --- | --- |
| **Under Water** | How much of it lies under water. `0.5` is half of it, and `1` is all of it |
| **Drag** | How strongly the water slows it down, and takes it along where it flows |
| **Waves** | How much the waves move it. `0` for none |

The weight makes no difference: a crate and a ship both lie as deep as you say. So you do not have to try out densities.

6. Stop, and drag two more crates of [guide 18](18-CratesDoorsAndLifts.md) into the sea. Jump on them while you play.

> [!NOTE]
> The player does not swim. The **Character** walks on the bottom, because no code tells it anything else. [Ask for the water in code](../Technical/Water.md#ask-for-the-water-in-code) shows how your code finds out how deep the player is.

## Result

![A wooden crate floats down the river, which comes from a lake at the foot of the mountain](Images/Guide-Water.png)

The island has a sea, a lake and a river that moves things. [Water](../Technical/Water.md) lists all its values and functions, and shows how to make a waterfall.

## Next

[Guide 21: Growing a Forest](21-GrowingAForest.md)
