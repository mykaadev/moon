# Physics 3D

The 3D physics works like the [2D physics](Physics2D.md), in three dimensions: a **Body 3D** says how an entity moves, a **Collider 3D** gives it a shape, and behaviors hear touches through the same kind of events. Every game world has it; it runs each fixed step, in the `Physics` tick group, with [Box3D](https://github.com/erincatto/box3d), in its own module, `Physics3D`.

## A body

```cpp
Rock.Add<FBody3DComponent>();                                  // Dynamic by default
Rock.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {100.0f, 60.0f, 40.0f}});
```

The body types are the same as in 2D: `Static`, `Kinematic`, `Dynamic`. A Collider 3D without a Body 3D is a static body of its own.

| Shape | Set with |
| --- | --- |
| `Sphere` | `Radius` |
| `Box` | `Size` along forward, right and up |
| `Capsule` | `Radius`, and `Height` from end to end along up |
| `Mesh` | `Mesh`, or the entity's Static Mesh when empty; for an entity that draws a part, that part alone, in its own space: the art's collision pieces (`COL_Box_`, `COL_Sphere_`, `COL_Capsule_`, `COL_Hull_` nodes), one shape each; without pieces, the mesh's triangles on a static body, one hull of up to 40 corners on any other. Follows the entity's scale; made again when the mesh file changes or the Static Mesh names another part. A part the mesh lacks gives no shapes and is logged with its name, once for each asset and part. A step that meets new meshes reads them side by side and makes their collision on the workers, once per mesh, before it goes on |
| `HeightField` | `HeightMap`, a 16-bit grayscale PNG; `Size` X and Y across it; `HeightRange` the heights of black and white. A height map made in code may mark cells as `Holes`, with no ground, as a terrain's hole areas do |

`Offset` moves a shape off the entity's center; a `Mesh` sits where its art is. Every shape follows the entity's scale: a box, a height field and a mesh's hulls and triangles on each axis, a ball at the smallest axis, a capsule's radius at the smaller of X and Y and its height at Z; a ball or capsule scaled unevenly stays round and warns once. `MPhysics3D::GetScaledCollider(Collider, Scale)` gives a collider's numbers as the physics builds them at a scale, for tools that must agree with it. `Density` (kg/m³, water is 1000), `Friction` and `Restitution` work as in 2D. A dynamic body about a hundred meters across or more is made lighter, with a warning, so its turning stays in single precision. A height field is always static: its image's top row lies along the back edge (-X), its left column along the right edge (+Y), the way the terrain meshes of the samples are made.

## Steering

Set `Velocity` (cm/s) and `AngularVelocity` (degrees per second about the world's X, Y and Z) to steer a body; set the entity's transform to move it there. A kinematic body sweeps to its new place over the step, so it carries and pushes what it meets; with `bTeleport` set on the transform, it is set there at once, as every other body is. The physics writes where moving bodies end up, and their velocities, back after its step.

```cpp
Platform.Edit<FTransformComponent>().Local.Location.X += 2.0f;   // a kinematic lift: riders come along
Door.Edit<FTransformComponent>().bTeleport = true;               // set there, carrying nothing
```

Changes are made in place, so a body keeps sleeping, touching and its joints: a new damping, type or friction is set on the body as it is; only a new shape, sensor flag or scale, or (for a `Mesh`) a new mesh or a switch to or from static makes its shapes again. A switched off entity's body leaves the physics world, and comes back as it was when the entity is switched on. `bFixedRotation` stops bumps from turning a body, `bBullet` also stops it at fast moving bodies; every body already stops at static ones, however fast it goes (up to 400 m/s).

## Wheels

A **Wheel 3D** on a dynamic body makes it a wheel of its parent's body: it spins about the parent's right axis, springs along its up axis, and steers about it.

```cpp
void MRoverController::OnFixedUpdate(float FixedDeltaTime)
{
    for (const MEntity Wheel : Wheels)
    {
        FWheel3DComponent& Settings = Wheel.Edit<FWheel3DComponent>();
        Settings.MotorSpeed = Throttle * 360.0f;    // degrees per second, positive rolls forward
        Settings.SteeringAngle = Turn * 30.0f;      // degrees, positive turns right; only with bSteering
    }
}
```

`MaxMotorTorque` (N·m) is how hard the motor pushes; 0 lets the wheel roll freely, and a motor speed of 0 with a torque brakes. All three can change every step: the joint follows without being made again. `SuspensionFrequency`, `SuspensionDamping` and `SuspensionTravel` shape the springs; a frequency of 0 holds the wheel rigidly.

## Joints

A **Joint 3D** joins the entity's body to another where the entity is. Without `Other`, it holds on to the parent's body, or to the world when the parent has none. An `Other` without a body yet is warned about once, and the joint is made when that entity gets one.

```cpp
const MEntity Lid = World.CreateEntity("Lid");                // a child of the chest, at the hinge
Lid.Add<FBody3DComponent>();
Lid.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {80, 50, 5}, .Offset = {0, 25, 0}});
Lid.Add<FJoint3DComponent>({.Type = EJoint3DType::Hinge, .Axis = FVector::Forward(), .bLimited = true, .LowerAngle = -100, .UpperAngle = 0});
```

| Type | Holds |
|---|---|
| `Fixed` | the two bodies as they are |
| `Hinge` | the two at the entity, turning about `Axis` (in the entity's own axes); `bLimited` keeps it between `LowerAngle` and `UpperAngle` (degrees, from where it was placed) |

A hinge's motor turns it at `MotorSpeed` (degrees per second; about an `Axis` of up, positive turns forward toward right) with up to `MaxMotorTorque` (N·m); a speed of 0 with a torque holds it. Both can change every step; any other change makes the joint again. `bCollideConnected` lets the two bodies still touch. When the other body goes, the joint goes with it.

## Touches and queries

Bind to `FBody3DEvents` in `OnSetup`, exactly as `FBody2DEvents`: `OnTouchBegin` gives an `FTouch3D` (`Other`, `Point`, `Normal`), `OnTouchEnd` the other entity. `Point` is the middle of where they touch, so a crate landing flat touches at the middle of its face. A body of several shapes, such as a mesh of three pieces, begins touching once, and ends once its last shape lets go. Sensors (`bSensor`) notice bodies without touching them; they do not notice height fields.

Only a body with `FBody3DEvents` reports what it touches: two plain bodies touch without a word, which keeps scenes of thousands of bodies cheap. `IsTouching`, `GetTouching` and `GetContacts` see the same touches. A body that gains the events later hears what it already rests on. Sensors report every body. A body switched off ends its touches; one whose shapes are made again (a new radius or scale) keeps those its new shapes still touch, without new events.

The subsystem answers questions from any behavior:

```cpp
// Null until the world has its first body or collider, so look it up where it is used, never once in OnSetup
const MPhysics3D* Physics = GetWorld().GetSubsystem<MPhysics3D>();
if (Physics == nullptr)
{
    return;
}
if (const TOptional<FHit3D> Hit = Physics->CastRay(Eye, Eye + Forward * 10000.0f, GetEntity()))
{
    Aim(Hit->Entity, Hit->Point, Hit->Normal, Hit->Distance);
}
```

| Ask | Returns |
| --- | --- |
| `CastRay(From, To, Ignored, Layers)` | the first collider on the line |
| `CastSphere(From, To, Radius, Ignored, Layers)` | the first collider a moving ball meets |
| `OverlapSphere(Center, Radius, Layers)`, `OverlapBox(Center, Size, Rotation, Layers)` | the entities inside |
| `IsTouching(A, B)`, `GetTouching(Entity)`, `GetContacts()` | as in 2D |
| `GetWheelSpinSpeed(Wheel)` | degrees per second |

Queries leave out sensors.

### Layers

A collider's **Layer** is a name, `Default` unless set. Queries meet every layer unless they leave some out:

```cpp
// The chase camera's cast passes through the rover and its wheels
const uint64 Solid = MPhysics3D::AllLayers & ~Physics->GetLayerMask("Vehicle");
Physics->CastSphere(Start, Eye, 35.0f, Target, Solid);
```

Each new name gets the next bit the first time a collider uses it, up to 64; a name no collider uses gives 0, so it leaves nothing out. Every layer still collides with every other.

## Units and large worlds

Everything is in centimeters, seconds and degrees, with +X forward, +Y right and +Z up. Gravity is set per scene in **World Settings → Physics 3D**: `(0, 0, -980)` on Earth, `(0, 0, -162)` on the Moon. Inside, the physics measures in meters, and keeps world positions in double precision, so bodies thousands of kilometers from its origin move as exactly as near it.

The engine's own positions are floats, which grow coarse far from the origin, so a world far from home moves its origin (the **Origin Shift Distance** in the World Settings). The physics follows it: bodies keep their places, speeds and touches; nothing teleports.

The same history always gives the same result, with or without worker threads.

## Seeing it

The categories are the 2D ones: `show colliders`, `bodies`, `triggers`, `contacts`, `velocities`; a contact stays drawn for half a second of game time. The 3D shapes draw as lines in the scene, in the editor too; a collider on a layer other than `Default` draws in that layer's hue. A `Mesh` collider draws the shapes its body has, as the physics made them: the art's pieces, or, dimmer, the triangles or the hull made from the full mesh, at most 2,000 of a mesh's triangles, an even share past that. A generated collider, such as a scattered rock's, has no body in the editor, so it draws only while the game plays; a generated height field, such as a terrain's, is the exception, so the editor's rays meet the ground. The asset viewer draws a mesh's collision from its data alone, with no body: the art's pieces as their own triangles, or its triangles dimmer. A height field draws a grid over its heights, leaving out its holes. With `bodies` on, a joint draws a line to the body it holds on to, and a hinge its axis with a ring around it.

Each step takes only the entities whose transform, body, collider, wheel or joint changed. Insights counts them as `Physics3D.Taken`, 0 for a world at rest, and every shape as `Physics3D.Shapes`; it times the step's parts as `Physics3D.Take`, `Physics3D.Step` and `Physics3D.Write`, and the mesh reads and collision making inside the take as `Physics3D.Cook`. It counts the awake bodies after each step as `Physics3D.AwakeBodies`.

## Checking content

```cpp
const TResult<int32> Checked = FPhysics3DContentCheck::CheckFolder(ContentDirectory, Types, &Jobs);
CHECK(Checked.IsOk());    // else the message lists every problem, one per line
```

A project's test runs it on its content folder; the check lives in Authoring, so the module lists it as `TEST_DEPS Authoring` and the game never links it. Each mesh becomes a static body with a dynamic copy beside it: both need shapes, the copy a mass, and every number must stay finite (a flat card, which makes no hull, gets no copy); a ball dropped 10 cm above where a ray down the static body's middle meets it must touch it within 20 steps, so a mesh that lets bodies fall through fails. Each height map that a collider of a scene or a prefab names becomes its field, with a ball dropped on its middle that must still lie on it 30 steps later. It returns how many meshes and height maps it checked; Outpost's meshes and terrain take about 0.2 s.

## Next

[Rendering in 3D](Rendering3D.md) draws the meshes that the bodies move.
