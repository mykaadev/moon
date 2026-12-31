# 2D Physics

The 2D physics moves the entities of a flat game and finds what they hit. You add two components to an entity: one to make it move, and one to give it a shape. Your code then sets its velocity and reacts when it touches something.

![A box full of crates that fell into it. The walls show their colliders in green](Images/Reference-Physics2D.png)

## Concepts

| Term | Meaning |
| --- | --- |
| Body | The **Body 2D** component. It gives an entity a velocity |
| Collider | The **Collider 2D** component. It gives an entity a shape that touches other shapes |
| Joint | The **Joint 2D** component. It holds the body of an entity on another body, or on the world |
| Sensor | A collider that stops nothing. It only finds the bodies that are inside it |
| Touch event | A call to your code when two colliders start or stop their contact |

An entity with only a collider is an object that does not move, such as a wall. An entity with only a body moves, but goes through everything.

## Make a ball that falls and bounces

### 1. Make the scene a side view

A new scene is a view from above, where nothing falls. Make it a side view, and things fall down the screen:

1. In the editor, click an empty place in the viewport. **Details** then shows the **World Settings**.
2. Set **Plane** to `Side`.

### 2. Add the ground and the ball

1. Make an entity for the ground and add a **Collider 2D** component.
2. Set **Shape** to `Box` and **Size** to `(2000, 100)`.
3. Make an entity for the ball, above the ground.
4. Add a **Body 2D** component and a **Collider 2D** component.
5. In the collider of the ball, set **Restitution** to `0.8`.

Click **Play**. The ball falls and bounces. Restitution is the part of the speed that remains after a bounce.

You can make the same entities in code:

```cpp
#include "Physics2D/Components/CBody2DComponent.h"
#include "Physics2D/Components/CCollider2DComponent.h"
#include "World/Components/CTransformComponent.h"

const FEntity Ball = World.CreateEntity("Ball");
Ball.AddComponent<CTransformComponent>();
Ball.AddComponent<CBody2DComponent>();
Ball.AddComponent<CCollider2DComponent>().Restitution = 0.8f;
```

## Common tasks

### Move a body

Set its velocity, in centimeters per second. X is right and Y is up.

```cpp
CBody2DComponent& Body = GetEntity().EditComponent<CBody2DComponent>();
Body.Velocity = FVector2(600.0f, 0.0f);
```

To push a body, such as with an engine, add to the velocity in each fixed step:

```cpp
void BShipBehavior::OnFixedUpdate(float FixedDeltaTime)
{
    GetEntity().EditComponent<CBody2DComponent>().Velocity += Direction * Acceleration * FixedDeltaTime;
}
```

To put a body in a different place immediately, change the location in its transform and set `bTeleport`. Without `bTeleport`, the picture shows the body as it slides to the new place.

### Know when two things touch

Bind a function of your behavior to the touch event. Do this in `OnSetup`:

```cpp
void BShipBehavior::OnSetup()
{
    GetEntity().FindOrAddComponent<FBody2DEvents>().OnTouchBegin.Add(this, &BShipBehavior::OnTouchBegin);
}

void BShipBehavior::OnTouchBegin(const FTouch2D& Touch)
{
    LLogLibrary::Info(LogShip, "Hit {}.", Touch.Other.GetName());
}
```

`Touch` contains the other entity, the point of contact, and the direction to the other entity. `OnTouchEnd` runs when the contact stops. Its function takes one `FEntity`, the other entity.

### Make a trigger

A trigger is an area that reacts when something goes into it, such as a coin or a finish line.

1. Add a **Collider 2D** to the entity and set **Sensor** to on.
2. Bind a function to `OnTouchBegin`, as above.

```cpp
void BCoinBehavior::OnTouchBegin(const FTouch2D& Touch)
{
    GetEntity().Destroy();
}
```

### Find what is in contact now

```cpp
#include "Physics2D/Subsystems/SPhysics2DSubsystem.h"

const SPhysics2DSubsystem* const Physics = GetWorld().FindSubsystem<SPhysics2DSubsystem>();
if (Physics != nullptr)
{
    for (const FEntity Other : Physics->GetTouching(GetEntity()))
    {
        // ...
    }
}
```

`IsTouching(A, B)` answers for two entities. `GetContacts` returns each pair that started contact in the last step.

`FindSubsystem` returns null until the world has its first body or collider.

### Find what a line meets

`CastRay` returns the first collider between two points of the plane. Use it for shots, for a line of sight, or to find the ground.

```cpp
if (const TOptional<FHit2D> Hit = Physics->CastRay(Gun, Target); Hit.IsSet())
{
    // Hit->Entity, Hit->Point, Hit->Normal and Hit->Distance
}
```

It leaves out sensors, and a collider that the line starts in.

### Make a moving platform

Set the **Type** of the body to `Kinematic` and set a velocity. A kinematic body pushes dynamic bodies, and nothing pushes it back.

### Make a door, a swing or a chain

1. Put the origin of the entity where it turns, and move its shape aside with the **Offset** of its collider.
2. Give it a **Body 2D**, a **Collider 2D** and a **Joint 2D**.
3. To stop it at an angle, set **Limited** in the joint to on, and set the two angles.

