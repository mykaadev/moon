# World

A world holds **entities**. An entity holds **components**, the plain data the engine reads (its transform, its sprite, its body), and **behaviours**, scripts that give that one entity its logic: an entity can hold several, and they work together. A **subsystem** is a manager there is one of, found by its type, living as long as its world (a scene subsystem) or across the whole session. The application owns the game's world and steps it every fixed step and every frame; the game fills it in `OnStart` and never calls a step itself. [How the world stores entities](#how-the-world-stores-entities) explains how this is laid out and why, [Guide 11](../Guides/11-BuildingOnTheWorld.md) builds a small game on it.

```cpp
void MMyGame::OnStart(MApplication& Application)
{
    MWorld& World = Application.GetWorld();
    const MEntity Rock = World.CreateEntity("Rock");
    Rock.Add<FTransformComponent>();
    Rock.Add<FSpriteComponent>({.Texture = RockTexture, .Size = {150.0f, 150.0f}});
    Rock.AddBehaviour<MDrift>().Velocity = {50.0f, 0.0f, 0.0f};
}
```

## The parts

| Part | Header | Is |
| --- | --- | --- |
| `MWorld` | `World/MWorld.h` | the entities, their components, their behaviours and the world's subsystems |
| `MEntity` | `World/MEntity.h` | a handle to an entity |
| `MBehaviour`, `ETickGroup` | `World/MBehaviour.h`, `World/WorldTypes.h` | a script on one entity, and when in a step it runs |
| `MSubsystem`, `MSession` | `World/MSubsystem.h`, `World/MSession.h` | a manager there is one of, found by its type; the subsystems that live across the session |
| `FNameComponent`, `FTransformComponent`, `FParentComponent`, `FSpriteComponent`, `FCameraComponent` | `Components/Data/Components.h` | the engine's components; their enums are in `Components/ComponentsTypes.h` |
| `MComponentRegistry` | `Components/MComponentRegistry.h` | the component types that tools can show, edit and save |
| `FScene` | `Scenes/Library/FScene.h` | where a scene's files are, and reading and writing them |
| `MPrefabLibrary` | `Prefabs/MPrefabLibrary.h` | loaded prefabs, and placing them |
| `MDebugDraw` | `Debug/MDebugDraw.h` | debug shapes in categories that people switch on and off |
| `FTopDownPlane` | `World/Library/FTopDownPlane.h` | between 2D positions and angles and the top-down world plane |
| `MWorldRenderer` | `World/MWorldRenderer.h` (Engine) | draws a world's sprites from its camera |

