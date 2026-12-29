# Gameplay Parts

The engine has ready-made parts for 3D and 2D games. Each part is a behavior: you add it to an entity, change its values in **Details**, and select **Play**. You do not write code. When you want more, your code calls the functions of the part.

## Start from a game that works

In the Launcher, select **New Project** and the **3D Third Person** template. You get a character that walks, runs and jumps, and a camera that follows it. The small level has stairs, a ramp, crates and a moving platform. Select **Play**: move with `W` `A` `S` `D`, look with the mouse, run with `Left Shift` and jump with `Space`.

Change it from there. The parts of the level are the prefabs in `Content/Prefabs` and `Blockout/Prefabs`.

## Use the parts in your game

The parts are in the **Add Component** menu of **Details**. A new project has them already.

If your game has C++ code and the parts are not there, add `"Gameplay"` to the `Dependencies` in `Source/MyGame/MyGame.cs`, and build.

## Basic shapes

These are ready-made parts that you place. To draw rooms and walls of any shape in the viewport, use [Blockout mode](Blockout.md).

A new project uses the module `Blockout`, which has simple parts to build a level before you have your own models. In the **Content Browser**, its folder is below `Content`:

| Folder | What it has |
| --- | --- |
| `Blockout/Prefabs` | **Block**, **Ball**, **Pillar**, **Spike** and **Pill**. Each one is a shape that things can stand on and hit. Start with these. |
| `Blockout/Shapes` | The models alone: **Box**, **Sphere**, **Cylinder**, **Cone**, **Capsule** and **Plane**, and **RoundBox**, **RoundCylinder** and **RoundCone** with soft edges |
| `Blockout/Materials` | The gray **Blockout** with its grid, and nine colors based on it |

Drag one into the Viewport and set its size with **Scale**. To change the part itself, select it and click **Duplicate**: the copy is in your project.

Every part has a grid with squares of 1 m. You can read sizes from it: a wall that is 3 m high has three squares. A larger part gets more squares, not larger ones.

A **Block** has round edges. They stay as wide when you scale it, so a long wall looks as soft as a crate. For a round box that you add yourself, turn on **Keep Round Edges** in its **Static Mesh**.

### Give a part a color

Select the part and choose a color in **Material** of its **Static Mesh**. Each color has the name of its use, so a level is easy to read:

![Blocks in each color, with ramps, a ball and a wall behind them](Images/Reference-Blockout.png)

| Color | Use it for |
| --- | --- |
| `Ground` | Where you walk |
| `Wall` | What stops you |
| `Climb` | What you can climb |
| `Danger` | What hurts you |
| `Goal` | Where you must go |
| `Water` | Water |
| `Moving` | Doors, lifts and platforms |
| `Pickup` | What you can take |
| `Trigger` | A place where something happens |

For the ground, set the **Material** of a [Terrain](Terrain.md) to `Blockout`. For one part in a color of its own, use `Blockout` and change the **Tint** of its **Static Mesh**.

