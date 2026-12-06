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

Register it once with `Types.Register<MDrift>()` in your game's `RegisterComponents`. Then it shows in the **Behaviors** part of the editor's **Add** menu, its `Velocity` is edited in Details, and it is saved in scenes and prefabs. An entity can hold two of one type; the second is `Drift-2` in files.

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

World transforms follow: after the `PrePhysics` group, so the physics sees where gameplay put things, and again after the `PostPhysics` group, the world recomputes only the transforms that changed, with everything under them, and the next step restarts the blending of only what moved. Until then the transform's `bMoved` is true, children of a moved parent included, and `show moved` colors those meshes red. A tool that changes a world outside its step calls `World.RefreshTransforms()`. An edit world keeps its moves marked until its next `EditUpdate`, so the view shows what a drag moves. `World.FindStaleTransform()` gives an entity whose transform was written without telling the world; tests check it, and Debug builds stop on one after each update. Insights shows the update as `World.Transforms` and the count of changed transforms as `World.TransformsChanged`. The world's own transform list is not open to `TakeChanges`. Moving the world's origin lists nothing: each system shifts its own copies when told.

## A subsystem

Some things belong to the whole game rather than to one entity: the physics, a score keeper, a spawner. Each is a **subsystem**, a manager there is one of, found by its type:

```cpp
World.AddSubsystem<MScoreKeeper>(ETickGroup::PostPhysics);   // lives as long as the world
MScoreKeeper* Score = GetWorld().GetSubsystem<MScoreKeeper>();
```

One added to `Application.GetSession()` instead survives when the world is replaced, such as when Play stops in the editor. `GetSubsystem` looks in the world first, then in the session. The session has `MInput`.

A module registers its subsystems with its components, and a world runs only the ones its entities use:

```cpp
Types.Register<FSpawnerComponent>();
Types.RegisterSubsystem<MSpawner>({
    .Group = ETickGroup::PrePhysics,
    .UsedWith = {&FReflection::GetStruct<FSpawnerComponent>()},   // empty: every world
    .Create = []() { return TUniquePtr<MSubsystem>(MakeUnique<MSpawner>()); },
});
```

The subsystem is made when the first Spawner is added to the world, so a 2D scene has no 3D physics. Until then `GetSubsystem<MSpawner>()` is null, so look it up where it is used rather than keeping it from `OnSetup`. One made in the middle of a step, by a component added there, starts before the next tick group runs. A registered subsystem is only ever made this way: `AddSubsystem` refuses a type the world's types register. Registered subsystems run in the order they were registered within their group, before any added with `AddSubsystem`. Register subsystems before making a world with those types; a world made earlier never makes them, which is why a game's types are registered through `FApplicationDesc::RegisterComponents` before the application makes its first world. Each engine module offers a `RegisterComponents(Types)` for tools and a `RegisterSubsystem(Types, ...)` that takes the services it needs. Every game world has `MTweens` and `MSoundPlayer`; `MPhysics2D`, `MPhysics3D` and `MFlipbooks` come with their components. Flipbooks live in the World module beside tweens; the application's `MFlipbookLibrary` loads each once and forgets those whose files change.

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

## In the editor

The editor's world is an **Edit** world (`MWorld::Create(&Types, EWorldKind::Edit)`). It takes no steps and runs no behaviors. Between edits it runs `OnEditUpdate` of the subsystems registered with `.bInEditor = true`, so what a component describes shows while you edit it: a scatter places its meshes, and places again those whose cell changed when its settings, an area or its terrain change.

What such a subsystem makes carries an `FGeneratedComponent`, usually as a child of its source. Tools leave it alone: it is not saved, listed in the Outliner, selected (a click selects its source), undone, copied or duplicated. The 3D physics of an Edit world leaves generated entities out, so the scatter's rays meet the same ground as in a game.

```cpp
const MEntity Chunk = FGeneratedChildren::FindOrMake(Terrain, 7, "Ground Chunk 7"); // by its Key
FGeneratedChildren::DestroyAll(Terrain);                                              // the source went away
```

A subsystem's numbers can live in the scene: register an `MSTRUCT` with `Types.RegisterSceneSettings<FSpawnerSettings>()`, edit it in the editor's **World Settings**, and read it with `FScene::GetSettings<FSpawnerSettings>(World)`.

## How it is stored

The world is like a spreadsheet: a row for each entity, a column for each component type. The engine keeps each column as one packed array (with the [EnTT](https://github.com/skypjack/entt) library), and an `MEntity` is just a row number plus its world. `World.Each<FSpriteComponent>(...)` walks one column.

| Gives | Costs |
| --- | --- |
| loops over one component type, such as drawing every sprite, run fast, in a straight line through memory | adding or removing a component moves data, so do it on events, not every frame |
| a destroyed entity's `MEntity` turns invalid instead of crashing | keep `MEntity` handles, never pointers to components |

A saved entity also has a lasting id, an `FEntityId`, which references and undo use; an entity that undo brings back keeps its id but gets a new handle.

## Next

[Guide 6](../Guides/06-YourFirstBehavior.md) writes a behavior and places it in a scene.
