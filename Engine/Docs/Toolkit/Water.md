# Water

Put a river, a lake, a waterfall or the sea into a level with a few clicks. Rivers and lakes dig their own beds, and the ground follows when you move them.

![A river flows from a mountain into a lake with a sandy shore. A waterfall drops from a cliff beside it](Images/Water-Scene.png)

The picture shows the scene `Terrain/LakeAndRiver` of the project Sandbox. You need a [terrain](Terrain.md) for the first two parts of this page.

## Make a lake

1. In the bar at the top of the viewport, click the button with the mountain, or press `Alt 2`.
2. Click **Pieces**, and click **Lake**.
3. Click along the shore, all the way around.
4. Click the first point again.

![A lake on green ground, with the points of its shore](Images/Water-Lake.png)

The water is as high as the lowest point of the shore.

## Let a river flow into it

1. Click **River**.
2. Click its points from the spring down, and end in the lake.
3. Press `Enter`.

![A river from a mountain into the lake. Its first point is selected](Images/Water-River.png)

Drag a point to move the river. Drag one of the marks beside a point to make it wider there.

For a **Waterfall**, click the edge that the water falls from. For the sea, click **Ocean**, and click the ground at the height that the water shall have.

## Change how it looks

Select the water, and set these in **Details**:

| Value | What it does | Try |
| --- | --- | --- |
| **Color** | The color of deep water | Green for a pond, brown for mud |
| **Clearness** | How deep you see into it | Small for a swamp, large for a mountain lake |
| **Wave Height**, **Wave Length** | The size of the waves | Small ones for a pond, large ones for the sea |
| **Flow** | How fast it runs down a river | `0` stands still |
| **Foam** | How far foam reaches from the shore | `0` for none |
| **Roughness** | How sharp it mirrors | `0` for a mirror |

## Water without a terrain

A pool in a house needs no terrain:

1. Make an entity, and add the component **Water**.
2. Set **Body** to **Rectangle**, and set its **Size**.
3. Move the entity to the height of the water.

## Water in a 2D game

The same component works in a 2D scene. Set **Body** to **Lake** and draw the bed as the line of its [spline](../Technical/Splines.md), from one shore to the other. What is under water shows through it.

![A lake between two shores in 2D, with a swimmer in it, a stream that flows into it and a lamp under water](../Technical/Images/Water-2D.png)

**Draw Order** decides what is in the water and what stands in front of it. The water covers sprites with the same order or a lower one. The picture shows the scene `Terrain/Water2D`, and `Terrain/Water2DAbove` is a pond seen from above.

## Let things float

1. Give the entity a **Body 3D** and a **Collider 3D**. In a 2D scene, use **Body 2D** and **Collider 2D**.
2. Add a **Floating** component.
3. Press **Play**. It bobs on the water, and a river takes it along.

Set **Under Water** to how much of it is under water when it lies still: `0.5` for wood, `0.9` for ice. Above `1` it sinks.

![Crates and a raft that float in a lake](Images/Water-Floating.png)

The picture shows the scene `Terrain/Floating` of the project Sandbox. `Terrain/Floating2D` shows the same in 2D.

## Swim in it

A character does not swim by itself. Your code can ask how deep a place is under water and which way it flows, and move your character with that. See [Ask for the water in code](../Technical/Water.md#ask-for-the-water-in-code).

## When something is wrong

| You see | Do this |
| --- | --- |
| The water of a lake stands too low | One point of its shore is lower than the others. Hold `Shift` and drag it up |
| The river goes uphill | Hold `Shift` and drag its points up or down, so that each one is lower than the one before |
| A crate falls through the water | It needs a **Floating** component, a collider, and a body of the type **Dynamic** |
| It lies too deep or too high | Change **Under Water** of its **Floating** component |
| You do not know where the water ends | Turn on **Water Surfaces** under **Show > World** |
| The water covers a sprite that stands in front | Give the sprite a higher **Draw Order** than the water |
| A valley fills with sea water | An ocean fills all ground below its surface. Use a **Lake** instead, or raise the valley |

## More

[Water](../Technical/Water.md) explains each kind of water and how to ask for it in code.
