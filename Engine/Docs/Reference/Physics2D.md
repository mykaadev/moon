# Physics 2D

The 2D physics moves bodies, makes them bounce off each other, and tells your behaviors when things touch. An entity takes part with two components: a **Body 2D** says how it moves, a **Collider 2D** gives it a shape. Every game world has the physics already; it runs each fixed step, in the `Physics` tick group, with [Box2D](https://box2d.org).

![Moon Miner with show colliders, bodies and velocities: a circle around each body, a line for the ship's velocity](../Images/Reference-Physics2D.png)

## A body

```cpp
FBody2DComponent& Body = Ship.Add<FBody2DComponent>();     // Dynamic by default
FCollider2DComponent& Shape = Ship.Add<FCollider2DComponent>();
Shape.Radius = 45.0f;                                        // a circle, in centimeters
Shape.Restitution = 0.4f;                                    // keeps 40% of its speed in a bounce
```

| Body type | Moves | Pushed by others |
| --- | --- | --- |
| `Static` | never: walls, the ground | no |
| `Kinematic` | at its velocity: moving platforms, drifting rocks | no, but it pushes dynamic bodies |
| `Dynamic` | at its velocity, and bounces: the player, crates | yes |

A Collider 2D without a Body 2D is a static body of its own, such as a wall. A collider is a `Circle` (`Radius`) or a `Box` (`Size`), moved off the entity's center with `Offset`. `Density`, `Friction` and `Restitution` set how heavy, grippy and bouncy it is.

## Steering

Set the velocity to steer a body; set the entity's transform to move it there at once. The physics reads both before its step and writes the new place and velocity back after it.

```cpp
void MShipController::OnFixedUpdate(float FixedDeltaTime)
{
    FBody2DComponent& Body = GetEntity().Edit<FBody2DComponent>();
    Body.AngularVelocity = Turn * TurnRate;                 // degrees per second
    Body.Velocity += Forward * (Thrust * FixedDeltaTime);   // centimeters per second
}
```

Steer in `PrePhysics`, the default group, and read the results in `PostPhysics`. `LinearDamping` and `AngularDamping` slow a body on its own, `bFixedRotation` stops bumps from turning it, and `bBullet` keeps a small, fast body from passing through thin walls.

## Touches

A behavior hears its entity's touches through `FBody2DEvents`. Bind in `OnSetup`:

```cpp
void MDebris::OnSetup()
{
    FBody2DEvents& Events = GetEntity().FindOrAdd<FBody2DEvents>();
    Events.OnTouchBegin.Add(this, &MDebris::OnTouchBegin);   // const FTouch2D&: Other, Point, Normal
    Events.OnTouchEnd.Add(this, &MDebris::OnTouchEnd);       // MEntity Other
}
```

The events fire right after the physics step. A destroyed entity gives no `OnTouchEnd`, a switched-off behavior hears nothing, and a binding goes away on its own with its behavior.

A **sensor** (`bSensor` on the collider) touches nothing; it only notices bodies inside it: a pickup, a trigger zone, a base you fly into. Its touches fire the same events.

To ask instead of listening, use the physics subsystem: `IsTouching(A, B)`, `GetTouching(Entity)`, or `GetContacts()` for the pairs that began to touch in the last step.

## Units and the plane

| Measure | Unit |
| --- | --- |
| places, sizes, radii | centimeters |
| velocity | centimeters per second, on the 2D plane: x right, y up |
| turning | degrees per second, counterclockwise |
| gravity | centimeters per second squared |

Bodies lie on the scene's plane, top-down or side ([Rendering](Rendering.md#cameras)). Gravity is set per scene in the World Settings panel, under **Physics 2D** (`panel.show --panel=Scene.WorldSettings`): zero for a top-down game, about `(0, -980)` for a side view. `GravityScale` on a body changes how strongly it pulls that body. A body under a parent entity simulates in world space, and its local transform is written back relative to the parent.

The same history always gives the same result, so replays and tests repeat exactly.

## Inside the physics

The subsystem `MPhysics2D` keeps a Box2D world and works as the [3D physics](Physics3D.md#sync-from-change-lists) does: each step takes only the entities on its change list.

```
Take     TakeChanges ─▶ only the entities whose Transform, Body 2D or Collider 2D changed
Step     Box2D, 4 sub-steps, its tasks on the job system
Write    every body that is not static ─▶ Edit its transform and velocities, only when different
Events   began and ended touches ─▶ OnTouchBegin, OnTouchEnd
```

Only these differ: a new setting or collider makes the body again, so it wakes and forgets its touches; a new scene plane makes every body again; a switched off entity loses its body and gets a new one when switched on; and the write-back looks at every body that is not static, at rest or not. What this buys, measured, is on [Performance](Performance.md).

Insights counts the entities taken as `Physics2D.Taken` (0 for a world at rest) and times the step's parts as `Physics2D.Take`, `Physics2D.Step` and `Physics2D.Write`.

## Seeing it

Run `show colliders` in the console, or pick from the viewport's **Show** menu in the editor. The categories are `colliders`, `bodies`, `triggers`, `contacts` and `velocities`; `show all` turns them all on. Insights counts the bodies that are awake after each step as `Physics2D.AwakeBodies`; a body at rest falls asleep and costs nothing until something wakes it.

## Next

[Guide 7](../Guides/07-MakingThingsCollide.md) gives entities bodies and makes them react to touches.
