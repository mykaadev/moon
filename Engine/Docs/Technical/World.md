# World

The world holds all that exists while your game runs: the player, the rocks, the lights and the camera. You build these things from entities and components. You write behaviors to make them act.

## Concepts

| Term | Meaning |
| --- | --- |
| World | Holds the entities and runs your code in each frame |
| Entity | One thing in the world. It has a name, and it does nothing alone |
| Component | A struct of data on an entity, such as a transform, a sprite or a light |
| Behavior | A class with your code, on one entity. An entity can have many behaviors |
| Subsystem | A class with your code that the world has one time only, such as a score keeper |

The engine reads components: an entity with a transform and a sprite shows a picture at a location. Your behaviors change those components, and the result changes on the screen.

Distances are in centimeters and times are in seconds. X is forward, Y is right and Z is up.

## Write a behavior

This behavior lifts its entity, as a balloon.

### 1. Write the class

Make `BBalloonBehavior.h`:

```cpp
#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// Lifts its entity
class BBalloonBehavior final : public BBehavior
{
public: // Functions
    void OnFixedUpdate(float FixedDeltaTime) override;

private: // Variables
    /** How fast it rises, in centimeters per second */
    MPROPERTY(EditAnywhere, Units("cm/s"))
    float Speed = 50.0f;
};
```

Make `BBalloonBehavior.cpp`:

```cpp
#include "BBalloonBehavior.h"

#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

void BBalloonBehavior::OnFixedUpdate(float FixedDeltaTime)
{
    GetEntity().EditComponent<CTransformComponent>().Local.Location.Z += Speed * FixedDeltaTime;
}
```

