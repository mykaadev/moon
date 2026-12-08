# World

The world holds everything in a running game. It is the engine's **entity-component system (ECS)**: the world is made of **entities**, and each entity carries two kinds of things:

- **Components** are plain data that the engine reads: a transform, a sprite, a physics body.
- **Behaviors** are scripts with the entity's own logic and variables: a ship's controls, a rock that drifts.

```
World
├─ Ship     Transform · Sprite · Body 2D      MShipController · MMiningLaser
├─ Rock     Transform · Sprite · Body 2D      MRock
└─ Camera   Transform · Camera
```

## A behavior

```cpp
// Moves its entity at a steady velocity
class MDrift final : public MBehavior
{
public:
    void OnFixedUpdate(float FixedDeltaTime) override
    {
        GetEntity().Edit<FTransformComponent>().Local.Location += Velocity * FixedDeltaTime;
    }

    /** Centimeters per second */
    MPROPERTY(EditAnywhere)
    FVector Velocity{};
};
```

Register it once with `Types.Register<MDrift>()` in your module's `RegisterTypes`. Then it shows in the **Behaviors** part of the editor's **Add** menu, its `Velocity` is edited in Details, and it is saved in scenes and prefabs. An entity can hold two of one type; the second is `Drift-2` in files.

In code:

```cpp
const MEntity Rock = World.CreateEntity("Rock");
Rock.Add<FTransformComponent>();
Rock.AddBehavior<MDrift>().Velocity = {0.0f, 40.0f, 0.0f};
```

## A behavior's life

| Function | Runs |
| --- | --- |
| `OnSetup` | once, before its first step: find the other behaviors, subsystems and input actions it works with, and bind to events |
| `OnEnable`, `OnDisable` | when it, or its entity, is switched on or off |
| `OnStart` | once, after its first `OnEnable` |
| `OnFixedUpdate` | every fixed step (60 a second): rules and movement |
| `OnUpdate` | every frame: what only looks, such as a blink |
| `OnValidate` | after its values change from outside its code: an edit in Details, undo, reading a scene or prefab; keep values in range here |
| `OnDestroy` | when it is removed, or its entity is destroyed |

Each behavior runs in a **tick group**, which sets when in the step it runs: `PrePhysics` (the default) for controls and rules, then `Physics` moves the bodies, then `PostPhysics` for what needs where things ended up, then `Late` for cameras. A behavior picks its group with `SetTickGroup` in its constructor.

## Reaching other things

| To reach | Use |
| --- | --- |
| a behavior on the same entity | `FindBehavior<MMiningLaser>()` |
| a behavior on another entity, picked in Details | an `MPROPERTY` of type `TBehaviorRef<MLauncher>`, then `Launcher.Resolve(GetWorld())` |
| another entity, picked in Details | an `MPROPERTY` of type `FEntityRef`, then `Camera.Resolve(GetWorld())` |
| the entity's touches | `GetEntity().FindOrAdd<FBody2DEvents>().OnTouchBegin.Add(this, &MShip::OnTouched)` in `OnSetup` ([Physics 2D](Physics2D.md)) |

An event binding goes on its own when its behavior is removed, and a switched-off behavior hears nothing.

## Reading and changing components

`Get` and `Find` read, and give `const` components; `Edit` and `FindToEdit` change, and so do `Each` loops through `Entity.Edit`. The world hears every `Edit`, `Add`, `FindOrAdd`, `Remove` and `Destroy`, so a system that keeps its own copy of some components, such as the physics or the renderer, asks for only what changed instead of comparing every entity:

```cpp
const int32 Meshes = World.WatchChanges<FTransformComponent, FStaticMeshComponent>();   // once
for (const MEntity Entity : World.TakeChanges(Meshes)) { ... }                         // each step
```

A subsystem starts its lists once, in its first update; a list lives as long as the world and every change pays for it, so a behavior never starts one. A list starts with every entity that has one of the types, then holds each entity that changed since the last `TakeChanges`, once, in the order it first changed. A listed entity may be destroyed by now, or have lost the component. Switching an entity off or moving it under another lists it and everything under it. A tool that wrote components as text calls `Entity.MarkChanged()`. Components change on the main thread only; Debug builds check it.