The joint attaches the entity to its parent. If the parent has no body, the joint attaches it to the world. To attach it to a different entity, set **Other**. For a chain, set **Other** of each link to the link before it. If your code makes the links, give each one an id first with `SetId(FEntityId::New())`, because **Other** finds an entity by its id.

To turn it with a motor, set `MotorSpeed` and `MaxMotorTorque`, in the **Details** panel or from code.

### Move a character

For a person or an animal that walks, runs and jumps, add a [Character](Gameplay.md#character). It needs no code. To make a different type of movement, [use `MoveCharacter`](Physics3D.md#move-a-character) yourself. It is the same in 2D and in 3D.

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
| `Shape` | `Circle` | `Circle`, `Box`, `Capsule` or `Polygon` |
| `Radius` | `50` | The radius of a circle, or of the round ends of a capsule, in centimeters |
| `Height` | `180` | The height of a capsule from end to end, in centimeters |
| `Size` | `(100, 100)` | The size of a box, in centimeters. X is along the direction that the entity faces |
| `Points` | empty | The corners of a polygon, one after the other around it, measured from the entity. It needs at least three |
| `Offset` | `(0, 0)` | The center of the shape, measured from the entity. A polygon has none, because its points say where it is |
| `Density` | `1` | How heavy the shape is for its size |
| `Friction` | `0.6` | The grip. `0` is ice |
| `Restitution` | `0` | The bounce, from `0` to `1`. The larger value of the two shapes applies |
| `bSensor` | off | The collider only finds bodies and stops nothing |
| `bOneWay` | off | The collider stops only what comes from above in the picture |

### Joint 2D

| Property | Default | Meaning |
| --- | --- | --- |
| `Type` | `Hinge` | `Hinge` turns about the origin of the entity. `Fixed` holds the two bodies together |
| `Other` | empty | The entity to attach to. Empty uses the parent, or the world |
| `bLimited` | off | The hinge turns only between the two angles |
| `LowerAngle`, `UpperAngle` | `-45`, `45` | The limits, in degrees, counterclockwise from how it was placed |
| `MotorSpeed` | `0` | Degrees per second, counterclockwise |
| `MaxMotorTorque` | `0` | The strength of the motor, in newton meters. `0` lets the hinge turn freely |
| `bCollideConnected` | off | The two bodies can touch each other |

### Polygons

A polygon can bend inward, but its sides must not cross. In the viewport, drag its corners. Refer to the [picture guide](../Toolkit/Outlines.md).

A polygon with up to eight corners that does not bend inward is one shape for the physics. All others are many triangles, so use fewer corners for a shape that you place many times.

### One-way platforms

Turn on **One Way** for a platform that a character jumps up through and stands on. It lets everything through from below and from the sides. A one-way slope stops what stands on it up to 60 degrees.

The scene `Physics2D/Platforms` of the project Sandbox has two one-way ledges, a hill that is a polygon, and a chain with a weight.

### Ground made of tiles

A [tile layer](Tiles.md) is solid without a collider on its entity. Its tiles are joined, so a long floor is a few lines, and nothing trips where two tiles meet. The scene `Physics2D/TileLevel` of the project Sandbox shows it.

### Scene settings

| Property | Default | Meaning |
| --- | --- | --- |
| **Plane** in the **World Settings** | `TopDown` | Where the 2D world lies: on the ground, or upright with `Side` |
| **Gravity** in the **World Settings** | `(0, 0, -980)` | The pull on each dynamic body along the plane, in centimeters per second squared. With `Side`, Y is to the right and Z is up. With `TopDown`, Y is to the right and X is up, so only a pull along X or Y moves a body |

## How it works

The physics uses the Box2D library. It runs one time in each fixed step:

1. It reads each transform, body and collider that your code changed.
2. It moves all bodies and finds their contacts.
3. It writes the new transforms and velocities into the entities.
4. It runs the touch events.

A behavior normally runs before the physics. To read positions after the physics, call `SetTickGroup(ETickGroup::PostPhysics)` in the constructor of your behavior.

## Debug

In the editor, open **Show > Physics** in the viewport and turn on **Static Colliders**, **Moving Bodies** or **Triggers**. In a game, open the command bar and type `show colliders`, `show bodies` or `show triggers`. `show contacts` and `show velocities` also help.

The **Physics** panel lists each body with its type, shape and speed, and if it is awake. Its **Contacts** tab lists what touches now. Open it with **Window > Debug > Physics**.

## Limits

- The scale of an entity does not change its collider. Set the size in the collider.
- An entity has one collider.

## Source

| Type | Responsibility |
| --- | --- |
| `SPhysics2DSubsystem` | Runs the physics of a world and holds its contacts |
| `CBody2DComponent`, `CCollider2DComponent` | The settings of one entity |
| `CJoint2DComponent` | Attaches one body to another |
| `FBody2DEvents` | The touch events of one entity |
| `LPhysics2DDebugLibrary` | Draws the colliders and the joints |

The module is in `Engine/Source/Features/Physics2D`.
