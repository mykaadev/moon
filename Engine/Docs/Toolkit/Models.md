# Models

Double-click a mesh in the **Content Browser**, and it opens in a tab of its own. There you look at the model from all sides, see what it costs, and correct what came in wrong.

![The tree LeafyTree in its tab, with its facts on the right](Images/Models-Tree.png)

The picture shows `Meshes/LeafyTree` of the project Sandbox.

## Look at a model

| To | Do this |
| --- | --- |
| Turn around it | Drag with the left mouse button |
| Look around | Drag with the right mouse button |
| Come closer | Turn the wheel |
| See all of it again | Press `F` with the mouse over the picture |

The menu **Show** has a grid, the box around the model, and its **Sockets**: named places where you attach things, such as a sword in a hand. The view modes at its top show only a part of the look, such as the triangles.

## Correct its size

Many programs save models in other units, so a tree can come in as small as a pea.

1. Look at **Size** under **Geometry**. It is the length, the width and the height.
2. If the size is far off, a question shows above **Scale**. Click **Make 100 Times Larger** or **Make 100 Times Smaller**.
3. For any other size, change **Scale** under **Import**. `2` makes the model twice as large.

The model comes in again at the new size, in every scene that uses it.

## Let it bend in the wind

**Softness** says how a plant or a sign moves in the wind. See [Wind](Wind.md#make-a-plant-soft).

## Read the facts

| Fact | Meaning |
| --- | --- |
| **Triangles** | How detailed it is. The engine makes simpler copies for far away by itself |
| **Draws** | How many parts with a look of their own it has. Fewer is faster |
| **Images** | The pictures that its materials use |
| **Nodes** | The parts it is built from, such as the bones of a character |
| **Used By** | What uses it. Click one to open it |

## When something is wrong

| You see | Do this |
| --- | --- |
| The model is gray | Its materials have no images. Make a [material](Materials.md) and choose it in the **Static Mesh** of the entity |
| It lies on its side | Turn it in the program that made it, and import it again |
| Things fall through it | A mesh has no collider by itself. Add a **Collider 3D** to the entity |
| A list of **Warnings** | Each line says what the import left out, and why |

## More

- [Import files](../Technical/Assets.md)
- [Animated models](AnimatedModels.md) for characters that move
