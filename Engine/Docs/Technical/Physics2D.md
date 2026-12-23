# 2D Physics

The 2D physics moves the entities of a flat game and finds what they hit. You add two components to an entity: one to make it move, and one to give it a shape. Your code then sets its velocity and reacts when it touches something.

![A box full of crates that fell into it. The walls show their colliders in green](Images/Reference-Physics2D.png)

## Concepts

| Term | Meaning |
| --- | --- |
| Body | The **Body 2D** component. It gives an entity a velocity |
| Collider | The **Collider 2D** component. It gives an entity a shape that touches other shapes |
| Sensor | A collider that stops nothing. It only finds the bodies that are inside it |
| Touch event | A call to your code when two colliders start or stop their contact |

An entity with only a collider is an object that does not move, such as a wall. An entity with only a body moves, but goes through everything.

## Make a ball that falls and bounces

### 1. Make the scene a side view

A new scene is a view from above, with no gravity. For a side view, change two settings:

1. In the editor, click an empty place in the viewport. **Details** then shows the **World Settings**.
2. Set **Plane** to `Side`.
3. Under **Physics 2D**, set **Gravity** to `(0, -980)`.

### 2. Add the ground and the ball

1. Make an entity for the ground and add a **Collider 2D** component.
2. Set **Shape** to `Box` and **Size** to `(2000, 100)`.
3. Make an entity for the ball, above the ground.
4. Add a **Body 2D** component and a **Collider 2D** component.
5. In the collider of the ball, set **Restitution** to `0.8`.

Click **Play**. The ball falls and bounces. Restitution is the part of the speed that remains after a bounce.

You can make the same entities in code:

```cpp
#include "Physics2D/Components/Physics2DComponents.h"

const MEntity Ball = World.CreateEntity("Ball");
Ball.AddComponent<FTransformComponent>();
Ball.AddComponent<FBody2DComponent>();
Ball.AddComponent<FCollider2DComponent>().Restitution = 0.8f;
```

## Common tasks

### Move a body

Set its velocity, in centimeters per second. X is right and Y is up.

```cpp
FBody2DComponent& Body = GetEntity().EditComponent<FBody2DComponent>();
Body.Velocity = FVector2(600.0f, 0.0f);
```

To push a body, such as with an engine, add to the velocity in each fixed step:

```cpp
void MShip::OnFixedUpdate(float FixedDeltaTime)
{
    GetEntity().EditComponent<FBody2DComponent>().Velocity += Direction * Acceleration * FixedDeltaTime;
}
```

To put a body in a different place immediately, change the location in its transform and set `bTeleport`. Without `bTeleport`, the picture shows the body as it slides to the new place.

### Know when two things touch

Bind a function of your behavior to the touch event. Do this in `OnSetup`:

```cpp
void MShip::OnSetup()
{
    GetEntity().FindOrAddComponent<FBody2DEvents>().OnTouchBegin.Add(this, &MShip::OnTouchBegin);
}

void MShip::OnTouchBegin(const FTouch2D& Touch)
{
    FLog::Info(LogShip, "Hit {}.", Touch.Other.GetName());
}
```

`Touch` contains the other entity, the point of contact, and the direction to the other entity. `OnTouchEnd` runs when the contact stops. Its function takes one `MEntity`, the other entity.

### Make a trigger

A trigger is an area that reacts when something goes into it, such as a coin or a finish line.

1. Add a **Collider 2D** to the entity and set **Sensor** to on.
2. Bind a function to `OnTouchBegin`, as above.

```cpp
void MCoin::OnTouchBegin(const FTouch2D& Touch)
{
    GetEntity().Destroy();
}
```

### Find what is in contact now

```cpp
#include "Physics2D/MPhysics2D.h"

const MPhysics2D* const Physics = GetWorld().FindSubsystem<MPhysics2D>();
if (Physics != nullptr)
{
    for (const MEntity Other : Physics->GetTouching(GetEntity()))
    {
        // ...
    }
}
```

`IsTouching(A, B)` answers for two entities. `GetContacts` returns each pair that started contact in the last step.

`FindSubsystem` returns null until the world has its first body or collider.

### Make a moving platform

Set the **Type** of the body to `Kinematic` and set a velocity. A kinematic body pushes dynamic bodies, and nothing pushes it back.

### Stop a bullet from going through a wall

Set **Bullet** to on in the body of the small, fast object. This costs more time, so use it only where necessary.

## Reference

### Body 2D

| Property | Default | Meaning |
| --- | --- | --- |
| `Type` | `Dynamic` | `Static` does not move. `Kinematic` moves and is not pushed. `Dynamic` moves, falls and bounces |
| `Velocity` | `(0, 0)` | Speed, in centimeters per second |
| `AngularVelocity` | `0` | Turn speed, in degrees per second, counterclockwise |
| `LinearDamping` | `0` | How quickly the body slows down. `0` keeps its speed |
| `AngularDamping` | `0` | How quickly the turn slows down |
| `GravityScale` | `1` | The part of the scene gravity that applies |
| `bFixedRotation` | off | Contacts do not turn the body |
| `bBullet` | off | The body does not go through thin walls at high speed |

### Collider 2D

| Property | Default | Meaning |
| --- | --- | --- |
| `Shape` | `Circle` | `Circle` or `Box` |
| `Radius` | `50` | The radius of a circle, in centimeters |
| `Size` | `(100, 100)` | The size of a box, in centimeters. X is along the direction that the entity faces |
| `Offset` | `(0, 0)` | The center of the shape, measured from the entity |
| `Density` | `1` | How heavy the shape is for its size |
| `Friction` | `0.6` | The grip. `0` is ice |
| `Restitution` | `0` | The bounce, from `0` to `1`. The larger value of the two shapes applies |
| `bSensor` | off | The collider only finds bodies and stops nothing |

### Scene settings

| Property | Default | Meaning |
| --- | --- | --- |
| **Gravity** in **Physics 2D** | `(0, 0)` | The pull on each dynamic body, in centimeters per second squared |

## How it works

The physics uses the Box2D library. It runs one time in each fixed step:

1. It reads each transform, body and collider that your code changed.
2. It moves all bodies and finds their contacts.
3. It writes the new transforms and velocities into the entities.
4. It runs the touch events.

A behavior normally runs before the physics. To read positions after the physics, call `SetTickGroup(ETickGroup::PostPhysics)` in the constructor of your behavior.

## Debug

In the editor, open **Show** in the viewport and turn on **Static Colliders**, **Moving Bodies** or **Triggers**. In a game, open the command bar and type `show colliders`, `show bodies` or `show triggers`. `show contacts` and `show velocities` also help.

The **Physics** panel lists each body with its type, shape and speed, and if it is awake. Its **Contacts** tab lists what touches now. Open it with **Window > Debug > Physics**.

## Limits

- The scale of an entity does not change its collider. Set the size in the collider.
- An entity has one collider.
- There are no ray casts in 2D. Use a sensor to find what is near.

## Source

| Type | Responsibility |
| --- | --- |
| `MPhysics2D` | Runs the physics of a world and holds its contacts |
| `FBody2DComponent`, `FCollider2DComponent` | The settings of one entity |
| `FBody2DEvents` | The touch events of one entity |
| `FPhysics2DDebug` | Draws the colliders |

The module is in `Engine/Source/Engine/Physics2D`.
