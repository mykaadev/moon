# Materials

A **Material** says how a surface looks: its color, how it shines, and its images. You can set it with a few values, or build it from nodes, such as bricks with snow on every side that faces up.

![The tab of the material Bricks. A ball shows the material, and its values are on the right](Images/Materials-Simple.png)

## Make a material

1. Right-click an empty place in the **Content Browser** and select **Material**.
2. Double-click it to open its tab.
3. Set its values on the right. The ball shows each change at once.

Above the ball, choose another shape, or a mesh of your project. **Studio** and **Scene** choose the light.

To give a mesh the material, set **Material** on its **Static Mesh** component. [3D Rendering](../Technical/Rendering3D.md#material-file) lists each value, and shows how to make [glass and water](../Technical/Rendering3D.md#glass-and-water).

## Go from values to nodes

At the top of the tab, select **Graph**:

![The switch between Simple and Graph at the top of the tab](Images/Materials-Switch.png)

The first time, this makes a **Material Graph** beside the material, with its name and `Graph` at the end. The nodes do what the values did, so the material looks the same. Only a grid of **Square** is not kept. To go back, press `Ctrl Z`. The graph stays in the **Content Browser**, where you can delete it.

![The same material as nodes. The ball is on the left, and the nodes are beside it](Images/Materials-Graph.png)

What reaches the node **Surface** is what shows. A material can be made of nodes when its **Kind** is **Solid** or **Glass**. Water cannot.

## Add snow

This example puts snow on the bricks where they face up. The [Graph Editor](GraphEditor.md) shows how to add and link nodes.

![The new nodes: Facing, Split, Step, Number, Add, Color and Mix, linked to Surface](Images/Materials-Nodes.png)

1. Add **Facing** and link it to **Split**. **Z** is now 1 where the surface faces up, 0 on a wall, and -1 where it faces down.
2. Add a **Number** with the name `Snow Starts` and the value 0.4. Add an **Add** that puts 0.2 on top of it.
3. Add a **Step**. Link **Z** to **Value**, the number to **From**, and the sum to **To**. It gives 0 where there is no snow and 1 where there is, with a soft edge between.
4. Add a **Color** with the name `Snow`, and make it white.
5. Add a **Mix**. Link the color of the bricks to **First**, the snow to **Second**, and the step to **Share**.
6. Link the mix to **Color** of **Surface**.

![The bricks with snow on top, and all nodes of the graph](Images/Materials-Snow.png)

The small picture on a node shows what the node gives: gray for a number, and the colors themselves for a color. A place shows as red and green. A node that depends on how the surface faces, such as **Facing**, shows a ball, and each other one a square of 1 m. A node with a problem has no picture.

A changed number, color or image shows at once. New nodes and links take a few seconds to show. Until then, the ball keeps its last look.

[Make a material from nodes](../Technical/Rendering3D.md#make-a-material-from-nodes) lists all nodes.

## Use a value in several places

A long link across the graph is hard to follow. Give the value a name instead:

1. Add a **Set Value**, type a name such as `Wetness`, and link the value to it.
2. Wherever you need it, add a **Get Value** with the same name.

![A Set Value at the left, and two Get Value nodes that read it](Images/Materials-NamedValues.png)

Each name can be set once in a graph. The name is only for the graph itself: to let materials change a value, give a name to its **Number**, **Color** or **Image**.

## Write shader code

Add a **Code** node to work something out that no other node does. Its details are on the right:

![A Code node, and its code, inputs and result in the details](Images/Materials-Code.png)

- **Code** is one value, such as `A * B`, or several lines that end with `return`. It is [Slang](https://shader-slang.org), which is close to HLSL.
- **Inputs** are the names that the code uses. Each one is also a pin. One without a link is 0.
- **Result** says how many numbers the code gives.

The code also knows the point of the surface:

| In the code | What it is |
| --- | --- |
| `At.Texture` | The place on the texture of the mesh |
| `At.World` | The place in the world, in cm |
| `At.Normal`, `At.ToEye` | The way that the surface faces, and the way to the eye |
| `At.Distance` | How far away the eye is, in cm |
| `At.Time` | The seconds that the world has run |

This code makes rings that grow:

```
const float Way = length(At.Texture - 0.5);
return lerp(A, B, sin(Way * 40.0 - At.Time * 2.0) * 0.5 + 0.5);
```

When the code has a mistake, the node says what is wrong and in which line, and the material keeps its last look.

## Cut holes

Link a number to **Opacity** of **Surface**. The surface has a hole wherever that number is less than 0.5, and its shadow has the same holes. This example lets metal dissolve:

![A ball with holes that glow at their edges, and the nodes that make them](Images/Materials-Holes.png)

1. Add a **Noise**. It gives soft spots between 0 and 1.
2. Add a **Number** with the name `Gone`. The higher it is, the more of the metal is gone.
3. Add a **Subtract** that takes the number away from the noise. What is less than 0 becomes a hole.
4. Add an **Add** that puts 0.5 on top, and link it to **Opacity**.

For the edges that glow, link the **Subtract** to a **Step** that goes from 0.05 to 0, and that to **Glow Strength** through a **Multiply**.

A **Time** that leads to **Opacity** makes the holes move while the game runs, and their shadows with them.

To see the inside through the holes, set **Sides** of the material to **Both**.

## Make glass

Double-click **Surface** to show all of it, and turn on **Glass**. **Color** is now the tint of the glass, and **Opacity** says how much it hides of what lies behind it.

![A ball of green glass with stripes that hide more, and its nodes](Images/Materials-Glass.png)

## Change a graph without opening it

Every **Number**, **Color**, **Image** and **Normal Image** that has a name is also a value of the material. Select **Simple** to see them under **Graph Values**:

![The values Color Map, Color, Snow, Snow Starts, ORM Map, Metallic, Roughness and Normal Map](Images/Materials-Values.png)

A value that you change here belongs to this material only, and an arrow appears beside it. Select the arrow to go back to the value of the graph.

So one graph can serve many materials:

1. Make another material.
2. Under **Graph**, set **Graph** to the same graph.
3. Change its values.

Such materials share the work of the graph, so a project with many of them needs only one shader.

## Change all materials of a scene at once

Rain makes everything wet, not one wall. Let the materials read such a value from the scene:

1. In the graph, add a **Scene Value**. Type the name `Snow Starts`, and link it where the number was.
2. Set **Otherwise**. It is what the node gives in a scene that does not have the value, and in the pictures of the graph.

   ![The node Scene Value with the name Snow Starts, linked to Add and Step](Images/Materials-SceneValue.png)

3. In the scene, click an empty place in the viewport. **Details** shows the **World Settings**.
4. Under **Scene Values**, add one with the same name, and change its number.

   ![The World Settings with a scene value Snow Starts](Images/Materials-WorldSettings.png)

Every material that reads this name changes at once, in the scene and in the game. A scene value is a number, a color or a vector, so give the node and the value the same **Kind**.

The code of a game changes it while it runs, also every frame:

```cpp
#include "World/Scenes/Libraries/LSceneValuesLibrary.h"

LSceneValuesLibrary::Set(GetWorld(), "Snow Starts", 0.2f);
```

## Open the graph itself

Double-click a **Material Graph** in the **Content Browser** to open it alone. The ball then shows it with the values of its nodes, and **Used By** lists the materials that it changes.

![The graph RustyPaint in its own tab, with two materials under Used By](Images/Materials-Asset.png)

The project Sandbox has graphs to look at. The scene `Materials/MaterialGraph` shows `MossyBricks` and `RustyPaint` on walls and balls, and `Materials/GraphHolesAndGlass` shows `Dissolving`, `Perforated` and `StripedGlass`.

## With commands

```
> material.makegraph Materials/Wall
> graph.add Materials/WallGraph --type=MaterialNoiseNode --id=spots
> graph.check Materials/WallGraph
```

`material.makegraph` does what **Graph** does the first time. The commands of the [Graph Editor](GraphEditor.md#change-a-graph-from-a-script) change the nodes.

## Problems

| You see | Cause |
| --- | --- |
| **Graph** cannot be selected | The material is water, or it belongs to the engine or a plugin |
| A node has a red outline | Two values do not fit, or something is missing. Hold the mouse over it to read why. The material shows without its graph until you fix it |
| A value is missing under **Graph Values** | Its node has no name, or nothing links it to **Surface** |
| The surface is gone | What reaches **Opacity** is less than 0.5 everywhere |
| A **Scene Value** always gives **Otherwise** | The **World Settings** of the scene have no value with exactly this name |
| **Get Value** has a red outline | No **Set Value** of this graph has its name |
| Two nodes change together | They have the same name |
