# 3D Physics

The 3D physics, which uses the Box3D library, moves the solid objects of your game: crates that fall, doors that turn, vehicles that drive. You give an entity a shape and a body, and the physics moves it. Your code can push a body, react when it touches something, and ask what is along a line.

## Concepts

| Term | Meaning |
| --- | --- |
| Body | The **Body 3D** component. It lets an entity move and fall |
| Collider | The **Collider 3D** component. It gives an entity a shape that touches other shapes |
| Sensor | A collider that stops nothing. It only finds the bodies that are inside it |
| Layer | A name on a collider, such as `Vehicle`, that a search can include or ignore |

An entity with only a collider does not move. Use it for walls and floors.

## Make a crate that falls

1. Make an entity for the floor and add a **Collider 3D** component.
2. Set **Shape** to `Box` and **Size** to `(2000, 2000, 20)`.
3. Make an entity for the crate, above the floor.
4. Add a **Static Mesh** component and set its **Mesh** to a model, such as **Box**, so that you can see the crate.
5. Add a **Body 3D** component.
6. Add a **Collider 3D** component and set **Shape** to `Box`.
7. Click **Play**.

The crate falls onto the floor. The same crate in code:

```cpp
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "World/Components/CTransformComponent.h"

const FEntity Crate = World.CreateEntity("Crate");
Crate.AddComponent<CTransformComponent>().Local.Location = FVector(0.0f, 0.0f, 500.0f);
Crate.AddComponent<CBody3DComponent>();
Crate.AddComponent<CCollider3DComponent>().Shape = ECollider3DShape::Box;
```

## Choose a shape

| Shape | Use it for |
| --- | --- |
| `Sphere` | Balls and wheels |
| `Box` | Crates, walls and floors |
| `Capsule` | Characters |
| `Mesh` | Objects with the shape of their 3D model |
| `HeightField` | Ground from a grayscale image. [Terrain](Terrain.md) makes this for you |

The first three shapes are the fastest.

### Use the shape of a mesh

Set **Shape** to `Mesh`. The collider uses the **Static Mesh** of the entity, or the mesh that you select in the collider. What it collides with depends on the model:

- If the model contains collision objects, the collider uses them.
- If it contains none and the body does not move, the collider uses each triangle of the model. A triangle stops things only from the side that it shows.
- If it contains none and the body moves, the collider uses the convex hull. This is the shape of a sheet pulled tight around the model, so holes and hollows become solid.

To add collision objects, make simple objects in your 3D program and name them with one of these prefixes. The engine does not draw them.

| Prefix | Shape |
| --- | --- |
| `COL_Box_` | Box |
| `COL_Sphere_` | Sphere |
| `COL_Capsule_` | Capsule |
| `COL_Hull_` | Convex hull |

## Common tasks

### Move a body

To set how fast it moves, change its velocity, in centimeters per second:

```cpp
GetEntity().EditComponent<CBody3DComponent>().Velocity = FVector::Up() * 500.0f;
```

To push it, use `SPhysics3DSubsystem`. A heavy body moves less than a light one:

```cpp
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"

SPhysics3DSubsystem& Physics = *GetWorld().FindSubsystem<SPhysics3DSubsystem>();
Physics.AddImpulse(Crate, Forward * 50000.0f);          // One hit
Physics.AddImpulseAt(Crate, Forward * 50000.0f, Point); // One hit at a point, which also turns it
Physics.AddForce(Balloon, FVector::Up() * 98000.0f);    // A steady push. Call it in each fixed step
```

| Function | Unit | Use it for |
| --- | --- | --- |
| `AddImpulse`, `AddImpulseAt` | Kilograms times centimeters per second | A kick, a shot, an explosion |
| `AddForce`, `AddForceAt` | Kilograms times centimeters per second squared | Wind, a rocket, a magnet |

