# Physics

Something fell through the floor, or a crate never comes to rest? The **Physics** panel shows what the physics knows: each body, whether it moves, and what touches what.

![The Physics panel with a list of bodies, some asleep and some awake](Images/Physics-Panel.png)

The picture shows the scene `Physics3D/CrateStacks` of the project Sandbox while it plays.

## Find out why something falls through the floor

1. Open **Window > Debug > Physics** and press **Play**.
2. Click **Static Colliders** and **Moving Bodies** at the top. The viewport shows the real shape of each thing over its picture.
3. Look at the floor. Without lines, it has no collider.
4. Click the thing in the list. **Shape** tells what it collides with, and **Type** whether physics moves it.

| Button | Draws |
| --- | --- |
| **Static Colliders** | What stands still: floors and walls |
| **Moving Bodies** | What physics or your code moves |
| **Triggers** | Shapes that only notice what goes in |
| **Contacts** | Where two things touch |
| **Velocities** | Which way each body goes, and how fast |

## Read the list

| Column | Meaning |
| --- | --- |
| **Type** | **Static** never moves, **Dynamic** falls and gets pushed, **Kinematic** moves only as your code says |
| **State** | **Awake** moves now. **Asleep** lies still and costs nothing |
| **Speed** | In centimeters per second |

Turn on **Awake only** to see what still moves. If a stack never sleeps, something pushes it all the time. The tab **Contacts** lists what touches now, and what is inside a trigger.

Click a row to select the entity. Double-click it to look at it in the viewport.

## When something is wrong

| You see | Do this |
| --- | --- |
| "No bodies in this scene." | Press **Play**. If it still says so, no entity has a **Collider 3D**, or a **Collider 2D** in a 2D scene |
| A crate hangs in the air | Its **Type** is **Static** or **Kinematic**. Set the type of its body to **Dynamic** |
| A crate falls through water | Give it a **Floating** component. See [Let things float](Water.md#let-things-float) |
| The shape is larger than the picture | Change the size of the collider in **Details** |

## More

- [3D physics](../Technical/Physics3D.md) and [2D physics](../Technical/Physics2D.md)
- [Making things collide](../Guides/07-MakingThingsCollide.md), a lesson for beginners
