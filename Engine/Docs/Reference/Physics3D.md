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

`Offset` moves a shape off the entity's center; a `Mesh` sits where its art is. Every shape follows the entity's scale: a box, a height field and a mesh's hulls and triangles on each axis, a ball at the smallest axis, a capsule's radius at the smaller of X and Y and its height at Z; a ball or capsule scaled unevenly stays round and warns once. `Density` (kg/m³, water is 1000), `Friction` and `Restitution` work as in 2D. A dynamic body about a hundred meters across or more is made lighter, with a warning, so its turning stays in single precision. A height field is always static: its image's top row lies along the back edge (-X), its left column along the right edge (+Y), the way the terrain meshes of the samples are made.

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

The categories are the 2D ones: `show colliders`, `bodies`, `triggers`, `contacts`, `velocities`. The 3D shapes draw as lines in the scene, in the editor too; a collider on a layer other than `Default` draws in that layer's hue. A `Mesh` collider draws what it collides on: the art's pieces, or, dimmer, the triangles or the hull made from the full mesh, at most 2,000 of a mesh's triangles, an even share past that. A generated collider, such as a scattered rock's, has no body in the editor, so it draws only while the game plays; a generated height field, such as a terrain's, is the exception, so the editor's rays meet the ground. The asset viewer draws a mesh's collision from its data alone, with no body: the art's pieces as their own triangles, or its triangles dimmer. A height field draws a grid over its heights, leaving out its holes. With `bodies` on, a joint draws a line to the body it holds on to, and a hinge its axis with a ring around it.

Each step takes only the entities whose transform, body, collider, wheel or joint changed. Insights counts them as `Physics3D.Taken`, 0 for a world at rest, and every shape as `Physics3D.Shapes`; it times the step's parts as `Physics3D.Take`, `Physics3D.Step` and `Physics3D.Write`, and the mesh reads and collision making inside the take as `Physics3D.Cook`. It counts the awake bodies after each step as `Physics3D.AwakeBodies`.

## Inside the physics

The subsystem `MPhysics3D` keeps a Box3D world and, for each entity with a body, a copy of what it last took from the entity or wrote into it. The copy is how it notices a change without asking Box3D:

```
MPhysics3D
├─ Bodies      one FBody per entity: the Box3D body, its wheel and joint, the Body 3D, Collider 3D
│              (scaled), Wheel 3D and Joint 3D it was made with, the world transform it last saw
├─ Collisions  FAssetId ─▶ one mesh's collision: its art's pieces, or one hull, or its triangles
├─ Touching    the pairs of entities that touch, with how many pairs of their shapes do
└─ LayerNames  a layer's name ─▶ its bit
```

Each fixed step, in the `Physics` tick group, after the world brought the transforms gameplay changed up to date:

```
Take        the scene's gravity
            a new mesh copy?  remake the collision of the meshes the loader read again
            TakeChanges ─▶ only the entities whose Transform, Body 3D, Collider 3D, Wheel 3D,
                           Joint 3D, Static Mesh or Body 3D Events changed
            new meshes: read side by side, collision built on the workers      (Physics3D.Cook)
            each entity: compare with its FBody, change only what differs
            wheels and joints, once every body exists
Step        Box3D, 4 sub-steps, its tasks on the job system
Write       the bodies the step moved ─▶ Edit their transform and velocities, only when different
Events      what listeners' shapes and sensors began or stopped touching ─▶ OnTouchBegin, OnTouchEnd
```

The edit world runs only the take, every frame, so colliders are there for the editor's rays and nothing falls. The rest of this section is one technique each.

### A fixed step

The application keeps the time that passed and runs whole steps of `1 / p.FixedStepRate` seconds (60 a second by default), at most `p.MaxStepsPerFrame` (5) a frame; past that it drops whole steps. Drawing blends each moved transform from its place one step before to its place after the last step, by the share of a step left over:

```
steps   ──┬────────────┬────────────┬──
         n-1           n           n+1 (not run yet)
frame                        ▲ 40% of a step left over: drawn 40% of the way from n-1 to n
```

| Gives | Costs |
| --- | --- |
| the same history gives the same result, at any frame rate, with or without workers | a slow frame runs several steps; past 5, the game slows down instead |

Insights counts the steps of each frame as `Application.FixedSteps`, under the `FixedUpdate` zone.

### Sync from change lists

The physics never walks every entity. On its first take it asks the world for a change list (`WatchChanges`) of the components it copies; each take after that gets only the entities written through `Edit` since, and compares each with its `FBody`:

```
20,000 static boxes, 300 balls falling        take: the 300 balls (their own write-back listed them)
the same, at rest                             take: nothing, Physics3D.Taken = 0
```