For a color of your own, duplicate one into your project and change it. All colors follow the `Blockout` material in everything but their color. See [material files](Rendering3D.md#give-a-mesh-another-material).

### Sizes

They are 100 cm wide, and the capsule is 200 cm high. These are also the sizes of a new **Collider 3D**, so you only choose its **Shape**: `Box`, `Sphere` or `Capsule`. For a cylinder or a cone, choose `Mesh`.

If your game has C++ code and the folder is not there, add `"Blockout"` to the `Dependencies` of your game module.

## Character

A character walks, runs, jumps and falls. It slides along walls, walks up steps and slopes, rides on lifts and pushes crates.

![A 2D character runs down a ramp, with a stair behind it and crates ahead](Images/Reference-Character2D.jpg)

### Make a character

1. Make an entity where the feet of the character must be.
2. Add a **Collider 3D**. Set **Shape** to `Capsule`, **Radius** to `35`, **Height** to `180` and **Offset** to `(0, 0, 90)`.
3. Add a **Body 3D**. Set **Type** to `Kinematic` and **Gravity Scale** to `2`.
4. Add a **Character**.
5. For its picture, make a child entity with a **Static Mesh**.

### Make a 2D character

1. Turn on **2D Scene** in the **World Settings**, and set **Plane**: `Side` for a platform game, `TopDown` for a game that you see from above.
2. Make an entity with a **Sprite**, where the feet of the character must be.
3. Add a **Collider 2D**. From the side, set **Shape** to `Capsule`, **Radius** to `30`, **Height** to `180` and **Offset** to `(0, 90)`. From above, use a `Circle`.
4. Add a **Body 2D**, and set **Type** to `Kinematic`.
5. Add a **Character**. From above, set **Turn Rate** to `0` if it has a picture for each direction.

From the side, it walks left and right, jumps and falls. From above, it walks in all directions, and does not jump.

Its picture turns to where it goes. An [Animator](Animation.md) plays the pictures of that direction, and a sprite without one is mirrored. The scenes `Physics2D/Platforms` and `Physics2D/Courtyard` of the project Sandbox have both types.

### Control it from code

Get the character of an entity, and tell it what to do:

```cpp
#include "Gameplay/Characters/Behaviors/BCharacterBehavior.h"

BCharacterBehavior& Guard = *GetEntity().FindBehavior<BCharacterBehavior>();
Guard.Move(ToPlayer.GetSafeNormal());    // Until the next call
Guard.SetRunning(true);
Guard.Jump();
```

| Function | What it does |
| --- | --- |
| `Move(Direction)` | Goes in a direction until the next call. A direction of length 1 is the full speed, and zero stops |
| `SetRunning(bRunning)` | Runs, or walks |
| `Jump()` | Jumps, also when it lands a moment later |
| `DropDown()` | Falls through the platform that it stands on, when the collider of that has **One Way** on |
| `Launch(Velocity)` | Throws it, such as from a spring |
| `Teleport(Location)` | Puts its feet at a place at once, and stops it |
| `IsOnGround()`, `GetGround()` | Tell you if it stands, and on which entity |
| `GetVelocity()` | Tells you how fast it goes, without the movement of a lift under it |

To do something when it jumps or lands, bind its events in `OnSetup`:

```cpp
void BFootstepsBehavior::OnSetup()
{
    FindBehavior<BCharacterBehavior>()->OnLanded.Add(this, &BFootstepsBehavior::PlayLanding);
}

void BFootstepsBehavior::PlayLanding(float FallSpeed)
{
    // FallSpeed is in centimeters per second
}
```

### Properties

| Property | Default | Meaning |
| --- | --- | --- |
| `WalkSpeed`, `RunSpeed` | `350`, `650` | The speeds, in centimeters per second |
| `Acceleration` | `4000` | How quickly it changes its speed on the ground |
| `AirAcceleration` | `1200` | How quickly it changes its speed in the air. `0` gives no control there |
| `TurnRate` | `720` | How fast it turns to where it goes, in degrees per second. `0` never turns. From the side, only its picture turns, at once |
| `JumpHeight` | `130` | The height of a jump, in centimeters, at any gravity |
| `JumpForgiveness` | `0.1` | A jump this many seconds after a ledge, or before landing, still counts |
| `StepHeight` | `40` | The tallest step that it walks up, in centimeters |
| `MaxSlope` | `46` | The steepest slope that it stands on, in degrees |
| `PushForce` | `100000` | How hard it pushes. The default moves a crate of up to about 150 kg |

The size of the character is the capsule of its collider. **Gravity Scale** of its body tells how fast it falls: a larger number gives a shorter jump of the same height.

### Limits

- Without a capsule and a kinematic body, the character gives one warning and stays still.
- A door or a lift that moves into it pushes it aside. When there is no space, the two overlap and nothing hurts the character. Damage is for your game.
- It does not climb or hang from a ledge.
- In 2D, it jumps up through a platform only when the collider of the platform has **One Way** on. It drops down through that platform when the player holds down and jumps, or when your code calls `DropDown()`.
- It does not choose an animation. An [animation graph](../Toolkit/AnimatedModels.md#decide-what-plays) does that, and can follow `Character.Velocity` and `Character.bOnGround`.

## Player Control

A player control lets the player drive the **Character** on the same entity. Forward is where the camera looks. In a 2D scene, it is up in the picture.

### Let the player control a character

1. Add a **Player Control** to the entity of the character.
2. Make sure that the [input file](Input.md#add-an-action) of your project has a context named `Play` with these actions. A new project has them:

| Action | Type | What it does |
| --- | --- | --- |
| `Move` | `Axis2D` | Walks |
| `Run` | `Bool` | Runs while the player holds it. You can leave it out |
| `Jump` | `Bool` | Jumps. In a 2D scene from the side, it drops through a one-way platform while `Move` points down. Use the trigger `Pressed`. You can leave it out |
| `Look` | `Delta2D` | Turns the [follow camera](#follow-camera), in degrees |

The player control turns the context on and off, so your code does not do it.

To use other names, open **More** in **Details** and choose your own context and actions. The follow camera and the free camera have the same fields.

### Stop the controls while a menu is open

Turn the player control off. The character stops, and the camera lets go of the mouse:

```cpp
#include "Gameplay/Characters/Behaviors/BPlayerControlBehavior.h"

if (BPlayerControlBehavior* const Player = BPlayerControlBehavior::FindPlayer(GetWorld()))
{
    Player->SetEnabled(false);
}
```

Keep the pointer, and turn the same player control on again when the menu closes. `FindPlayer` finds only a control that is on.

### Change to another character

Turn off the player control of the first character, and turn on the one of the second character. The order does not matter. The follow camera goes to the second character.

### Limits

- There is one player. When two player controls are on, the same keys drive both characters.

## Follow Camera

A follow camera stays behind the player, as in a third-person game. The player turns it with the mouse or a stick. It stays on the near side of walls.

### Make a follow camera

1. Make an entity with a **Camera**.
2. Set **Projection** to `Perspective`, and **Priority** to `1`, so that it wins over the other cameras of the scene.
3. Add a **Follow Camera**.

It finds the player by itself. To follow another entity, set **Target**.

In a 2D scene, use an `Orthographic` camera. It then goes along with the player on the plane, and does not turn. **Height** is the point above the feet that stays in the middle of the picture. From above, the middle is the player itself.

The player turns the camera with the action `Look` in the context `Play`. The camera holds the mouse while a [Player Control](#player-control) is on.

### Properties

| Property | Default | Meaning |
| --- | --- | --- |
| `Target` | empty | The entity that it follows. Empty follows the player |
| `Distance` | `450` | How far behind it stays, in centimeters. In a 2D scene, a target that jumps farther than this at once takes the camera along at once |
| `Height` | `150` | The point that it turns around, in centimeters above the feet of the target. Keep this point inside the collider of the target |
| `PitchRange` | `-75` to `60` | The lowest and the highest angle that it looks at, in degrees |
| `FollowRate` | `18` | How fast it catches up with the target. A larger number is stiffer. `0` does not lag |
| `CollisionRadius` | `20` | The size of the ball that keeps it out of walls, in centimeters |
| `PassedLayer` | empty | A [collider layer](Physics3D.md) that it looks through, such as the layer of your crates |

### Control it from code

```cpp
#include "Gameplay/Cameras/Behaviors/BFollowCameraBehavior.h"

BFollowCameraBehavior& Follow = *Camera.FindBehavior<BFollowCameraBehavior>();
Follow.Follow(Boss);          // Until you call it with an empty entity
Follow.Look(90.0f, -10.0f);   // Degrees about up, and above level
```

When the target jumps to a place far away, the camera jumps too.

## Free Camera

A free camera flies through the scene, to look around or to take pictures. The place where the camera starts is the place of the entity. The player must see the world through it.

1. Add an entity with a **Camera** and a **Free Camera**. Do not give it a parent.
2. In your input asset, add the context `FreeCamera` with these actions. `Projects/Sandbox/Content/Input/Sandbox.asset` has an example.

| Action | Type | Effect |
| --- | --- | --- |
| `FreeCameraMove` | `Axis2D` | Fly to the right, and where the camera looks |
| `FreeCameraLift` | `Axis1D` | Fly up and down |
| `FreeCameraLook` | `Axis2D` | Turn |
| `FreeCameraFast` | `Bool` | Hold it to fly faster |

| Property | Default | Effect |
| --- | --- | --- |
| `FlySpeed` | `900` | Centimeters per second |
| `FastMultiplier` | `5` | How many times faster it is while you hold `FreeCameraFast` |
| `TurnRate` | `80` | Degrees per second |

The context is on while the player sees the world through this camera. Turn on **Free Camera** only when you need it, because the two contexts `Play` and `FreeCamera` can use the same keys.

## Mover

A mover moves an entity between two places, such as a lift, a platform or a sliding door. The start is the place of the entity in the scene.

### Make a lift

1. Make an entity with a **Static Mesh** and a **Collider 3D** of the same size. In a 2D scene, use a **Sprite** and a **Collider 2D**.
2. Add a **Body 3D**, or a **Body 2D** in a 2D scene, and set **Type** to `Kinematic`. The lift then carries and pushes what it meets.
3. Add a **Mover** and set **End Offset** to the distance that it travels.

When a lift has child entities with their own colliders, give each child a kinematic **Body 3D** too.

### Make a door that your code opens

Turn off **Loops**, and call the mover:

```cpp
#include "Gameplay/Movers/Behaviors/BMoverBehavior.h"

Door.FindBehavior<BMoverBehavior>()->GoToEnd();     // Opens it
Door.FindBehavior<BMoverBehavior>()->GoToStart();   // Closes it
```

### Properties

| Property | Default | Meaning |
| --- | --- | --- |
| `EndOffset` | `(0, 0, 300)` | Where the end is from the start, in centimeters along the axes of the parent |
| `TravelTime` | `2` | The time from one end to the other, in seconds. It starts and stops softly |
| `WaitTime` | `1` | The time that it waits at each end, in seconds |
| `StartProgress` | `0` | Where it is when the game starts: `0` at the start, `1` at the end. Use different numbers to keep several platforms apart |
| `bLoops` | on | It goes there and back. When off, it waits for your code |

## Spinner

A spinner turns an entity without end, such as a fan, a coin or a turning platform. Add a **Spinner** and set **Turn Rate**.

`TurnRate` is the speed about its own forward, right and up axes, in degrees for each second. The default, `(0, 0, 90)`, turns it about up. With a collider and a kinematic body, it turns the things that stand on it.

One entity can have a mover and a spinner.

## Source

| Type | Responsibility |
| --- | --- |
| `BCharacterBehavior` | Moves an entity as a character |
| `BPlayerControlBehavior` | Gives the input of the player to the character |
| `BFollowCameraBehavior` | Keeps a camera behind the player |
| `BFreeCameraBehavior` | Flies a camera with input actions |
| `BMoverBehavior` | Moves an entity between two places |
| `BSpinnerBehavior` | Turns an entity without end |

The module is in `Engine/Source/Features/Gameplay`.