The push happens in the next physics step. Only a `Dynamic` body moves. To let it float on water, add a [Floating](Water.md#let-things-float) component.

To move a body to a different place immediately, change its transform and set `bTeleport`. Without `bTeleport`, the picture shows the body as it slides to the new place.

```cpp
CTransformComponent& Transform = GetEntity().EditComponent<CTransformComponent>();
Transform.Local.Location = Start;
Transform.bTeleport = true;
```

### Make an elevator or a moving platform

Set the **Type** of the body to `Kinematic`. Then set its velocity, or change its transform in each fixed step. The platform carries and pushes what it meets, and nothing pushes it back.

### Know when two things touch

Add `FBody3DEvents` to the entity in `OnSetup`, and bind your functions:

```cpp
void BDoorBehavior::OnSetup()
{
    FBody3DEvents& Events = GetEntity().FindOrAddComponent<FBody3DEvents>();
    Events.OnTouchBegin.Add(this, &BDoorBehavior::OnTouchBegin);
    Events.OnTouchEnd.Add(this, &BDoorBehavior::OnTouchEnd);
}

void BDoorBehavior::OnTouchBegin(const FTouch3D& Touch)
{
    LLogLibrary::Info(LogDoor, "{} is at the door.", Touch.Other.GetName());
}

void BDoorBehavior::OnTouchEnd(FEntity Other)
{
}
```

For an area that only finds bodies, such as the space before an automatic door, set **Sensor** to on in the collider.

### Find what is along a line

`CastRay` returns the first collider between two points. Use it for shots, for a line of sight, or to find the ground.

```cpp
const SPhysics3DSubsystem* const Physics = GetWorld().FindSubsystem<SPhysics3DSubsystem>();
if (Physics == nullptr)
{
    return;
}
const FVector End = Eye + Forward * 10000.0f;
const TOptional<FHit3D> Hit = Physics->CastRay(Eye, End, GetEntity());
if (Hit.IsSet())
{
    LLogLibrary::Info(LogGun, "Hit {} at {} cm.", Hit->Entity.GetName(), Hit->Distance);
}
```

The third argument is an entity to ignore, usually your own. `FHit3D` contains the entity, the point, the direction that the surface faces, and the distance. `FindSubsystem` returns null until the world has its first body or collider.

| Function | Finds |
| --- | --- |
| `CastRay` | The first collider along a line |
| `CastSphere` | The first collider that a moving ball meets. Use it to keep a camera out of walls |
| `OverlapSphere` | All entities in a ball, such as an explosion |
| `OverlapBox` | All entities in a box |

These functions ignore sensors.

### Move a character

For a person or an animal that walks, runs and jumps, add a [Character](Gameplay.md#character). It needs no code. To make a different type of movement, use `MoveCharacter` yourself.

A character is not a body that falls and rolls: your code decides where it goes. `MoveCharacter` of the solids of the world moves a capsule for one fixed step, in 3D and in 2D. It slides along walls, walks up steps and slopes, and stops at what is too steep. It changes nothing in the world, so you put the result into the transform.

```cpp
#include "World/Solids/Objects/MWorldSolids.h"

FCharacterMove Move;
Move.Character = GetEntity();
Move.Location = Middle;      // The middle of the capsule
Move.Radius = 35.0f;
Move.Height = 180.0f;
Move.Velocity = Velocity;
Move.bOnGround = bOnGround;
const FCharacterMoved Moved = GetWorld().GetSolids().MoveCharacter(Move, FixedDeltaTime);
```

`FCharacterMoved` contains the new location and velocity, the entity that the character stands on, and everything that it touched.

### Ignore some objects in a search

Give their colliders a layer name, such as `Vehicle`. Then remove that layer from the search:

```cpp
const uint64 Layers = SPhysics3DSubsystem::AllLayers & ~Physics->GetLayerMask("Vehicle");
const TOptional<FHit3D> Hit = Physics->CastRay(Eye, End, GetEntity(), Layers);
```

A layer changes only searches. Objects on different layers still collide with each other.

### Change the gravity

Click an empty place in the viewport of the editor. **Details** then shows the **World Settings**. Set **Gravity**. It pulls bodies, characters, cloth and particles. The Moon is `(0, 0, -162)`, and space is `(0, 0, 0)`.

To change the gravity of one body, use its `GravityScale`.

### Let something fly very fast

No body moves faster than **Max Speed** under **Physics 3D** in the **World Settings**: 400 m/s, or `40000`. For a rocket, make it larger. Keep it low in other games, because a limit keeps piles of things calm.

### Make a door with a hinge

1. Put the origin of the door mesh at the hinge.
2. Give the door a **Body 3D**, a **Collider 3D** and a **Joint 3D**.
3. In the joint, set **Limited** to on, and set the two angles.

The joint attaches the door to its parent. If the parent has no body, the joint attaches the door to the world. To attach it to a different entity, set **Other**.

To open the door with a motor, set `MotorSpeed` and `MaxMotorTorque` from code.

### Make a vehicle

A vehicle is one body with wheels as children. The [Playground](../../../Projects/Playground) game has a complete cart.

1. Give the root entity a **Body 3D** and a **Collider 3D**.
2. Add one child entity for each wheel, at the center of the wheel.
3. Give each wheel a **Body 3D**, a `Sphere` collider and a **Wheel 3D**.
4. Set **Steering** to on for the wheels that steer.

Then drive the wheels in `OnFixedUpdate`:

```cpp
CWheel3DComponent& Wheel = WheelEntity.EditComponent<CWheel3DComponent>();
Wheel.MotorSpeed = Throttle * 720.0f;   // degrees per second
Wheel.MaxMotorTorque = 100.0f;          // newton meters
Wheel.SteeringAngle = Steer * 30.0f;    // degrees, positive to the right
```

To brake, set `MotorSpeed` to 0 with a large torque. To let the wheel roll freely, set the torque to 0.

### Make a very large world

Positions become less accurate far from the center of the world. To prevent this, set **Origin Shift Distance** in **World Settings**. When the camera goes farther than this distance, the engine moves the center of the world to the camera.

All locations change at that moment, but nothing appears to move. If your behavior keeps a location, correct it:

```cpp
void BPatrolBehavior::OnOriginShifted(const FVector& Offset)
{
    Target -= Offset;
}
```

## Reference

### Body 3D

| Property | Default | Meaning |
| --- | --- | --- |
| `Type` | `Dynamic` | `Static` does not move. `Kinematic` moves and is not pushed. `Dynamic` moves, falls and bounces |
| `Velocity` | `(0, 0, 0)` | Speed, in centimeters per second |
| `AngularVelocity` | `(0, 0, 0)` | Turn speed about the axes of the world, in degrees per second |
| `LinearDamping` | `0` | How quickly the body slows down. `0` keeps its speed |
| `AngularDamping` | `0` | How quickly the turn slows down |
| `GravityScale` | `1` | The part of the scene gravity that applies |
| `bFixedRotation` | off | Contacts do not turn the body |
| `bBullet` | off | The body does not go through other moving bodies at high speed |

### Collider 3D

| Property | Default | Meaning |
| --- | --- | --- |
| `Shape` | `Sphere` | One of the five shapes |
| `Radius` | `50` | For a sphere or a capsule, in centimeters |
| `Height` | `200` | For a capsule, from end to end |
| `Size` | `(100, 100, 100)` | For a box or a height field |
| `Offset` | `(0, 0, 0)` | The center of the shape, measured from the entity. It has no effect on a mesh shape |
| `Mesh` | empty | For a mesh shape. Empty uses the **Static Mesh** |
| `HeightMap` | empty | For a height field: a 16-bit grayscale image |
| `HeightRange` | `(0, 1000)` | For a height field: the heights of black and white, in centimeters from the entity |
| `Density` | `1000` | Mass, in kilograms for each cubic meter. Water is 1000 |
| `Friction` | `0.6` | The grip. `0` is ice |
| `Restitution` | `0` | The bounce, from `0` to `1`. The larger value of the two shapes applies |
| `Layer` | `Default` | The name that searches use. A world can have 64 layers |
| `bSensor` | off | The collider only finds bodies and stops nothing |

### Wheel 3D

| Property | Default | Meaning |
| --- | --- | --- |
| `MotorSpeed` | `0` | Degrees per second. Positive rolls forward |
| `MaxMotorTorque` | `0` | The strength of the motor, in newton meters |
| `bSteering` | off | The wheel can steer |
| `SteeringAngle` | `0` | Degrees. Positive is to the right |
| `MaxSteeringAngle` | `35` | The limit of the angle, in degrees |
| `SteeringFrequency` | `5` | How quickly the wheel turns to the angle |
| `MaxSteeringTorque` | `500` | The strength of the steering, in newton meters |
| `SuspensionFrequency` | `4` | The stiffness of the spring. `0` is rigid |
| `SuspensionDamping` | `0.7` | `0` keeps the bounce, `1` removes it |
| `SuspensionTravel` | `20` | How far the wheel moves up or down, in centimeters |

### Joint 3D

| Property | Default | Meaning |
| --- | --- | --- |
| `Type` | `Hinge` | `Hinge` turns about one axis. `Fixed` holds the two bodies together |
| `Other` | empty | The entity to attach to. Empty uses the parent, or the world |
| `Axis` | up | The axis of the hinge |
| `bLimited` | off | The hinge turns only between the two angles |
| `LowerAngle`, `UpperAngle` | `-45`, `45` | The limits, in degrees |
| `MotorSpeed` | `0` | Degrees per second |
| `MaxMotorTorque` | `0` | The strength of the motor, in newton meters. `0` lets the hinge turn freely |
| `bCollideConnected` | off | The two bodies can touch each other |

## Debug

In the editor, open **Show > Physics** in the viewport and turn on **Static Colliders**, **Moving Bodies** or **Triggers**. In a game, open the command bar and type `show colliders`, `show bodies` or `show triggers`. `show contacts` and `show velocities` also help.

The **Physics** panel lists each body with its type, shape and speed, and if it is awake. Its **Contacts** tab lists what touches now. Open it with **Window > Debug > Physics**.

## Limits

- Touch events need `FBody3DEvents` on at least one of the two entities. Sensors always report.
- A sensor does not find a height field, a terrain, or a mesh that collides by its triangles.
- A sphere or a capsule stays round. If the scale of the entity is uneven, the shape uses the smallest part of it.
- An entity has one collider. For a body of several shapes, put collision objects in its mesh.
- A very large dynamic body becomes lighter than its density says. The log contains a warning.

## Source

| Type | Responsibility |
| --- | --- |
| `SPhysics3DSubsystem` | Runs the physics of a world, pushes bodies, moves characters and answers searches |
| `CBody3DComponent`, `CCollider3DComponent` | The settings of one entity |
| `CWheel3DComponent`, `CJoint3DComponent` | Attach one body to another |
| `FBody3DEvents` | The touch events of one entity |
| `LPhysics3DDebugLibrary` | Draws the colliders |

The module is in `Engine/Source/Features/Physics3D`.