| Gives | Costs |
| --- | --- |
| the take costs what changed: 3.3 ms to 0.034 ms a step for the scene above while falling, under 0.001 ms at rest | a moving body comes back on the list every step from its own write-back, and its compare finds nothing to do |

`show moved` colors the meshes whose transform moved in red. Insights counts the entities taken as `Physics3D.Taken` and times `Physics3D.Take`, `Physics3D.Step` and `Physics3D.Write`.

### Bodies changed in place

A known entity's body is changed, not made again. Each setting is compared with the copy and set with its own Box3D setter: a damping, gravity scale, bullet flag, velocity, rotation lock, type, density, friction, restitution or layer. Only a new shape, size, sensor flag or scale, or a `Mesh` collider's new mesh or move to or from static, destroys the body's shapes and makes new ones, on the same body.

| Gives | Costs |
| --- | --- |
| a body keeps sleeping, touching, its joints and its id: a resting ball given a new damping sleeps on | Box3D sets fast turning only when it makes a body, so a wheel added or removed, and a height field's new size, still make the whole body again |

No view of its own: `Physics3D.AwakeBodies` stays flat when a resting body's setting changes, and the change shows in `Physics3D.Taken` like any other.

### Kinematic bodies moved to a target

When gameplay moves a kinematic body, the take does not set it there. It gives Box3D the place as a target (`b3Body_SetTargetTransform`), which sets the velocity that reaches it in one step; after the step, the body gets its own velocities back:

```
step n:   lift at 100 cm, sent to 102 cm ─▶ velocity 2 cm a step ─▶ lift at 102, crate carried along
          then Velocity back to what gameplay gave it (0)
```

| Gives | Costs |
| --- | --- |
| riders are carried and pushes are correct: a crate on a lift moved 2 cm a step rides along | a jump that should carry nothing needs `bTeleport`; every move wakes the body, since Box3D drops a move too slow to wake it, so a slowly moving platform never sleeps |

No view of its own: `show bodies` draws the lift and what rides on it, moving together.

### Switched-off bodies disabled

A switched off entity's body leaves the Box3D world (`b3Body_Disable`) and forgets its touches; switched on, it comes back as it was, with its shapes, mass and joints.

| Gives | Costs |
| --- | --- |
| pooled entities are not made again | the body's memory stays while it is off; disabling is not cheap in Box3D either, so a pool that toggles every frame moves its bodies out of reach instead |

Switched off bodies do not draw under `show colliders`.

### Write-back without sorting

Box3D lists the bodies that moved in the step. The write-back marks every dynamic one (and every kinematic one driven by its own velocities) first, then computes each one's new place in any order: a child's place is made relative to its parent's new place, which is read from the parent's body when the parent moved too, or from its transform when not:

```
Rover (moved)          its body's place
└─ Arm (plain)         Rover's new place × the arm's local
   └─ Wheel (moved)    its body's place, made local to the arm's new place
```

A transform or velocity is written through `Edit` only when it differs, so a body at rest puts nothing on any change list.

| Gives | Costs |
| --- | --- |
| no depth walk per body and no sort of the moved bodies; with 20,000 bodies at rest the write costs under 0.001 ms | each moved body walks up to its root to find its parent's new place, every step |

The `Physics3D.Write` zone times it.

### Contact events only for listeners

Box3D reports touches only for shapes made with contact events on, and the physics turns them on only for the shapes of a body with `FBody3DEvents`. It counts the touching pairs of shapes for each pair of entities, so a body of three shapes begins touching once and ends when its last shape lets go:

```
Rover (listens) lands on Ground (plain)     Ground ⇄ Rover: 2 shape pairs ─▶ OnTouchBegin once
crate on crate, nobody listens              Box3D reports nothing, nothing is tracked
```

| Gives | Costs |
| --- | --- |
| the touches nobody hears are neither reported nor tracked, and each tracked touch is found by a walk over the touching pairs, so the saving grows with resting bodies | `IsTouching`, `GetTouching`, `GetContacts` and the contacts view see only touches with a listener; a body that starts listening has its shapes made again, so it hears what it rests on |

`show contacts` marks each touch that began for half a second.

### Collision made per mesh, on workers

A `Mesh` collider's shapes come from one `FAssetCollision` per mesh, shared by every body that uses it. Before it takes any entity, the take gathers the meshes not built yet, asks the asset loader for all of them at once, waits for them, and builds them with one job each:

```
take lists 20,000 rocks of Rock.glb, a habitat, a hangar
  RequestMeshData × 3 ──▶ read side by side on the loader's workers
  wait for each
  ParallelFor: Rock ─ pieces │ Habitat ─ triangles │ Hangar ─ triangles      (Physics3D.Cook)
  20,000 rocks: MakeMeshShapes from the one Rock collision
```

