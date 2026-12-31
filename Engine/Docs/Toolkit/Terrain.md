# Terrain

With **Terrain** mode you make the ground of a 3D level: hills and valleys that you shape with brushes, and roads, mountains and caves that you put on it and can still move later.

![Green land with a gray mountain, a road, a dry river bed and red terraces](Images/Terrain-Scene.png)

The picture shows the scene `Terrain/RoadAndHills` of the project Sandbox.

## Make the ground

1. In the bar at the top of the viewport, click the button with the mountain, or press `Alt 2`. The **Terrain** panel opens on the left.
2. Set **Size**, the length of each side.
3. Click **Make a Terrain**.

You get flat grass. The three buttons at the top of the panel are the three things you can do with it: **Sculpt**, **Paint** and **Pieces**.

## Shape it with brushes

1. Click **Sculpt**, and click a brush, such as **Raise**.
2. Set the **Radius**. The ring on the ground shows it.
3. Hold the left button and drag over the ground. The longer you stay, the higher it gets.

![The brush Raise makes a ridge. A ring around the mouse shows how far it reaches](Images/Terrain-Raise.png)

Hold `Shift` to push the ground down instead. A good order is large shapes first with **Raise**, then **Smooth** where they are too hard, and **Noise** at the end for rocks.

![The same ridge after the brush Noise. It looks like rocks now](Images/Terrain-Noise.png)

| Brush | Use it for |
| --- | --- |
| **Raise**, **Lower** | Hills and valleys |
| **Smooth** | Soft slopes |
| **Flatten** | A place for a house |
| **Noise** | Rough rocks |
| **Erase** | Taking back what the brushes did there |

`Ctrl Z` takes back a whole stroke.

## Paint it

1. Click **Paint**, and click a surface in the list: Grass, Rock, Sand or Dirt.
2. Drag over the ground.

![The rough ridge painted with rock, with grass around it](Images/Terrain-Paint.png)

To paint rock only on steep ground, set **Flattest** to about `30`. The brush then leaves flat places alone, and you can paint quickly over a whole mountain.

**Add Surface** adds a surface of your own. Choose its material in the list **Layers** of the terrain, in **Details**.

## Put a road on it

Sculpting changes the ground for good. **Pieces** do not: they are entities that you can move, change and delete at any time, and the ground follows.

1. Click **Pieces**, and click **Road**.
2. Click each point of the road on the ground.
3. Press `Enter`.

![A road with four points, painted and pressed into the ground, in front of a lake and a mountain](Images/Terrain-Road.png)

| To | Do this |
| --- | --- |
| Move a point | Drag it. The ground follows it |
| Add a point | Hold `Ctrl` and click the line |
| Take a point away | Click it and press `Del` |
| Make the road wider | Click a point and drag one of the marks beside it |

A **Mountain**, a **Hill** or **Flat Ground** needs one click. The list under **Modifiers** shows what is on the ground, from the first to the last. A road below a mountain in the list cuts through it. The switch in front of a name turns it off for a while.

## Dig a tunnel

1. Click **Pieces**, and click **Tunnel**.
2. Click the ground in front of a hill, and then behind it.
3. Press `Enter`.

![Hills with a tunnel, a cave, an arch of stone and a cellar with straight walls](Images/Terrain-Caves.png)

**Cave**, **Arch** and **Cellar** need one click. You can walk through all of them. The picture shows the scene `Terrain/CavesAndArches`.

## When something is wrong

| You see | Do this |
| --- | --- |
| A click does not select entities | You are still in Terrain mode. Select **Select** in the menu at the top left of the viewport |
| Hills have corners | The points are too far apart for them. In **Details**, set **Ground Detail** to `50` or so: the ground then bends between its points |
| The brush does nothing on one terrain | Another terrain is selected, and the brush keeps to it. Select this one in the **Outliner** |
| A brush does not change a road or a mountain | They are pieces and come after the brushes. Move the piece, or turn it off |
| Two terrains change together | They share one **Sculpt** asset. Duplicate it for one of them |

## More

Rivers, lakes and the sea have their own page: [Water](Water.md). [Terrain](../Technical/Terrain.md) explains every value, how to start from an image, and how to make ground in code.
