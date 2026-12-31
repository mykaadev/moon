# 14. Walking Around

**Guide 14 of 26** · Previous: [A New Place in 3D](13-ANewPlaceIn3D.md) · Next: [Building Rooms](15-BuildingRooms.md)

In this guide, you put a player on the island. The player walks, runs and jumps, and the camera follows. You write no code: moon has ready-made behaviors for this.

## Before you start

- Make the scene from [guide 13](13-ANewPlaceIn3D.md). At the least, you need a 3D scene with a ground that has a collider, a light, and a **Camera** with the *Perspective* projection.

## 1. Make the player

The place of the player's entity is the place of its feet. A **capsule**, a cylinder with round ends, is the shape that the physics uses for its body.

1. Press `Ctrl Shift N`, then `F2`, and call the new entity `Player`.
2. Set its **Location** to `-600`, `0`, `0`.
3. Add these components with **Add Component**, and set their values:

| Component | Values |
| --- | --- |
| **Collider 3D** | **Shape** `Capsule`, **Radius** `35`, **Height** `180`, **Offset** `0`, `0`, `90` |
| **Body 3D** | **Type** `Kinematic`, **Gravity Scale** `2` |
| **Character** | |
| **Player Control** | |

Some values are below **More** in their component.

A **kinematic** body goes where the code says. **Character** is that code: it walks up steps, slides along walls, falls and pushes. **Player Control** gives it the input of the player: the *Move*, *Run* and *Jump* actions that a new project has.

## 2. Give it a body

The player works now, but nobody can see it.

1. Right-click *Player* in the Outliner, add an empty entity below it, and call it `Body`.
2. Set its **Location** to `0`, `0`, `90`, and its **Scale** to `0.7`, `0.7`, `0.9`.
3. Add a **Static Mesh**. Set **Mesh** to `Capsule` and **Material** to `Moving`.

*Body* is a **child** of the player: its place counts from the player's feet, and it goes where the player goes. When you have a model of a person, you change only this child.

## 3. Let the camera follow

1. Select *Camera*.
2. Set **Priority** in **Camera** to `1`, so that this camera wins when there are more.
3. Add a **Follow Camera**.

It finds the player by itself. **Distance** is how far behind it stays, and **Height** is the point above the feet that it turns around.

## 4. Play

1. Press `Ctrl S`, then `Alt P`.

| To | Do this |
| --- | --- |
| Walk | `W` `A` `S` `D` |
| Look around | Move the mouse |
| Run | Hold `Left Shift` |
| Jump | `Space` |

![The player, an orange capsule, walks over the green ground to two crates](Images/Guide-Walking.png)

2. Walk against the crates, and jump onto them.
3. Press `Escape`.

Change how it feels: **Walk Speed**, **Run Speed** and **Jump Height** are in **Character**. You can also change them while you play, and click **Keep** in the notice that shows when you stop.

> [!NOTE]
> The keys are in the asset `Play` in the folder `Input`. [Guide 6](06-ReadingInput.md) shows how to change them.

## When something is wrong

| You see | Do this |
| --- | --- |
| The player does not move | Set **Type** in **Body 3D** to `Kinematic`, and **Shape** in **Collider 3D** to `Capsule` |
| It hangs above the ground | Set the third number of **Offset** in **Collider 3D** to `90`, half of its height |
| It falls through the ground | The ground has no **Collider 3D**. A **Block** from `Blockout/Prefabs` has one |
| The picture does not follow | Another camera has a higher **Priority** |

## Result

You walk around in your own place. [Gameplay Parts](../Technical/Gameplay.md) lists all values of the character and the camera, and shows how code can control them.

## Next

[Guide 15: Building Rooms](15-BuildingRooms.md)