What a mesh builds depends on who asks: its art's `COL_` pieces ([node names](Assets.md#meshes)) always; without pieces, its triangles for a static body and one hull for any other body or a sensor. A ball or capsule piece is fitted to the box around its points, along its longest side; when a point strays more than a tenth of the radius from it, the piece is its hull instead. A flat piece is left out with a warning.

| Gives | Costs |
| --- | --- |
| no mesh after mesh on the game thread, and 20,000 rocks of one mesh build it once: the habitat's triangles (9.7–14 ms), the hangar's (3.6 ms) and a mast's (2.0 ms) side by side | built again on every run; a collider spawned later makes its step wait for its own mesh; height fields are still read on the game thread |

`show colliders` draws what was built: the art's pieces in full, triangles (at most 2,000 a mesh) or a hull dimmer. Insights times the reads and builds as `Physics3D.Cook` (absent once every mesh is built) and counts the shapes as `Physics3D.Shapes`.

### New mesh copies noticed by a count

A reloaded mesh comes back as a new copy from the loader ([One CPU copy of each mesh](Assets.md#one-cpu-copy-of-each-mesh)). Each take compares one number, the loader's `GetMeshReadCount()`, with the one it saw last; only when it moved does it look up each mesh it built, rebuild those whose copy is new, and remake the shapes of their bodies.

| Gives | Costs |
| --- | --- |
| one compare a take instead of one loader lookup per mesh ever collided | while meshes stream in, every take after a read still looks at all of them |

A rebuild shows as a `Physics3D.Cook` zone at the start of a take.

### Mass once per body

Every shape is made with `updateBodyMass` off; after the last one, the body's mass and rotational inertia are summed once. Before that, a dynamic body's inertia is summed again in double precision: if its determinant passes 10³⁶ (kg·m²)³, past what single precision holds safely, the density of its shapes is lowered by the cube root of the excess, since inertia grows with density, and a warning says by how much.

| Gives | Costs |
| --- | --- |
| a body of N pieces sums its mass once, not N times; a huge dynamic body is made lighter instead of stopping the game | the check sums the inertia a second time for each dynamic body made or changed |

No view; the warning names the body.

### Triangle collision for static meshes

A static `Mesh` collider whose art gives no pieces collides on the mesh's own triangles. They are copied once, in meters, with only the corners the full mesh uses (level 0, parts left out); corners split for their normals or texture are welded within 1 mm, so neighboring triangles share edges and a body slides over the seams.

| Gives | Costs |
| --- | --- |
| the exact shape: no air between a mast's legs, a hollow hangar a rover drives into. Outpost's fixed steps stay 0.11–0.13 ms a frame, against 0.13–0.18 ms with every static mesh on hulls | slower to build than a hull (the habitat: 9.7–14 ms against 1.3–1.8 ms), more per contact, static bodies only, and a second copy of the mesh |

`show colliders` draws the triangles dimmer, at most 2,000 a mesh, an even share past that.

### Simplified convex hulls

A hull (a moving body's whole mesh, or a `COL_Hull_` or `COL_Box_` piece) keeps at most 40 corners. A hull of many small faces can still have more edges than Box3D takes; it is then tried again with 20, then 10 corners:

```
4,000 points ─▶ hull of 40 corners ─ too many edges? ─▶ 20 ─▶ 10 ─▶ none: the piece is left out
```

| Gives | Costs |
| --- | --- |
| fast, reliable collision for rocks and props | a hull of a detailed mesh is rounder than the mesh |

`show colliders` draws each hull's edges.

### Joints and layers

Wheels and joints are taken after every body of the take exists, so a joint finds the body it holds on to in any order; one whose other entity has no body waits in a list until it has one. A hinge's motor speed and torque are set on the joint as they change; any other change makes the joint again.

A layer is a bit: the first collider that names a layer gives it the next of 64 bits, its shapes carry that bit, and a query's `Layers` mask leaves out the shapes whose bit is not in it. Every shape still collides with every other.

## Checking content

```cpp
const TResult<int32> Checked = FPhysics3DContentCheck::CheckFolder(ContentDirectory, Types, &Jobs);
CHECK(Checked.IsOk());    // else the message lists every problem, one per line
```

A project's test runs it on its content folder. Each mesh becomes a static body with a dynamic copy beside it: both need shapes, the copy a mass, and every number must stay finite (a flat card, which makes no hull, gets no copy); a ball dropped 10 cm above where a ray down the static body's middle meets it must touch it within 20 steps, so a mesh that lets bodies fall through fails. Each height map that a collider of a scene or a prefab names becomes its field, with a ball dropped on its middle that must still lie on it 30 steps later. It returns how many meshes and height maps it checked; Outpost's meshes and terrain take about 0.2 s.

## Next

[Rendering in 3D](Rendering3D.md) draws the meshes that the bodies move.
