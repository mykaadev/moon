# Cloth

A **Cloth** component lets the Static Mesh or the Sprite of its entity hang and blow like cloth. To set it up in the editor, see the [picture guide](../Toolkit/Cloth.md).

## Add a cloth in code

```cpp
#include "Cloth/Components/CClothComponent.h"

Banner.AddComponent<CClothComponent>().HeldAt = EClothHold::TopCorners;
```

`Banner` needs a transform, and a Static Mesh or a Sprite. If your game has C++ code from before, add `"Cloth"` to the `Dependencies` of your game module. See [Modules](Modules.md).

Move the entity, and the cloth follows what holds it. A teleport takes all of it along as it hangs. You can change every value while the game runs.

## Let a sprite hang

A Sprite with a Cloth bends as a flag, a curtain or a cape does. It keeps its texture, its tint and its **Draw Order**.

1. Turn on **2D Scene** in the **World Settings**, and set the gravity along the plane.
2. Select the sprite, and add a **Cloth**.
3. Set **Held At**. The top and the left are those of its picture.
4. Press Play.

- The wind of the scene blows it, and a **Collider 2D** stops it.
- A sprite that you mirror turns over with its cloth, so a cape stays on the back.
- A cloth does not touch the colliders of its parents. So a cape hangs in front of the body that wears it.
- When the size of the picture changes, such as between two frames of a flipbook, the cloth starts again. Give those frames one size.

## Reference

| Property | Default | Effect |
|---|---|---|
| `HeldAt` | `TopEdge` | What stays with the entity: `TopEdge`, `TopCorners`, `SideEdge`, `SideCorners`, `Nothing` or `Model` |
| `Weight` | 0.3 | Kilograms for each square meter. The wind moves light cloth more |
| `Stiffness` | 0.1 | How much it resists folds, from 0 to 1 |
| `Damping` | 0.1 | How fast it comes to rest, from 0 to 1 |
| `WindShare` | 1 | How much of the [wind](Wind.md) it feels |
| `bCollides` | true | Stays outside of the spheres, capsules and boxes with a Collider 3D. In a 2D scene, also of what has a Collider 2D |
| `Distance` | 2 cm | How far it stays from them |
| `RestsBeyond` | 6000 cm | From this far away it keeps its shape |

Top is along Z of the mesh. The side is the left one as you look at its front, at its highest Y. With `Model`, a cloth is held where a material of the model has the custom property `ClothHeld`.

## How it works

1. **Points.** Corners of the mesh at the same place become one point. Threads run along the edges of the triangles, and across from one triangle to the next. A sprite gets a grid of points, with 21 along its longer side.
2. **Steps.** In each fixed step, the engine solves the cloth in eight short parts. The gravity of the scene and the air push the points. Then the threads pull them back to their length. Many short parts keep cloth from stretching like rubber.
3. **Colliders.** The engine asks the scene once per step what is solid nearby, and pushes the points out of it. This includes the [3D physics](Physics3D.md) and the [2D physics](Physics2D.md).
4. **Picture.** The corners go to the graphics card in each frame, between the last two steps. So cloth moves smoothly at any frame rate, and casts the shadow of its folds. A sprite is drawn bent, with its folds a little darker.

## Cost

The cost grows with the number of points. Each cloth is one piece of work, so several of them share the processor's cores. The zones `Cloth.Move` and `Cloth.Show` tell the time. See [Profiling](Profiling.md).

- A mesh has 8192 points at the most. The meshes `Sheet` and `SideSheet` have 625.
- A cloth beyond `RestsBeyond`, out of sight, or on an entity that is off, does not move and costs almost nothing. Near the edge of the picture it still moves, because its shadow may show.

## Limits

- Cloth does not meet itself or other cloth, so deep folds can pass through each other.
- It does not push bodies. A heavy ball does not hang in it.
- Meshes and height fields as colliders do not stop it.
- A mesh that bones move cannot also be cloth. Use a mesh of its own for a cape.

## Source

| Type | Responsibility |
|---|---|
| `CClothComponent` | The properties |
| `SClothsSubsystem` | Finds the cloths of a world, moves them and shows them |
| `LClothShapesLibrary` | Makes points and threads from a mesh or a picture, and the corners or the bent picture from the points |
| `CSpritePoseComponent` | How a sprite is bent. Your own code can set it too |
| `LClothStepsLibrary` | Moves the points |

The code is in `Engine/Source/Features/Cloth`.