Code that uses `GetWorld()`, or the components of an entity, includes `World/Objects/MWorld.h`. Code that uses `Application` includes `Application/Objects/MApplication.h`. The [components of every game](#components-of-every-game), such as `CTransformComponent`, have a header each in `World/Components`, such as `World/Components/CTransformComponent.h`. Most examples do not repeat these.

`MPROPERTY` shows `Speed` in the editor and saves it with the scene. [Properties](Reflection.md) tells you more.

### 2. Build

Build the project. There is nothing else to write: the build finds each behavior and component in your module's headers and registers it. The editor then shows it, and scenes save it. A behavior must not be abstract and needs a constructor without arguments.

### 3. Add it to an entity

1. Open the project in the editor.
2. Select an entity.
3. In the **Details** panel, select **Add Component**, then **Balloon**.
4. Select **Play**.

The entity rises. Change **Speed** in the **Details** panel to make it rise faster.

## Common tasks

### Write a component

Use a component for data that more than one behavior reads, or that marks what an entity is. It is a plain struct, with a minimum of one `MPROPERTY`.

```cpp
struct CHealthComponent final
{
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Health = 100.0f;
};
```

The build registers it by itself, because its name ends in `Component`. Keep data that only one behavior uses in that behavior. [Modules](Modules.md#choose-what-to-write) tells you when to write a component, a behavior or a subsystem.

### Read and change components

```cpp
const CHealthComponent& Health = Entity.GetComponent<CHealthComponent>();      // to read
Entity.EditComponent<CHealthComponent>().Health -= 10.0f;                      // to change
if (const CHealthComponent* Found = Entity.FindComponent<CHealthComponent>())  // null when it is missing
{
}
```

In Debug and Development builds, `GetComponent` and `EditComponent` stop the program when the entity does not have the component. [The table of functions](#entity-functions) shows the others.

Always use `EditComponent` to change a component, because it tells the engine that the value changed. Call it again each time. Do not keep the reference that it returns.

### Spawn an entity

Most of the time, you spawn a [prefab](ScenesAndPrefabs.md). You can also make an entity from code:

```cpp
FEntity Rock = GetWorld().CreateEntity("Rock");
Rock.AddComponent<CTransformComponent>().Local.Location = FVector(0.0f, 200.0f, 0.0f);
Rock.AddBehavior<BBalloonBehavior>();
```

### Destroy an entity

```cpp
Rock.Destroy();
```

The entity and all its children go at the end of the current step. After that, `Rock.IsValid()` is false. An `FEntity` is only a handle, so you can keep one safely: test it with `IsValid` before you use it.

### Find another entity

| To find | Use |
| --- | --- |
| A behavior on the same entity | `FindBehavior<BShipControllerBehavior>()` |
| An entity that you select in the editor | An `FEntityRef` property, then `Target.Resolve(GetWorld())` |
| A behavior on an entity that you select in the editor | A `TBehaviorRef<MLauncher>` property, then `Launcher.Resolve(GetWorld())` |
| An entity by its name | `GetWorld().FindEntity("Player Start")` |
| A child by its name | `GetEntity().FindChild("Barrel")` |
| The parent, or all children | `GetEntity().GetParent()`, `GetEntity().GetChildren()` |
| All entities with some components | `GetWorld().Each`, as in the example below |

Each of these functions gives an invalid handle or null when it finds nothing.

```cpp
GetWorld().Each<CTransformComponent, CHealthComponent>(
    [](FEntity Entity, const CTransformComponent& Transform, const CHealthComponent& Health)
    {
        if (Health.Health <= 0.0f)
        {
            Entity.Destroy();
        }
    });
```

`FindEntity` and `Each` look at many entities. Find things one time, in `OnSetup` or `OnStart`, and keep the handle.

Select an entity in the editor with a property:

```cpp
#include "World/Types/FEntityRef.h"

MPROPERTY(EditAnywhere)
FEntityRef Target;
```

### Move an entity

Change `Local` in its `CTransformComponent`. Do this in `OnFixedUpdate`, and the engine draws smooth motion between the steps.

| To | Do this |
| --- | --- |
| Move or turn an entity | Change `Local.Location`, `Local.Rotation` or `Local.Scale` |
| Read its place in the world | Read `World`, which is from the last update. Call `ComputeWorldTransform()` for its place at this moment |
| Put it at a place in the world | Call `SetWorldPlace(Location, Rotation)`. The parent does not matter, and the scale stays |
| Follow another entity in `OnUpdate` | Read `ComputeDrawnTransform()` of the other entity: the place that the picture shows, between two fixed steps |
| Move it to a distant place at once | Change `Local`, and set `bTeleport = true`. Also do this when you move an entity in `OnUpdate` |

If the entity has a body, let the physics move it. Refer to [2D Physics](Physics2D.md) and [3D Physics](Physics3D.md).

### Attach an entity to another

```cpp
Turret.SetParent(Ship);
```

The turret now moves with the ship, and `Local` is relative to the ship. `SetParent` does not change `Local`, so the turret can jump to a new place. When the ship goes, the turret goes also. To detach it, call `Turret.SetParent(FEntity())`.

### Share data between many entities

Use a subsystem for data that belongs to no single entity, such as the score.

```cpp
#include "World/Subsystems/SSubsystem.h"

class SScoreSubsystem final : public SSubsystem
{
public: // Functions
    void Add(int32 Points) { Total += Points; }

private: // Variables
    int32 Total = 0;
};
```

Add it when the game starts, in `OnStart` of your `MGame` class. Then each behavior can find it:

```cpp
// In the game
Application.GetWorld().AddSubsystem<SScoreSubsystem>(ETickGroup::PostPhysics);

// In a behavior
SScoreSubsystem* Score = GetWorld().FindSubsystem<SScoreSubsystem>();
```

The table shows the places to add a subsystem:

| Add it with | It lives |
| --- | --- |
| `World.AddSubsystem<SScoreSubsystem>(Group)` | As long as this world |
| `Application.GetSession().AddSubsystem<SScoreSubsystem>(Group)` | As long as the program, through each world |
| A static function `RegisterSubsystem` in the class, as below | As long as its world. Each new world makes its own |
| The same, with `Type.Scope` set to `ESubsystemScope::Session` | As long as the program. The session makes it when the program starts |

The build finds the function in the headers of your module, so you do not call it. `Type` is an `FSubsystemType`. It says when the subsystem runs:

```cpp
#include "World/Registries/MComponentRegistry.h"

// Declared in the class as: static void RegisterSubsystem(class MComponentRegistry& Types);
void SScoreSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::PostPhysics;
    Types.RegisterSubsystem<SScoreSubsystem>(Type);
}
```

Subsystems start, and run in their group, in the order in which they are registered. The build registers those that it finds in the order of their header files. When a subsystem needs another one to be ready first, it says so:

```cpp
Type.RunAfter<SLandSubsystem>();
```

Your module can also register its subsystems itself, with a call such as `SScoreSubsystem::RegisterSubsystem(Types)` in `Register`. The last call for a subsystem decides its place, so the order of these calls is the order in which they start.

A session subsystem registered with a `Phase`, such as `EFramePhase::AfterWorld`, runs its `OnFrame` once in each frame, with real time, also when no world runs. `Initialize` runs when the session starts and `Deinitialize` when it stops. A world's own subsystem gets `Initialize` when the world makes it, and `Deinitialize` when the world ends. A world made without a session gives it an empty one.

In `Initialize`, a subsystem finds the program's services, such as `Session.GetSubsystem<SAudioSubsystem>()`. A world's own subsystem uses `Session.FindSubsystem` and works without what is missing, as a tool's or a test's session may hold nothing. Its constructor takes no services. A game finds them with `Application.GetSubsystem<SAudioSubsystem>()`. `OnPaused` runs when the game world pauses and continues, and `OnAway` when the [whole program goes away](Architecture.md#when-the-game-goes-away) and is back. The editor holds the game world while you edit, so a session service that tools use too, such as sound, ignores it.

A tool that needs only a few session subsystems seeds its objects, adds them with `Session.AddSubsystem<SPrefabLibrarySubsystem>(EFramePhase::BeforeRender)`, and calls `Session.Start()` with no types. Only the added subsystems start.

### Keep something for each entity with a component

Some subsystems make something for each entity with their component, such as the surface of a lake. Use a `TEntityFollower`. It keeps one record for each such entity, and tells you which are new, changed or gone. Entities that rest cost nothing.

```cpp
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/TEntityFollower.h"

class SFlagsSubsystem final : public SSubsystem
{
public: // Functions
    void OnUpdate(MWorld& World, float DeltaTime) override
    {
        const auto Leave = [](FFlag& Flag) { TakeDown(Flag); };
        const auto Change = [](FFlag& Flag) { Sew(Flag); };
        (void)Flags.Follow(World, Leave, Change);
    }

private: // Types
    struct FFlag final
    {
        FEntity Entity; // The follower sets it
        FAssetId Mesh;
    };

private: // Variables
    TEntityFollower<FFlag, CFlagComponent> Flags;
};
```

- The first `Follow` calls `Change` for each entity that is there already. Later calls look only at what changed since the last one.
- An entity has a record while it is active and has the component and a transform.
- In `Leave`, the entity may be gone already. Check `Flag.Entity.IsValid()` before you use it.
- Name more components after the first to hear of their changes too: `TEntityFollower<FFlag, CFlagComponent, CSplineComponent>`.
- `Find(Entity)` gives the record of an entity, and `GetRecords()` all of them. A record stays at its place in memory while it lives.
- A move is no change of the component. Read the transform each frame when you need it.

It works the same in the editor. Call the same code from `OnEditUpdate`.

To keep only a small value for many entities, and to look at it all the time, use `TEntityMap` from `World/Types/TEntityMap.h`. Its key is `Entity.GetNumber()`. It is the fastest map for entities, but you must remove the entities that are gone.

### Find what is solid

`GetSolids` tells what is in the way, whichever physics knows it. The same code then works in 2D and in 3D, also in a module that uses neither physics.

```cpp
#include "World/Solids/Objects/MWorldSolids.h"

const TOptional<FSolidHit> Hit = World.GetSolids().FindSolid(Lamp, Player);
const bool bInShadow = Hit.IsSet();
```

| Function | What it tells |
| --- | --- |
| `FindSolid(From, To)` | The first solid thing on a line: its entity, the point, the way its surface faces and how far away it is |
| `FindLastStill(From, To)` | Where a line meets the last thing that does not move by itself, such as the ground under a house |
| `GetStillNumber(Min, Max)` | A number that changes when something in the box that does not move by itself came, went or moved |
| `MayHaveSolid(Min, Max)` | False when nothing solid is near the box. It is quicker than a line, so ask it first when you have many of them |

`FindLooseBody` gives the place, the size, the mass and the speed of a body that physics moves by itself, and `AddForceAt` pushes it through the next step. Call it in `OnFixedUpdate`, for a magnet or a fan that works in 2D and in 3D. [Things that float](Water.md#let-things-float) use nothing else.

In a 2D scene, 2D colliders are solid as well. To make something of your own solid, derive a subsystem from `ISolids` too, and return it from its `GetSolids`.

### React to an event

Some systems call you when something happens. Connect the event to a function of your behavior:

```cpp
#include "Physics3D/Types/FBody3DEvents.h"

void BDeliveryBayBehavior::OnSetup()
{
    GetEntity().FindOrAddComponent<FBody3DEvents>().OnTouchBegin.Add(this, &BDeliveryBayBehavior::OnTouchBegin);
}
```

The connection ends with the behavior. To offer an event of your own, make a `TBehaviorEvent` member and call its `Broadcast`.

### Turn things on and off

`Entity.SetActive(false)` hides an entity and its children, and stops their behaviors. `SetEnabled(false)` stops one behavior only.

### Rest while nobody looks

What only looks good can rest while no picture shows it. The world knows from where the last frame was drawn:

```cpp
void SFirefliesSubsystem::OnUpdate(MWorld& World, float DeltaTime)
{
    const MWorldViews& Views = World.GetViews();
    for (FSwarm& Swarm : Swarms)
    {
        if (Views.MaySee(Swarm.Middle, Swarm.Radius))
        {
            Move(Swarm, DeltaTime);
        }
    }
}
```

| Function | Result |
| --- | --- |
| `MaySee(Middle, Radius)` | True when some of the ball may be in the picture |
| `MaySeeWithShadow(Middle, Radius)` | The same for a thing whose shadow may be in the picture without it |
| `GetDistance(Location)` | How far the closest eye is, in centimeters |
| `GetPixels(Middle, Size)` | How large the thing is, in pixels of a picture that is 2160 high |

They work in 2D and in 3D, and with several views. While nothing has drawn the world, as in a test, everything counts as seen from close up. Do not let the rules of the game depend on them: a hit must count behind the camera too.

### Animate a value

`STweensSubsystem` changes a value during some time. This makes an entity grow and shrink one time:

```cpp
#include "World/Tweens/Subsystems/STweensSubsystem.h"

STweensSubsystem* Tweens = GetWorld().FindSubsystem<STweensSubsystem>();
Tweens->Create(1.0f, 1.3f, 0.15f)
    .WithEase(EEase::OutQuad)
    .WithLoops(2, ETweenLoop::Yoyo)
    .WithEntity(GetEntity())
    .Bind([Entity = GetEntity()](float Scale) { Entity.EditComponent<CTransformComponent>().Local.Scale = FVector::One() * Scale; });
```

The value goes from 1 to 1.3 in 0.15 seconds, then back.

`Bind` returns an `FTweenHandle`. Keep it to change the tween while it runs:

| Function | What it does |
| --- | --- |
| `Complete(Handle)` | Goes to the end of the tween at once, and calls its `OnComplete`. Use it when the player skips an animation |
| `Cancel(Handle)` | Stops the tween where it is, and does not call its `OnComplete` |
| `SetPaused(Handle, true)` | Holds the tween until you call it with `false` |

To give the movement your own shape, use `WithCurve` in place of `WithEase`. The time of the curve goes from 0 to 1. A value of 0 is the start of the tween, and 1 is its end. A value above 1 goes past the end:

```cpp
FCurve Pop;
Pop.AddKey(0.0f, 0.0f);
Pop.AddKey(0.7f, 1.2f); // Too large for a moment
Pop.AddKey(1.0f, 1.0f);
Tweens->Create(0.0f, 1.0f, 0.3f)
    .WithCurve(Pop)
    .WithEntity(GetEntity())
    .Bind([Entity = GetEntity()](float Scale) { Entity.EditComponent<CTransformComponent>().Local.Scale = FVector::One() * Scale; });
```

## When your code runs

The engine moves the game forward in two types of step:

- A **fixed step** is always the same length, 1/60 of a second by default. A frame can contain none, one or many. It calls `OnFixedUpdate`. Use it for movement and rules, so that the game is the same on each computer.
- A **frame step** happens one time in each frame. It calls `OnUpdate`. Use it for input that a player presses one time, and for effects.

This is the order in a frame:

```text
Frame
├── Read the input
├── For each fixed step
│   ├── Your game: OnFixedUpdate
│   └── World step: OnFixedUpdate
├── Your game: OnUpdate
├── World step: OnUpdate
└── Draw

World step
├── Start the new subsystems and behaviors
├── PrePhysics
├── Calculate world transforms
├── Physics
├── PostPhysics
├── Calculate world transforms
├── Late
├── Calculate world transforms
└── Destroy the entities that your code destroyed
```

### Tick groups

Each subsystem and behavior is in one tick group. In each group, the subsystems run first, then the behaviors in the order in which you added them.

| Group | Use it for |
| --- | --- |
| `PrePhysics` | Controls, movement and rules. This is the default for a behavior |
| `Physics` | The physics simulation of the engine |
| `PostPhysics` | Work that needs the new locations, such as a score |
| `Late` | Work that needs the final world transforms, such as a camera that follows |

Set the group of a behavior in its constructor:

```cpp
BBaseBehavior::BBaseBehavior()
{
    SetTickGroup(ETickGroup::PostPhysics);
}
```

### Behavior functions

| Function | When the engine calls it |
| --- | --- |
| `OnSetup` | One time, when its entity is first active, also if the behavior is off. Find other entities and connect events here |
| `OnEnable` | Each time that the behavior starts to run |
| `OnStart` | One time, before its first step. All behaviors that started with it did their `OnSetup` before |
| `OnFixedUpdate` | In each fixed step |
| `OnUpdate` | In each frame |
| `OnDisable` | Each time that the behavior stops, also because its entity goes |
| `OnDestroy` | One time, when the behavior goes |
| `OnValidate` | After a scene, a prefab or the editor sets its properties, also while you edit the scene |
| `OnOriginShifted` | After the world origin moves. Subtract `Offset` from each world location that you keep |

A new behavior starts at the next step, not at the moment that you add it.

### Subsystem functions

| Function | When the world calls it |
| --- | --- |
| `OnStart(World)` | One time in a world, before its first step |
| `OnFixedUpdate(World, FixedDeltaTime)` | In each fixed step |
| `OnUpdate(World, DeltaTime)` | In each frame |
| `OnEditUpdate(World, DeltaTime)` | In each frame in the editor while you do not play, if you registered the type with `bInEditor` set to true |

`World` is an `MWorld&`. The functions of a behavior do not have it, because a behavior calls `GetWorld()`.

## Reference

### Entity functions

| Function | Result |
| --- | --- |
| `AddComponent<T>()` | Adds a component. The entity must not have it |
| `GetComponent<T>()` | The component, to read |
| `FindComponent<T>()` | The component, to read, or null |
| `EditComponent<T>()` | The component, to change |
| `FindComponentToEdit<T>()` | The component, to change, or null |
| `FindOrAddComponent<T>()` | The component, to change. Adds it when it is missing |
| `SetIfChanged(&T::Field, Value)` | Changes one field, only if the value is different |
| `HasComponent<T>()` | True if the entity has the component |
| `RemoveComponent<T>()` | Removes the component |
| `AddBehavior<T>()` | Adds a behavior |
| `FindBehavior<T>()` | The first behavior of this type, or null |
| `RemoveBehavior(Behavior)` | Removes the behavior |

### Components of every game

| Component | What it does |
| --- | --- |
| `CNameComponent` | The name. Each entity has one |
| `CTransformComponent` | The location, rotation and scale |
| `CSpriteComponent` | Shows a picture. Refer to [2D Rendering](Rendering.md) |
| `CStaticMeshComponent` | Shows a 3D model. Refer to [3D Rendering](Rendering3D.md) |
| `CCameraComponent` | Shows the world to the player. The active camera with the highest `Priority` wins. Refer to [View Modes](Views.md) |
| `CDirectionalLightComponent`, `CPointLightComponent`, `CSpotLightComponent`, `CSkyLightComponent` | Give light. Refer to [Light and Exposure](Light.md) |

## How it works

1. The application owns the world of the game, and calls its steps.
2. The world keeps the components of one type together in memory.
3. `EditComponent` adds the entity to change lists. A system, such as the transform update, works only on the entities in its list.
4. A destroyed entity stays until the end of the step, so code that uses it can finish.

## Debug

- While you play, the **Outliner** shows the entities of the game, and **Details** shows their values.
- The console command `slomo 0.2` runs the game at one fifth of its speed.

## Limits

- Change a transform only with `EditComponent`. A Debug build stops with an error if you keep the reference and change it later.
- All gameplay code runs on the main thread.
- In `Each`, do not add or remove the components that the loop reads. Collect the entities first, and change them after the loop.
- A subsystem that a module registers with `UsedWith` does not exist before the first such component does. `FindSubsystem` is null until then.
- Two components or behaviors cannot have the same name, also not in two namespaces, because files name them without `M`, `F` and `Component`. The engine checks this at startup.
- An entity that you make in code has no lasting id, so an `FEntityRef` cannot refer to it. Keep its `FEntity`.

## Source

| Type | Responsibility |
| --- | --- |
| `MWorld` | Holds the entities and subsystems, and runs the steps |
| `FEntity` | A handle to one entity |
| `BBehavior`, `SSubsystem` | The base classes for your code |
| `MSession` | Holds the subsystems that live as long as the program |
| `MComponentRegistry` | The list of registered types |
| `STweensSubsystem`, `SFlipbooksSubsystem`, `SDebugDrawSubsystem` | Subsystems for animation and debug drawing |

The module is in `Engine/Source/Engine/World`.