The module follows the [module layout](CodingStandard.md#module-layout): one folder per area (`World`, `Components`, `Scenes`, `Prefabs`, `Tweens`, `Debug`); the areas with shared small types have a `Types` header for them, such as `World/WorldTypes.h`. Code that only names a type includes the `Types` header or the type's own header; only `World/MWorld.h` brings in the entity storage.

The World module depends on Core and Assets. It knows nothing of windows, input or rendering, so a world also runs headless, in tests and tools. EnTT stores the entities inside it; no EnTT type appears in any function or member that games use.

## How the world stores entities

The world owns its entities, and each entity owns its components and its behaviours: destroying an entity destroys everything on it, and nothing else holds them. What may surprise you is how that is laid out in memory.

Picture the world as a spreadsheet, with a row for each entity and a column for each kind of component:

```
              Transform    Sprite      Body 2D     Behaviours
Ship   (#1)   [0,120,0]    ship.png    Dynamic     MShipController, MBlink
Rock   (#2)   [300,0,0]    rock.png    Kinematic   MRock
Camera (#3)   [0,0,0]      -           -           -
```

An engine can keep that table in two ways:

- **By row**: each entity is an object that holds its own cells, a list of pointers to its components.
- **By column**: all the transforms sit together, all the sprites together, and an entity is only its row number. This is an entity-component-system, and it is how this world keeps its components, with [EnTT](https://github.com/skypjack/entt) inside.

The ownership is the same either way; only the layout differs. `MEntity` is a row number and the world it belongs to: a safe handle, like a weak pointer, not the entity's data itself. Code that uses the world never sees the columns: `Ship.Add<FSpriteComponent>()`, `Ship.AddBehaviour<MShipController>()` and `Ship.Destroy()` read as they would on an object.

### Why columns

| Gives | Because |
| --- | --- |
| **Fast loops over one kind of data** | drawing every sprite, moving every body and computing every transform walk one column in a straight line, which the processor reads ahead of time. Objects scattered over memory make it follow a pointer to each one. Unnoticeable at a few hundred entities; the difference between smooth and stuttering at tens of thousands of bullets, particles or tiles |
| **Cheap creation and destruction** | a new entity is a row number and a few cells, with no memory allocated for an object |
| **Safe handles** | a destroyed entity's handle turns invalid through its generation, and never reaches an entity made later in its place |
| **Copying, saving and undo** | components are plain data, so the editor snapshots them for undo, copies a scene into the play world and writes scene files without following pointers |
| **Queries** | "every entity with a Body 2D and a Transform" is one loop, `Each`, not a walk over every object |
| **Threads, later** | work on separate columns, such as the physics on bodies while drawing reads sprites, splits safely across threads |

| Costs | So |
| --- | --- |
| **No single object to look at in a debugger** | the ship's data is spread across columns; the editor's Details panel gathers it again |
| **Components can move** | a column that grows can be moved in memory: keep the `MEntity` and look a component up again, never a pointer or a reference to it across adding entities or components |
| **A small lookup per access** | `Ship.Get<FTransformComponent>()` finds the ship's cell in the column; cheap, not free |
| **Behaviours do not get the speed** | each behaviour is an object of its own, so code in a behaviour runs at the speed of an object model. Work over very many entities at once belongs in a [subsystem](#subsystems) that loops over columns |

So each part works where it is strong: the engine's own work (drawing, physics, transforms) and work over masses of entities loop over columns, and gameplay for one thing (this ship, that door) is behaviours on entities, which is how people think about it.

### Who runs what

Behaviours belong to their entities, and the world decides when they run. It keeps the order they run in for each [tick group](#behaviours-and-tick-groups), the order in which they were added, because walking the columns does not follow the order of creation, and a game must run the same way every time.

### Columns: one array for each component type

The world keeps one packed array for each component type, with an index from row numbers into it (a **sparse set**). Adding and removing a component is cheap, which suits an editor where people do it all the time, and a loop over one type is packed tight. A loop over several types walks the shortest of their arrays and looks up the others for each row, which costs a little more.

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
| `Entity.SetActive(bActive)`, `Entity.IsActive()`, `Entity.IsActiveSelf()` | switches the entity off or on. An entity that is off, or under one that is, is not drawn, and its behaviours, and those of the entities under it, do not run; `IsActiveSelf` is its own switch, whatever its parents say |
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

`Each<A, B>` runs the function for every entity that has all the listed components. It is for work over many entities at once, in a subsystem or a tool; gameplay for one entity is a [behaviour](#behaviours-and-tick-groups). The order is fixed for a given history of the world, but it is not the order of creation: when order matters, as for rules that must give the same results every time, keep the entities in a `TArray<MEntity>` and walk that, as Moon Miner's run does.

## Behaviours and tick groups

A behaviour is a script on one entity. Components hold the data the engine reads; a behaviour holds its own variables and gives its entity its logic. An entity holds as many behaviours as it needs, each added after the others:

```cpp
class MDrift final : public MBehaviour
{
public:
    void OnFixedUpdate(float FixedDeltaTime) override
    {
        GetEntity().Get<FTransformComponent>().Local.Location += Velocity * FixedDeltaTime;
    }

    FVector Velocity{};
};

Rock.AddBehaviour<MDrift>().Velocity = {50.0f, 0.0f, 0.0f};
```

### A behaviour's life

A behaviour goes through the same stages every time, and each stage has a function to override. All of them are optional:

```
added ──▶ OnSetup ──▶ OnEnable ──▶ OnStart ──▶ OnFixedUpdate / OnUpdate, each step ──▶ OnDisable ──▶ OnDestroy
                         ▲                                                              │
                         └──────────────── switched back on ◀── switched off ◀──────────┘
```

| Function | Runs | Use it for |
| --- | --- | --- |
| `OnSetup()` | once, when its entity is first active, even while the behaviour is switched off. Its saved values are already read | finding other behaviours and entities, keeping references, binding to events |
| `OnEnable()` | each time it begins to run: after `OnSetup` when it is on, and whenever it or its entity is switched back on | starting what runs only while it is on, such as a sound |
| `OnStart()` | once, before its first step, after its first `OnEnable` | work that needs the other behaviours set up and running, such as reading their values |
| `OnFixedUpdate(FixedDeltaTime)` | each fixed step | rules, movement, physics bodies |
| `OnUpdate(DeltaTime)` | each frame, with real time | what only looks, such as a blink |
| `OnDisable()` | each time it stops running: it or its entity is switched off, or it goes while running | stopping what `OnEnable` started |
| `OnDestroy()` | once, when it goes, if it was set up: removed, its entity destroyed, or its world ended | letting go of what `OnSetup` made |

**New behaviours start in rounds.** At the start of a step, the world first sets up every new behaviour, then enables those that are on, then starts them. So in `OnSetup` every behaviour added with it exists, and by `OnStart` all of them are set up and running, whatever order they were added in. A behaviour that `OnSetup` or `OnStart` adds goes through the same rounds in the same step.

**Switches take effect at the next step.** `SetEnabled` and `SetActive` only change the switch; `OnEnable` or `OnDisable` runs at the start of the next step, and nothing runs in between. A behaviour switched back on gets `OnEnable` again, but never a second `OnStart`.

**Edited worlds never start behaviours.** A world that is only edited, as in the editor before Play, is never stepped, so its behaviours are never set up, and none of these functions run there.

| Call | Does |
| --- | --- |
| `Entity.AddBehaviour<T>(Arguments...)` | makes a `T` with the arguments and puts it on the entity, after its others; the entity owns it, and it is set up and starts at the next step |
| `Entity.FindBehaviour<T>()`, `Behaviour.FindBehaviour<T>()` | the entity's first behaviour of type `T`, or of a type derived from it; null when there is none. This is how behaviours on one entity work together |
| `Entity.GetBehaviours()`, `Entity.RemoveBehaviour(Behaviour)` | every behaviour on the entity, in order; takes one off, running its `OnDisable` and `OnDestroy` |
| `GetEntity()`, `GetWorld()` | the entity it is on, and its world |
| `SetEnabled(bOn)`, `IsEnabled()` | turns it off and on: while off it neither starts nor runs, but stays on its entity |
| `SetTickGroup(Group)` | in the constructor: when in a step it runs; `PrePhysics` when not set |

A behaviour's `MPROPERTY` variables are saved in [scenes](Scenes.md) and [prefabs](Prefabs.md), with an instance's changes, and copied into the play world, once its type is [registered](Reflection.md#components-and-behaviours-in-tools) as a component's is.

| Tick group | For |
| --- | --- |
| `PrePhysics` | controls, movement, gameplay rules: steering bodies by their velocity |
| `Physics` | the [2D physics](Physics2D.md), which moves the bodies and finds their contacts |
| `PostPhysics` | what needs where things ended up: hits, scores, placing sprites |
| `Late` | after the world transforms are up to date: cameras |

In each group, the subsystems run first, then the behaviours, in the order they were added, whichever entity they are on. A behaviour runs only while it is on and its entity is [active](#entities-and-components). A behaviour added during a step starts in the next one. When a behaviour is removed during a step, it leaves its entity and its `OnDisable` and `OnDestroy` run at once, and nothing of it runs again; but the world keeps it until the end of the step, so a pointer to it stays good until then.

## Subsystems

A subsystem is a manager there is one of, which other code finds by its type: a score keeper, a spawner, a save system, the physics. It is not on an entity. It runs each step of its tick group, before the behaviours, and gets the world it runs in:

| Scope | Added with | Lives |
| --- | --- | --- |
| scene | `World.AddSubsystem<MScoreKeeper>(ETickGroup::PostPhysics)` | as long as its world |
| session | `Application.GetSession().AddSubsystem<MScoreKeeper>(...)` | across the whole session: every world the application makes runs it, and it keeps its state when Play stops or another scene opens |

```cpp
class MScoreKeeper final : public MSubsystem
{
public:
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override { ... }   // optional, as OnStart(World) and OnUpdate(World, DeltaTime)

    int32 Score = 0;
};

if (MScoreKeeper* Scores = World.GetSubsystem<MScoreKeeper>()) { Scores->Score += 10; }
```

`World.GetSubsystem<T>()` finds the world's own subsystem of that type first, then the session's; it is null when there is neither. A world or a session has one subsystem of each type. In each tick group, the session's subsystems run before the world's own. A subsystem is also the place for work over many entities at once, such as thousands of bullets, with [`Each`](#loops-each).

## Tweens: `MTweens`

Every game world has an `MTweens` subsystem, in the `Late` group: tweens change a value from A to B over time along an easing, for the small motions that make a game feel alive. A tween is described, then bound to what it changes, which starts it:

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
2. subsystems and behaviours added since the last step start (`OnStart`): subsystems first;
3. the `PrePhysics` group, the `Physics` group, then the `PostPhysics` group, each its subsystems, then its behaviours;
4. world transforms are computed;
5. the `Late` group;
6. queued destruction, and the behaviours removed in the step are let go.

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

The engine's components are [reflected](Reflection.md): name, transform (its `Local`), sprite and camera. The application's component registry, `Application.GetComponentTypes()`, lists them for tools and [scenes](Scenes.md), and a game registers its own components there in a static `RegisterComponents` ([how](Reflection.md#components-and-behaviours-in-tools)).

An entity placed in a scene has a lasting id: `Entity.GetId()`, `World.FindById(Id)` and `World.GetAuthoredEntities()`; components point at other entities with `FEntityRef`. [Scenes](Scenes.md#entity-ids-and-references) describes them. `World.Clear()` destroys every entity, as the editor does before it opens another scene.

Tools find an entity by its number with `World.GetEntity(Number)`, and `World.RestoreEntity(Number, Name)` makes a destroyed entity again with the number it had, so an undo brings back the same handle; it returns an invalid handle while the number is in use.

A tool that edits a world without stepping it, such as the [editor](Editor.md), calls `World.RefreshTransforms()` to compute every world transform from the local ones, without blending, and `World.GetComponentNames(Entity)` to list an entity's components by their type names (`"FSpriteComponent"`), sorted.

## Headless worlds

A test makes a world of its own and steps it:

```cpp
TUniquePtr<MWorld> World = MWorld::Create();
const MEntity Rock = World->CreateEntity("Rock");
Rock.Add<FTransformComponent>();
Rock.AddBehaviour<MDrift>().Velocity = {50.0f, 0.0f, 0.0f};
World->FixedUpdate(1.0f);
CHECK(Rock.Get<FTransformComponent>().World.Location.Equals({50.0f, 0.0f, 0.0f}));
```

Moon Miner's rule tests run whole runs this way, and a recorded test runs five seeded autopilot runs and checks how each ends, bit for bit, so any change to the rules or the engine that alters the game shows at once.

## What comes next

- Behaviours in Details as their own blocks, with an **Enabled** switch, and in their own part of the **Add** menu.
- Events on components that behaviours bind to, such as a body's overlaps, so a behaviour hears only about its own entity.
- A real camera with a view and a projection (step 7).
