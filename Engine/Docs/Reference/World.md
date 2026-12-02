# World

A world holds **entities**; entities hold **components**, which are plain data; **behaviours** hold the logic: each runs over the entities that have the components it needs, every step. A **subsystem** is a behaviour that there is one of, found by its type, living as long as its world or across the whole session. The application owns the game's world and steps it every fixed step and every frame; the game fills it in `OnStart` and never calls a step itself. [Guide 11](../Guides/11-BuildingOnTheWorld.md) builds a small game on it, and the [World design](../Design/World.md) explains the decisions.

```cpp
void MMyGame::OnStart(MApplication& Application)
{
    MWorld& World = Application.GetWorld();
    World.AddBehaviour<MDrift>(ETickGroup::PrePhysics);

    const MEntity Rock = World.CreateEntity("Rock");
    Rock.Add<FTransformComponent>();
    Rock.Add<FDriftComponent>({.Velocity = {50.0f, 0.0f, 0.0f}});
    Rock.Add<FSpriteComponent>({.Texture = RockTexture, .Size = {150.0f, 150.0f}});
}
```

## The parts

| Part | Header | Is |
| --- | --- | --- |
| `MWorld` | `World/MWorld.h` | the entities, their components, their behaviours and the world's subsystems |
| `MEntity` | `World/MEntity.h` | a handle to an entity |
| `MBehaviour`, `ETickGroup` | `World/MBehaviour.h`, `World/WorldTypes.h` | the logic, and when in a step it runs |
| `MSubsystem`, `MSession` | `World/MSubsystem.h`, `World/MSession.h` | a behaviour there is one of, found by its type; the subsystems that live across the session |
| `FNameComponent`, `FTransformComponent`, `FParentComponent`, `FSpriteComponent`, `FCameraComponent` | `Components/Data/Components.h` | the engine's components; their enums are in `Components/ComponentsTypes.h` |
| `MComponentRegistry` | `Components/MComponentRegistry.h` | the component types that tools can show, edit and save |
| `FScene` | `Scenes/Library/FScene.h` | where a scene's files are, and reading and writing them |
| `MPrefabLibrary` | `Prefabs/MPrefabLibrary.h` | loaded prefabs, and placing them |
| `MDebugDraw` | `Debug/MDebugDraw.h` | debug shapes in categories that people switch on and off |
| `FTopDownPlane` | `World/Library/FTopDownPlane.h` | between 2D positions and angles and the top-down world plane |
| `MWorldRenderer` | `World/MWorldRenderer.h` (Engine) | draws a world's sprites from its camera |