World transforms follow after the `PrePhysics` and `PostPhysics` groups, computed only where something moved ([World transforms](#world-transforms)). A tool that changes a world outside its step calls `World.RefreshTransforms()`.

## A subsystem

Some things belong to the whole game rather than to one entity: the physics, a score keeper, a spawner. Each is a **subsystem**, a manager there is one of, found by its type:

```cpp
World.AddSubsystem<MScoreKeeper>(ETickGroup::PostPhysics);   // lives as long as the world
MScoreKeeper* Score = GetWorld().GetSubsystem<MScoreKeeper>();
```

One added to `Application.GetSession()` instead survives when the world is replaced, such as when Play stops in the editor. `GetSubsystem` looks in the world first, then in the session. The session has `MInput`.

A subsystem that builds something on the workers, as the terrain builds its chunks, overrides `IsLoading` to say so while it runs. `World.IsLoading()` asks every subsystem, and `Application.IsLoading()` asks the renderer's textures and meshes, the game's world and the client's own worlds, such as the editor's open scenes. Benchmarks and saved frames wait on that one question:

```cpp
bool IsLoading() const override { return Build.IsValid(); }   // the picture is not finished yet
```

A module registers its subsystems with its components, and a world runs only the ones its entities use:

```cpp
Types.Register<FSpawnerComponent>();
Types.RegisterSubsystem<MSpawner>({
    .Group = ETickGroup::PrePhysics,
    .UsedWith = {&FReflection::GetStruct<FSpawnerComponent>()},   // empty: every world
});
```

A subsystem made without arguments needs nothing more; one that needs services gives `.Create`, such as `.Create = [Jobs]() { return MakeUnique<MSpawner>(*Jobs); }`.

The subsystem is made when the first Spawner is added to the world, so a 2D scene has no 3D physics. Until then `GetSubsystem<MSpawner>()` is null, so look it up where it is used rather than keeping it from `OnSetup`. One made in the middle of a step, by a component added there, starts before the next tick group runs. A registered subsystem is only ever made this way: `AddSubsystem` refuses a type the world's types register. Registered subsystems run in the order they were registered within their group, before any added with `AddSubsystem`. Register subsystems before making a world with those types; a world made earlier never makes them, which is why every module registers its types and starts, in dependency order, before the application makes its first world. Each module's startup class registers its types in `RegisterTypes` and its subsystems in `Startup`, from the services in `FModuleContext`; see [Build System](BuildSystem.md). Every game world has `MTweens` and `MSoundPlayer`; `MPhysics2D`, `MPhysics3D` and `MFlipbooks` come with their components. Flipbooks live in the World module beside tweens; the application's `MFlipbookLibrary` loads each once and forgets those whose files change.

A subsystem draws its own overlay by overriding `AddDebugShapes`; the game's frame and the editor's viewport gather the shapes of every subsystem:

```cpp
void MSpawner::AddDebugShapes(const MDebugDraw& Debug, TArray<FDebugShape>& Out) const
{
    if (Debug.IsShown(SpawnPointsCategory))
    {
        for (const FVector& Point : Points) { Out.Add({.Kind = EDebugShape::Point3D, .From = Point, .Color = FColor::Green()}); }
    }
}
```

`FDebugLines` builds 3D shapes out of lines into such a list, as the physics' colliders and the editor's bounds boxes do:

```cpp
FDebugLines::AddBox(Out, FColor::White(), Center, Size, Rotation); // also AddLine, AddCircle, AddSphere, AddCapsule
```

A tool that draws shapes outside a frame, such as the editor's viewport, uses `FDebugShapes`:

```cpp
FDebugShapes::Draw(Renderer, Plane, {.Kind = EDebugShape::Circle, .From = Center, .Radius = 50.0f}); // lines over the scene
FDebugShapes::DrawTexts(Shapes, View, Canvas, Font);                                                // texts over the view
```

## In the editor

The editor's world is an **Edit** world (`MWorld::Create(&Types, EWorldKind::Edit)`). It takes no steps and runs no behaviors. Between edits it runs `OnEditUpdate` of the subsystems registered with `.bInEditor = true`, so what a component describes shows while you edit it: a scatter places its meshes, and places again those whose cell changed when its settings, an area or its terrain change.

What such a subsystem makes carries an `FGeneratedComponent`, usually as a child of its source. Tools leave it alone: it is not saved, listed in the Outliner, selected (a click selects its source), undone, copied or duplicated. The 3D physics of an Edit world leaves generated entities out, so the scatter's rays meet the same ground as in a game.

```cpp
const MEntity Chunk = FGeneratedChildren::FindOrMake(Terrain, 7, "Ground Chunk 7"); // by its Key
FGeneratedChildren::DestroyAll(Terrain);                                              // the source went away
```

A subsystem's numbers can live in the scene: register an `MSTRUCT` with `Types.RegisterSceneSettings<FSpawnerSettings>()`, edit it in the editor's **World Settings**, and read it with `FScene::GetSettings<FSpawnerSettings>(World)`.

## How it works inside

### Entities and components

The world is like a spreadsheet: a row for each entity, a column for each component type. Each column is kept packed, with the [EnTT](https://github.com/skypjack/entt) library:

```
entity          0      1      2      3
Transform      T0     T1     T2     T3      packed: T0 T1 T2 T3
Sprite         S0      ·     S2      ·      packed: S0 S2
Body 2D         ·     B1      ·      ·      packed: B1
```

`Has` and `Find` look the column up by type, then read two arrays. `Each<FSpriteComponent>` walks the packed sprites in one straight pass, newest first; `Each<FSpriteComponent, FBody2DComponent>` walks the shorter column and looks the other up for each entity.

An `MEntity` is its world plus one 32-bit handle: the row number and a version that grows each time the row is reused, so a destroyed entity's old `MEntity` turns invalid instead of reaching the next one. A saved entity also has a lasting id, an `FEntityId`; references and undo use it, and an entity that undo brings back keeps its id but gets a new handle.

| Packed columns | |
| --- | --- |
| What it buys | a pass over thousands of entities reads memory in a straight line |
| The catch | adding or removing a component moves data (a removal moves the column's last component into the gap), so do it on events, not every frame; keep `MEntity` handles, never pointers to components |
| How to see it | the `World.Entities` counter in Insights; a memory layout has no view to draw |

### A frame

The application runs the world in **fixed steps** of 1/60 s, as many as the time that passed calls for, then once with the frame's own time, then draws:

```
frame ─┬─ input: events, then actions (real time)
       ├─ fixed steps: 0 to 5 × World.FixedUpdate(1/60 s)    rules, movement, physics
       ├─ World.Update(frame time)                          what only looks
       ├─ audio, developer tools
       └─ render: each moved transform blended between its last two steps
```

The frame's time (at most 0.25 s, times `p.TimeScale`) is added to a store; each step takes 1/60 s from it, at most `p.MaxStepsPerFrame` (5) steps a frame. What is still too much after that is dropped in whole steps, so a very slow frame slows the game instead of piling up work. What is left, less than a step, says how far the frame is between two steps: drawing blends each moved transform from its place at the step before (`PreviousWorld`) toward its place now (`World`) by that much, so motion is smooth at any frame rate. A `-Benchmark` run takes exactly one step a frame, so every machine plays the same run. The step rate is `p.FixedStepRate`, set from the game's `FApplicationDesc::FixedUpdateRate`. The application's `MFrameClock` keeps this store, each frame's seconds and the frame rate.

| A fixed step | |
| --- | --- |
| What it buys | the same history gives the same result on every computer, at any frame rate |
| The catch | a slow frame runs several steps, which makes it slower still; past 5 steps the game slows down; what is drawn is up to one step behind |
| How to see it | the `Application.FixedSteps` counter (steps this frame) and the `FixedUpdate`, `World.FixedUpdate` and `World.Update` zones in Insights |

### Tick groups

A step runs in the same order every time:

```
World.FixedUpdate(dt)
 1  settle: what moved last step stops counting as moved
 2  start what is new: subsystems' OnStart, then behaviors' OnSetup → OnEnable → OnStart
 3  PrePhysics    subsystems, then behaviors      controls, gameplay rules
 4  world transforms of what changed
 5  Physics       subsystems, then behaviors      the physics steps the bodies
 6  PostPhysics   subsystems, then behaviors      hits, scores
 7  world transforms of what changed
 8  Late          subsystems, then behaviors      cameras
 9  destroy what was destroyed during the step
```

`World.Update(dt)` is the same, without step 1 and after first moving the origin near the camera when the scene asks for it. Within a group the session's subsystems run first, then the world's in the order they were registered, then the behaviors in the order they were added. A subsystem made in one group, by a component added there, starts before the next group runs; a behavior added during a step or an update starts at the next `FixedUpdate` or `Update`. In step 2 every new behavior is set up before any starts, so each `OnStart` finds the others set up. `SetEnabled(false)` stops a behavior's updates at once; its `OnDisable` comes at the next start.

`DestroyEntity` during a step only queues the entity; it goes at step 9, children first, each behavior seeing its entity still there in `OnDestroy`. Inside an `Each` loop outside a step it goes when the outermost loop ends. A removed behavior leaves its entity at once but is freed only at the end of the step, so a loop over the behaviors never meets freed memory.

| Tick groups | |
| --- | --- |
| What it buys | a fixed, known order: a camera in `Late` always sees where the ship ended up |
| The catch | gameplay runs on one thread; a behavior that must run between two others in one group depends on the order they were added |
| How to see it | each step's zones in Insights: `World.FixedUpdate` with the `World.Transforms` zones inside it, and each subsystem's own zones, such as `Physics3D.Step` |

### Change lists

A change list is the set of entities whose watched components changed since it was last taken. The world hears every write because writes go through it: `Edit`, `FindToEdit`, `Add`, `FindOrAdd`, `Remove` and `Destroy` tell it; `Get`, `Find` and `Each` do not.

```
WatchChanges<FTransformComponent, FBody3DComponent>()    →  list 3
Ship.Edit<FTransformComponent>()                         →  list 3: Ship
Rock.Edit<FTransformComponent>()   (twice)               →  list 3: Ship, Rock   (listed once)
TakeChanges(3)                                           →  [Ship, Rock], list 3 empty
```

Listing is one array read; taking clears only what was listed. Switching an entity on or off and moving it under another list it and everything under it.

The physics, the renderer's mesh tracker, the terrain and the scatter each keep one list and compare only the listed entities with their own copies. Systems that write components back, such as the physics after its step, write only what changed, so the lists stay short:

```cpp
Body.Entity.SetIfChanged(&FTransformComponent::Local, Local);   // listed only when Local differs
```

| Change lists | |
| --- | --- |
| What it buys | a system that keeps copies of components works in proportion to what changed: 20,000 static boxes with 300 falling balls cost the 3D physics 0.034 ms a step instead of 3.3 ms |
| The catch | every `Edit` costs a little even when nobody watches, and lists the entity even when it wrote the same value; a list lives as long as the world, so only engine systems start them; a listed entity may be destroyed, or have lost the component, by the time it is taken |
| How to see it | `show moved` colors what moved this step; `Physics3D.Taken` and `Physics2D.Taken` count what the physics took (0 at rest), `Render.InstancesUploaded` what the renderer sent again |

### World transforms

Each transform has a local part, which code writes, and a world part, which the world computes from the parents. The world keeps a change list of its own on `FTransformComponent` and `FParentComponent`, and each update computes only what it lists:

```
listed: Arm, Ship            Ship            ← the highest listed one: computed once,
                             ├─ Arm (listed)    with everything under it
                             │  └─ Laser
                             └─ Engine
```

Each world transform is its local one times its parent's world one. One that came out different is listed on the other lists as a transform change and marked `bMoved`; a new or teleported (`bTeleport`) one starts without a blend. At the start of the next step only the moved transforms settle: their `PreviousWorld` becomes their `World` and `bMoved` goes false.

The update runs after `PrePhysics`, so the physics sees where gameplay put things, and after `PostPhysics`, so `Late` sees where the physics left them. An Edit world updates at each `EditUpdate` and keeps its moves marked until the next one, so the view shows what a drag moves. `World.FindStaleTransform()` gives an entity whose transform was written without telling the world; tests check it, and Debug builds stop on one after the last transform update of each step. Moving the world's origin lists nothing: each system shifts its own copies when told.

| Transforms only where something moved | |
| --- | --- |
| What it buys | 20,000 transforms (2,000 parents with 9 children each) cost 0.4 µs a step when nothing moves and 13 µs when 1% of the parents move, against 1.01 ms for a full pass |
| The catch | when nearly everything moves, the bookkeeping makes it slower than a full pass: 1.41 ms against 0.97 ms with every parent moving |
| How to see it | `show moved` colors the meshes moved this step, children of a moved parent too; `World.TransformsChanged` counts the listed entities and the `World.Transforms` zone times each update |

### Subsystems made on first use

```
new world                 MSpawner waits; the world listens for FSpawnerComponent
Add<FSpawnerComponent>()  makes MSpawner, stops listening
before the next group     MSpawner joins in registration order, OnStart, then runs
```

| Subsystems with their first component | |
| --- | --- |
| What it buys | a 2D scene pays nothing for the 3D physics, and a scene without terrain has no terrain subsystem |
| The catch | until its component comes the subsystem is not there, so code looks it up where it uses it; a world made before a registration never makes it |
| How to see it | a subsystem's zones show in Insights only once it is made, such as `Physics3D.Step` |

How tools see an entity's components and behaviors, and how copies are made, is on [Reflection](Reflection.md#components-and-behaviors-in-tools).

## Next

[Guide 6](../Guides/06-YourFirstBehavior.md) writes a behavior and places it in a scene.
