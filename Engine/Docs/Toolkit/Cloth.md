# Cloth

Flags wave, curtains part around someone who walks through, and a cape follows its hero. A **Cloth** does this to any flat mesh.

![A flag on a pole, two curtains, washing on a line, a table with a tablecloth, and a character with a cape](Images/Cloth-Scene.png)

The picture shows the scene `Cloth/Cloths` of the project Sandbox. Open it and press **Play**. `WASD` walks and `Shift` runs.

## Hang up a cloth

1. In the **Content Browser**, open `Cloth/Prefabs`.
2. Drag **Flag** or **Curtain** into the viewport.
3. Scale it to the size that you want.
4. Press **Play**. In the editor, cloth keeps the shape of its mesh.

A flag needs a [wind](Wind.md) to wave. Cloth feels the same gusts as the grass around it.

## Make your own

1. Select an entity with a **Static Mesh**. The meshes `Sheet` and `SideSheet` in `Cloth/Meshes` are flat and have the right triangles.
2. Click **Add Component** and choose **Cloth**.
3. In **Held At**, choose what stays with the entity.

![The values of a Cloth in the Details panel](Images/Cloth-Details.png)

| Held At | For |
| --- | --- |
| **Top Edge** | A curtain, a cape |
| **Top Corners** | Washing on a line, a banner on two ropes |
| **Side Edge** | A flag on its pole. It is the left edge as you look at the front of the mesh |
| **Side Corners** | A flag on two rings |
| **Nothing** | A cloth that falls onto a table |
| **Model** | What you mark in the model. See [below](#mark-what-is-held-in-your-3d-editor) |

The other values say what it is made of:

| | Weight | Stiffness | Damping |
| --- | --- | --- | --- |
| Silk | 0.1 | 0 | 0.05 |
| A flag | 0.15 | 0.05 | 0.1 |
| A cape | 0.5 | 0.15 | 0.3 |
| A thick curtain | 1 | 0.1 | 0.25 |
| Leather | 1 | 0.5 | 0.3 |

Set **Wind Share** to 0 for a cloth indoors.

> [!NOTE]
> Details shows first what you need most. Click **3 More** at the end of **Cloth** to see the other values, such as **Damping**.

## Let someone walk through

Cloth stays outside of every **Collider 3D** that is a sphere, a capsule or a box. Characters have a capsule already, so nothing else is needed.

![A character runs through a gate, and the two curtains part around it](Images/Cloth-Curtain.png)

If a body shows through the cloth, click **3 More** and raise **Distance**.

## Give a character a cape

1. Drag the prefab **Cape** onto your character in the **Outliner**.
2. Add an **Attach to Bone** to the cape, and choose a bone at the neck or the shoulders.
3. Move and rotate the cape until its top edge lies along the shoulders.

![A character that runs, with a cape that flies behind it](Images/Cloth-Cape.png)

The capsule of the character keeps the cape off its back.

## Hang up a picture in a 2D game

A **Sprite** can be a cloth too, such as a banner or the cape of a 2D character.

1. Turn on **2D Scene** in the **World Settings**.
2. Select the sprite. Click **Add Component** and choose **Cloth**.
3. Set **Held At**, and press **Play**.

![Two banners on the wall of a street in 2D](../Images/Street2D.jpg)

The wind of the scene blows it, and a **Collider 2D** stops it. The picture shows the scene `Lights/Street2D` of the project Sandbox.

## Mark what is held in your 3D editor

When neither an edge nor its corners fit, such as for a cape with a collar:

1. Give the part that must stay a material of its own.
2. Add the custom property `ClothHeld` to this material, with the value `true`.
3. In moon, set **Held At** to **Model**.

Good cloth has triangles of about the same size, 3 to 10 centimeters wide. Fewer make stiff folds, and more cost time.

## When something is wrong

| You see | Do this |
| --- | --- |
| It hangs like a board | Its mesh has too few triangles. Use `Sheet`, or divide your mesh more |
| It falls down | Nothing holds it. Choose another **Held At** |
| It passes through something | Only spheres, capsules and boxes push it. Add one of these |
| A flag hangs down | Add a **Wind** to the scene, or lower **Weight** |
| It stands still far away | Click **3 More** in **Cloth** and raise **Rests Beyond** |

## More

[Cloth for programmers](../Technical/Cloth.md) shows how it works and what it costs.