The module follows the [module layout](CodingStandard.md#module-layout): one folder per area (`World`, `Components`, `Scenes`, `Prefabs`, `DebugDraw`), each with its `Types` header. Code that only names a type includes the `Types` header or the type's own header; only `World/MWorld.h` brings in the entity storage.

The World module depends on Core and Assets. It knows nothing of windows, input or rendering, so a world also runs headless, in tests and tools. EnTT stores the entities inside it; no EnTT type appears in any function or member that games use.

## Entities and components

| Call | Does |
| --- | --- |
| `World.CreateEntity(Name)` | a new entity with an `FNameComponent` |
| `World.Find(Name)` | the first entity with that name, or an invalid handle |
| `Entity.Add<T>(...)`, `Entity.Add<T>({.Field = ...})` | adds a component; the entity must not have one yet |
| `Entity.Get<T>()` | the component; checks that it is there |
| `Entity.Find<T>()` | the component, or null |
| `Entity.Has<T>()`, `Entity.Remove<T>()` | whether it is there; removes it |
| `Entity.Destroy()`, `World.DestroyEntity(Entity)` | destroys the entity and its children |
| `Entity.IsValid()` | true while the entity exists |
| `Entity.GetName()`, `Entity.GetNumber()` | its name, and a number for logs |
| `Entity.SetActive(bActive)`, `Entity.IsActive()`, `Entity.IsActiveSelf()` | switches the entity off or on. An entity that is off, or under one that is, is not drawn, and behaviours that check `IsActive` leave it alone; `IsActiveSelf` is its own switch, whatever its parents say |
| `Entity.GetFolder()`, `Entity.SetFolder(Folder)` | the Outliner folder it is in; folders only organise the editor's list |

- A component is a plain struct whose name ends in `Component`. Give its members default values.
- A handle stays safe after its entity is destroyed: `IsValid()` turns false, and a new entity never answers to the old handle. Keep handles, never pointers to components, from one step to the next.
- **Destruction waits** for the end of the current step, or of the outermost `Each` loop outside a step, so loops never see an entity disappear under them. Outside a step and a loop, it happens at once.
- Do not remove components from other entities inside an `Each` over that component; destroy entities instead, or remove after the loop.

## Loops: `Each`

```cpp
World.Each<FTransformComponent, FDriftComponent>([DeltaTime](MEntity Entity, FTransformComponent& Transform, FDriftComponent& Drift)
{
    Transform.Local.Location += Drift.Velocity * DeltaTime;
});
```

`Each<A, B>` runs the function for every entity that has all the listed components. The order is fixed for a given history of the world, but it is not the order of creation: when order matters, as for rules that must give the same results every time, keep the entities in a `TArray<MEntity>` and walk that, as Moon Miner's run does.

## Behaviours and tick groups

Components hold the data; behaviours change it. A behaviour runs over the entities that have the components it needs, each step of its tick group:

```cpp
class MDrift final : public MBehaviour
{
public:
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override
    {
        World.Each<FTransformComponent, FDriftComponent>([FixedDeltaTime](MEntity, FTransformComponent& Transform, FDriftComponent& Drift)
        {
            Transform.Local.Location += Drift.Velocity * FixedDeltaTime;
        });
    }
    void OnStart(MWorld& World) override { ... }                     // optional, once before its first step
    void OnUpdate(MWorld& World, float DeltaTime) override { ... }    // optional, real time
};

World.AddBehaviour<MDrift>(ETickGroup::PrePhysics);
```

| Tick group | For |
| --- | --- |
| `PrePhysics` | controls, movement, gameplay rules: steering bodies by their velocity |
| `Physics` | the [2D physics](Physics2D.md), which moves the bodies and finds their contacts |
| `PostPhysics` | what needs where things ended up: hits, scores, placing sprites |
| `Late` | after the world transforms are up to date: cameras |

Inside a group, behaviours run in the order they were added. The application adds the physics subsystem to the `Physics` group of every game world. A behaviour can hold references it needs, passed to `AddBehaviour` after the group. Logic for one special entity is a behaviour too, over a component that only that entity has: a `FBlinkComponent` on the light, and an `MBlink` behaviour that blinks whatever has one.

## Subsystems

A subsystem is a behaviour that there is one of, and that other code finds by its type: a score keeper, a spawn director, a save system. It runs each step like any behaviour.

| Scope | Added with | Lives |
| --- | --- | --- |
| world | `World.AddSubsystem<MScoreKeeper>(ETickGroup::PostPhysics)` | as long as its world |
| session | `Application.GetSession().AddSubsystem<MScoreKeeper>(...)` | across the whole session: every world the application makes runs it, and it keeps its state when Play stops or another scene opens |

```cpp
class MScoreKeeper final : public MSubsystem
{
public:
    int32 Score = 0;
};

if (MScoreKeeper* Scores = World.GetSubsystem<MScoreKeeper>()) { Scores->Score += 10; }
```

`World.GetSubsystem<T>()` finds the world's own subsystem of that type first, then the session's; it is null when there is neither. A world or a session has one subsystem of each type. In each tick group, the session's subsystems run before the world's own behaviours.

## Tweens: `MTweens`

Every game world has an `MTweens` subsystem, in the `Late` group: tweens change a value from A to B over time along an easing, for the small motions that make a game feel alive. A tween is described, then bound to what it changes, which starts it, in the style of LitMotion:

```cpp
MTweens& Tweens = *World.GetSubsystem<MTweens>();
const FTweenHandle Pulse = Tweens.Create(1.0f, 1.12f, 0.12f)   // from, to, seconds
    .WithEase(EEase::OutQuad)                                     // or WithCurve(Curve)
    .WithLoops(2, ETweenLoop::Yoyo)                               // there and back; -1 loops forever
    .WithDelay(0.1f)
    .WithEntity(Base)                                             // ends when Base is destroyed
    .OnComplete([]() { ... })
    .Bind([Base](float Scale) { Base.Get<FSpriteComponent>().Size = RestSize * Scale; });
```

| Call | Does |
| --- | --- |
| `Create(From, To, Seconds)` | describes a tween of a `float`, `FVector2`, `FVector` or `FColor` |
| `WithEase(EEase)`, `WithCurve(FCurve)` | the shape of the change: one of the [easings](CoreUtilities.md#easing-feasing), or a [curve](CoreUtilities.md#fcurve) from 0 to 1 |
| `WithDelay(Seconds)`, `WithLoops(Count, ETweenLoop)` | a wait first, and passes that restart or come back (`Yoyo`) |
| `WithEntity(Entity)`, `OnComplete(Function)` | ties it to an entity; a function for the end |
| `Bind(Apply)` | starts it: `Apply` gets the start value at once, then a value each frame, and the end value last |
| `Cancel(Handle)`, `Complete(Handle)`, `SetPaused(Handle, bPaused)`, `IsActive(Handle)` | stops it where it is; jumps to the end and calls `OnComplete`; holds it; whether it still runs |
| `CancelAll(Entity)`, `GetActiveCount()` | stops an entity's tweens; how many run |

Tweens run in game time: they pause with the world, follow `p.TimeScale`, and step in `OnUpdate`, so they are for the look, not for the rules, which run in fixed steps. A callback that starts a tween starts it at the next update. Moon Miner's base pulses when ore is banked, and its ship squashes and springs back when debris hits it.

## One step

Each fixed step, after the game's `OnFixedUpdate`:

1. the previous step's world transforms are kept, for blending;
2. behaviours added since the last step start (`OnStart`);
3. `PrePhysics` behaviours, the physics, then `PostPhysics` behaviours;
4. world transforms are computed;
5. `Late` behaviours;
6. queued destruction.

Each frame, after the game's `OnUpdate`, `World.Update(DeltaTime)` runs the same order with `OnUpdate` and real time, without keeping previous transforms. `DeltaTime` follows `p.TimeScale`.

[A Trip to the Moon](ATripToTheMoon.md#10-inside-a-world-step) follows this in the code.

## Transforms and parents

`FTransformComponent` has `Local` (relative to the parent, or to the world), and the world fills `World` and `PreviousWorld` after each step. Gameplay writes `Local` and reads `World`.

- `Entity.SetParent(Parent)` attaches an entity, keeping its local transform; it refuses, and returns false, when that would make a loop. An invalid parent detaches. `GetParent()` reads it, and `FindChild(Name)` finds a child by its name. A child moves with its parent, and is destroyed with it.
- Rotations are `FQuat`; people author them as `FRotator` in degrees (Roll about X, Pitch about Y, Yaw about Z). `FTransform` composes: `Local * ParentWorld` is the world transform.
- Set `bTeleport` after moving an entity a long way at once: the next update does not blend it from its old place, so it does not slide across the screen.

## Drawing: sprites and cameras

The application draws the game's world every frame:

```text
clear → the active camera → the game's OnRenderBackground → the world's sprites → the game's OnRender → tool UI
```

- `FSpriteComponent` draws a texture flat on the scene's plane at the entity's world transform: `Texture` (an asset id), `Size` in centimeters (X along the entity's forward axis, the texture's width; Y along its right axis), `Tint`, `DrawOrder` (higher on top), `bVisible`, and a region (`RegionPosition`, `RegionSize`) that shows only part of the texture, as a [flipbook](Flipbooks.md) frame does. Positions and rotations blend between the last two steps, so motion is smooth at any frame rate.
- `FCameraComponent` on an entity with a transform makes it a camera: `ViewSize` is how much of the world, in centimeters, fits on the short side of the screen; the active camera with the highest `Priority` is used. Without a camera, the renderer's camera stays as the game set it.
- Today's renderer draws the top-down plane: `FTopDownPlane` converts between the world and 2D positions (2D x is world Y, 2D y is world X) and angles (a 2D angle θ is the yaw 90° − θ). A sprite that faces +X in the world faces up on the screen.
- **Order and batches.** Sprites draw in their `DrawOrder`, higher on top. Of equal ones, a scene whose World Settings say `SpriteSort = DrawOrderThenHeight` draws those lower on the screen on top, as in a top-down role-playing game; then sprites that share a texture come together, then the older entity first, so the order is the same every frame. The world renderer draws each run of sprites that share a texture in one call, their rotation, tint and region in the corners of two triangles each (`FSpriteBatches`). The trace counters `Render.Sprites` and `Render.SpriteBatches` show how many of each a frame drew.
- `OnRenderBackground` is for backdrops drawn under the world, such as a starfield; `OnRender` for what goes on top, such as rings, debug shapes and the HUD.

## Worlds in tools

The engine's components are [reflected](Reflection.md): name, transform (its `Local`), sprite and camera. The application's component registry, `Application.GetComponentTypes()`, lists them for tools and [scenes](Scenes.md), and a game registers its own components there in a static `RegisterComponents` ([how](Reflection.md#components-in-tools)).

An entity placed in a scene has a lasting id: `Entity.GetId()`, `World.FindById(Id)` and `World.GetAuthoredEntities()`; components point at other entities with `FEntityRef`. [Scenes](Scenes.md#entity-ids-and-references) describes them. `World.Clear()` destroys every entity, as the editor does before it opens another scene.

Tools find an entity by its number with `World.GetEntity(Number)`, and `World.RestoreEntity(Number, Name)` makes a destroyed entity again with the number it had, so an undo brings back the same handle; it returns an invalid handle while the number is in use.

A tool that edits a world without stepping it, such as the [editor](Editor.md), calls `World.RefreshTransforms()` to compute every world transform from the local ones, without blending, and `World.GetComponentNames(Entity)` to list an entity's components by their type names (`"FSpriteComponent"`), sorted.

## Headless worlds

A test makes a world of its own and steps it:

```cpp
TUniquePtr<MWorld> World = MWorld::Create();
World->AddBehaviour<MDrift>(ETickGroup::PrePhysics);
const MEntity Rock = World->CreateEntity("Rock");
Rock.Add<FTransformComponent>();
Rock.Add<FDriftComponent>({.Velocity = {50.0f, 0.0f, 0.0f}});
World->FixedUpdate(1.0f);
CHECK(Rock.Get<FTransformComponent>().World.Location.Equals({50.0f, 0.0f, 0.0f}));
```

Moon Miner's rule tests run whole runs this way, and a recorded test runs five seeded autopilot runs and checks how each ends, bit for bit, so any change to the rules or the engine that alters the game shows at once.

## What comes next

A real camera with a view and a projection (step 7).
