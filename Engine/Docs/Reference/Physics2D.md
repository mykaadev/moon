# 2D Physics

The 2D physics moves bodies and finds where they touch. A body is an entity with a **Body 2D**, a **Collider 2D**, or both. Each fixed step, the physics moves the bodies, makes them bounce off each other, and tells gameplay what touched. [Guide 17](../Guides/17-MakingThingsCollide.md) walks through it in the editor and in code, and the [design page](../Design/Physics2D.md) explains the decisions.

The components are plain data in the World module, so every tool reads and saves them like any other component. The simulation is the Physics2D module, built on [Box2D](https://box2d.org), which no public header shows.

## Bodies and colliders

| Component | Holds |
| --- | --- |
| `FBody2DComponent` (**Body 2D**) | how the body moves: `Type`, `Velocity` (cm/s), `AngularVelocity` (degrees per second, counterclockwise), `LinearDamping`, `AngularDamping`, `GravityScale`, `bFixedRotation`, `bBullet` |
| `FCollider2DComponent` (**Collider 2D**) | the shape it touches with: `Shape` (`Circle` of `Radius`, or `Box` of `Size`), `Offset`, `Density`, `Friction`, `Restitution`, `bSensor` |

The three kinds of body:

| Type | Moves | Touches |
| --- | --- | --- |
| `Static` | never, unless gameplay moves its transform | dynamic bodies bounce off it. An entity with a Collider 2D and no Body 2D is a static body |
| `Kinematic` | at its velocity, exactly | it pushes dynamic bodies; nothing pushes it back, and it passes through static and kinematic bodies |
| `Dynamic` | at its velocity, pulled by gravity | everything that is not a sensor: it bounces off static and kinematic bodies and pushes other dynamic ones |

A **sensor** (`bSensor`) touches nothing. It only notices the bodies that go into it, such as a pickup, a trigger zone, or debris that hurts the ship. **Restitution** is how much speed a bounce keeps, from 0 (stops dead) to 1 (keeps it all); of two shapes, the bouncier one wins. Bounces slower than 1 m/s do not bounce, so resting bodies stay at rest.

## One step

The physics is a [world subsystem](World.md#subsystems), `MPhysics2D`, in the [`Physics` tick group](World.md#behaviours-and-tick-groups), between `PrePhysics` and `PostPhysics`. The application adds it to every game world. It only works in fixed steps, so the same inputs always give the same results. Each fixed step:

1. **It takes what gameplay changed** since the last step. A changed transform moves the body there at once. A changed velocity steers it. A changed Body 2D setting or collider makes the body again. A body whose entity is gone, switched off, or lost both components, goes away.
2. **It steps**, in 4 substeps. Box2D splits the step over the application's [job system](CoreUtilities.md#jobs-mjobsystem); the results are the same, to the bit, with any number of workers, which a test checks.
3. **It writes back** where each kinematic and dynamic body ended up, into its transform's `Local`, and how fast it goes, into its Body 2D's `Velocity` and `AngularVelocity`.
4. **It reads the contacts**: the pairs that began to touch, and the bodies that went into sensors.

So gameplay steers a body by setting its velocity in a `PrePhysics` behaviour on its entity, and reacts to what happened in a `PostPhysics` one. To move a body somewhere at once, set its transform, and set the transform's `bTeleport` so the sprite does not slide there.

### Why fixed steps

| Gives | Because |
| --- | --- |
| **The same result every time** | every step lasts exactly the same time, whatever the frame rate, so the same inputs give the same motion to the bit, on any machine and with any number of worker threads. Moon Miner's recorded runs check this |
| **Stable stacks and bounces** | the solver never sees a long, uneven frame that would push bodies through each other |
| **Smooth pictures anyway** | sprites are drawn between the last two steps, blended by how far the frame is into the next one |

| Costs | So |
| --- | --- |
| **Changes wait for the next step** | a velocity or a place set in `OnUpdate` takes effect at the next fixed step; steer bodies in `OnFixedUpdate` |
| **The truth is the step's** | between steps, a body's transform holds where the last step left it, not where its sprite is drawn |
| **Bodies have no parents** | the physics writes a body's local transform as its place in the world, so a body under a moving parent lands in the wrong place |

## Units and the plane

- Lengths are **centimeters** and speeds **centimeters per second**, as everywhere in the engine; the physics converts to meters inside. It works best for shapes from about 10 cm to 10 m across.
- Bodies lie on the scene's **2D plane**, which is top-down for now: a body's place is its transform's location on that plane (`FTopDownPlane`), and its angle is the way the entity faces. Velocities are on the plane too: x to the screen's right, y up.
- A shape turns with its entity. A box's `Size` is like a sprite's: X along the entity's facing, Y across it. An entity that is not turned faces up on a top-down scene. So a box 1000 by 100 that is not turned is a wall that runs up the screen. `Offset` is X along the facing, Y to the left.
- **Gravity** is in the scene's [World Settings](Scenes.md#world-settings), under Physics, in cm/s² on the plane. It is zero by default, as a top-down game wants. `GravityScale` on a Body 2D changes how much of it one body feels.
- Put a body on an entity **without a parent**: the physics writes its local transform as its place in the world.

## Contacts and sensors

```cpp
// A behaviour on the ship, after the physics: what the ship hit in the last step
class MShipHits final : public MBehaviour
{
public:
    MShipHits() { SetTickGroup(ETickGroup::PostPhysics); }

    void OnFixedUpdate(float) override
    {
        const MPhysics2D* const Physics = GetWorld().GetSubsystem<MPhysics2D>();
        for (const FContact2D& Contact : Physics->GetContacts())
        {
            const MEntity Other = Contact.A == GetEntity() ? Contact.B : (Contact.B == GetEntity() ? Contact.A : MEntity());
            if (Other.IsValid() && Other.Has<FMineComponent>()) { ... }
        }
    }
};
```

A subsystem that handles very many bodies at once, such as thousands of bullets, reads the same lists in one loop.

| Call | Gives |
| --- | --- |
| `Physics.GetContacts()` | the pairs that began to touch in the last step: two bodies, or a sensor (`A`) and the body that went into it (`B`). Each pair is reported once, when it begins, with `Point`, where they touch on the 2D plane (for a sensor, where the body is), and `Normal`, the direction from A to B |
| `Physics.IsTouching(A, B)` | true while A and B touch, or while one is a sensor that the other is inside |
| `Physics.GetTouching(Entity)` | every entity that touches Entity now, or is inside it when it is a sensor |
| `Physics.GetBodyCount()` | how many bodies there are |

Use `GetContacts` for things that happen once, such as a hit sound. Use `IsTouching` for things that last, such as a zone that heals while the player stands in it. It also works when a rule waits, as a hit that a cooldown holds back.

## In code

`MPhysics2D` is in `Physics2D/MPhysics2D.h`, in the Physics2D module, which depends on Core and World. The engine's application adds one to the game world, and to every play world in the editor. A test makes its own:

```cpp
TUniquePtr<MWorld> World = MWorld::Create();
MPhysics2D& Physics = World->AddSubsystem<MPhysics2D>(ETickGroup::Physics);
const MEntity Ball = World->CreateEntity("Ball");
Ball.Add<FTransformComponent>();
Ball.Add<FBody2DComponent>({.Velocity = {600.0f, 0.0f}});
Ball.Add<FCollider2DComponent>({.Radius = 25.0f, .Restitution = 0.5f});
World->FixedUpdate(1.0f / 60.0f);
```

The editor's edit world has no physics, so bodies stay where they are put until Play.

## What comes next

The side-view plane, ray and shape queries, joints and collision layers. To see the bodies, switch on their [debug drawing](DebugDraw.md): `show colliders`, `show bodies`, `show triggers`, `show contacts`, `show velocities`. 3D physics comes with 3D, on Box3D.
