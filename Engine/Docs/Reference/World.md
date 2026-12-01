# World

A world holds **entities**; entities hold **components**, which are plain data; **systems** run over every entity with a set of components; **behaviors** run on one entity each. The application owns the game's world and steps it every fixed step and every frame; the game fills it in `OnStart` and never calls a step itself. [Guide 11](../Guides/11-BuildingOnTheWorld.md) builds a small game on it, and the [World design](../Design/World.md) explains the decisions.

```cpp
void MMyGame::OnStart(MApplication& Application)
{
    MWorld& World = Application.GetWorld();
    World.AddSystem<MDriftSystem>(ETickGroup::PrePhysics);

    const FEntity Rock = World.CreateEntity("Rock");
    Rock.Add<FTransformComponent>();
    Rock.Add<FDriftComponent>({.Velocity = {50.0f, 0.0f, 0.0f}});
    Rock.Add<FSpriteComponent>({.Texture = RockTexture, .Size = {150.0f, 150.0f}});
}
```

## The parts

| Part | Header | Is |
| --- | --- | --- |
| `MWorld` | `World/World.h` | the entities, their components, the systems and the behaviors |
| `FEntity` | `World/World.h` | a handle to an entity |
| `MSystem`, `ETickGroup` | `World/World.h` | logic over many entities, and when in a step it runs |
| `MBehavior` | `World/World.h` | logic for one entity |
| `FNameComponent`, `FTransformComponent`, `FParentComponent`, `FSpriteComponent`, `FCameraComponent` | `World/Components.h` | the engine's components |
| `FTopDownPlane` | `World/TopDownPlane.h` | between 2D positions and angles and the top-down world plane |
| `MWorldRenderer` | `World/WorldRenderer.h` (Engine) | draws a world's sprites from its camera |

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
| `Entity.SetActive(bActive)`, `Entity.IsActive()`, `Entity.IsActiveSelf()` | switches the entity off or on. An entity that is off, or under one that is, is not drawn and its behaviors do not run; `IsActiveSelf` is its own switch, whatever its parents say |
| `Entity.GetFolder()`, `Entity.SetFolder(Folder)` | the Outliner folder it is in; folders only organise the editor's list |

- A component is a plain struct whose name ends in `Component`. Give its members default values.
- A handle stays safe after its entity is destroyed: `IsValid()` turns false, and a new entity never answers to the old handle. Keep handles, never pointers to components, from one step to the next.
- **Destruction waits** for the end of the current step, or of the outermost `Each` loop outside a step, so loops never see an entity disappear under them. Outside a step and a loop, it happens at once.
- Do not remove components from other entities inside an `Each` over that component; destroy entities instead, or remove after the loop.

## Loops: `Each`

```cpp
World.Each<FTransformComponent, FDriftComponent>([DeltaTime](FEntity Entity, FTransformComponent& Transform, FDriftComponent& Drift)
{
    Transform.Local.Location += Drift.Velocity * DeltaTime;
});
```

`Each<A, B>` runs the function for every entity that has all the listed components. The order is fixed for a given history of the world, but it is not the order of creation: when order matters, as for rules that must give the same results every time, keep the entities in a `TArray<FEntity>` and walk that, as Moon Miner's run does.

## Systems and tick groups

```cpp
class MDriftSystem final : public MSystem
{
public:
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override { ... }
    void OnUpdate(MWorld& World, float DeltaTime) override { ... }   // optional, real time
};

World.AddSystem<MDriftSystem>(ETickGroup::PrePhysics);
```

| Tick group | For |
| --- | --- |
| `PrePhysics` | controls, movement, gameplay rules |
| `PostPhysics` | what needs where things ended up: collisions, scores, placing sprites |
| `Late` | after the world transforms are up to date: cameras |

Inside a group, systems run in the order they were added. Physics (Box2D, when a game needs it) will run between `PrePhysics` and `PostPhysics`. A system can hold references it needs, passed to `AddSystem` after the group.

## Behaviors

```cpp
class MBlinkBehavior final : public MBehavior
{
public:
    void OnStart() override { ... }
    void OnFixedUpdate(float FixedDeltaTime) override { GetEntity().Get<FSpriteComponent>().bVisible = ...; }
    void OnDestroy() override { ... }
};

Light.AddBehavior<MBlinkBehavior>();
```

A behavior belongs to one entity and ends with it. It starts before the first step after it was added; `GetEntity()` and `GetWorld()` reach its entity. Use behaviors for one-off gameplay, and systems for anything that many entities share.

## One step

Each fixed step, after the game's `OnFixedUpdate`:

1. the previous step's world transforms are kept, for blending;
2. new behaviors start;
3. `PrePhysics` systems, then behaviors' `OnFixedUpdate`, then `PostPhysics` systems;
4. world transforms are computed;
5. `Late` systems;
6. queued destruction.

Each frame, after the game's `OnUpdate`, `World.Update(DeltaTime)` runs the same order with `OnUpdate` and real time, without keeping previous transforms. `DeltaTime` follows `p.TimeScale`.

New behaviors start at the top of whichever comes first, a fixed step or a frame's update. The first frame is usually shorter than one fixed step, so a behavior added in the game's `OnStart` usually starts in that frame's update, and its first `OnUpdate` comes before its first `OnFixedUpdate`. [A Trip to the Moon](ATripToTheMoon.md#11-the-behaviors-onstart) follows this in the code.

## Transforms and parents

`FTransformComponent` has `Local` (relative to the parent, or to the world), and the world fills `World` and `PreviousWorld` after each step. Gameplay writes `Local` and reads `World`.

- `Entity.SetParent(Parent)` attaches an entity, keeping its local transform; it refuses, and returns false, when that would make a loop. An invalid parent detaches. `GetParent()` reads it. A child moves with its parent, and is destroyed with it.
- Rotations are `FQuat`; people author them as `FRotator` in degrees (Roll about X, Pitch about Y, Yaw about Z). `FTransform` composes: `Local * ParentWorld` is the world transform.
- Set `bTeleport` after moving an entity a long way at once: the next update does not blend it from its old place, so it does not slide across the screen.

## Drawing: sprites and cameras

The application draws the game's world every frame:

```text
clear → the active camera → the game's OnRenderBackground → the world's sprites → the game's OnRender → tool UI
```

- `FSpriteComponent` draws a texture flat on the level's plane at the entity's world transform: `Texture` (an asset id), `Size` in centimeters (X along the entity's forward axis, the texture's width; Y along its right axis), `Tint`, `DrawOrder` (higher on top) and `bVisible`. Positions and rotations blend between the last two steps, so motion is smooth at any frame rate.
- `FCameraComponent` on an entity with a transform makes it a camera: `ViewSize` is how much of the world, in centimeters, fits on the short side of the screen; the active camera with the highest `Priority` is used. Without a camera, the renderer's camera stays as the game set it.
- Today's renderer draws the top-down plane: `FTopDownPlane` converts between the world and 2D positions (2D x is world Y, 2D y is world X) and angles (a 2D angle θ is the yaw 90° − θ). A sprite that faces +X in the world faces up on the screen.
- `OnRenderBackground` is for backdrops drawn under the world, such as a starfield; `OnRender` for what goes on top, such as rings, debug shapes and the HUD.

## Worlds in tools

The engine's components are [reflected](Reflection.md): name, transform (its `Local`), sprite and camera. The application's component registry, `Application.GetComponentTypes()`, lists them for tools and [levels](Levels.md), and a game registers its own components there in a static `RegisterComponents` ([how](Reflection.md#components-in-tools)).

An entity placed in a level has a lasting id: `Entity.GetId()`, `World.FindById(Id)` and `World.GetAuthoredEntities()`; components point at other entities with `FEntityRef`. [Levels](Levels.md#entity-ids-and-references) describes them. `World.Clear()` destroys every entity, as the editor does before it opens another level.

Tools find an entity by its number with `World.GetEntity(Number)`, and `World.RestoreEntity(Number, Name)` makes a destroyed entity again with the number it had, so an undo brings back the same handle; it returns an invalid handle while the number is in use.

A tool that edits a world without stepping it, such as the [editor](Editor.md), calls `World.RefreshTransforms()` to compute every world transform from the local ones, without blending, and `World.GetComponentNames(Entity)` to list an entity's components by their type names (`"FSpriteComponent"`), sorted.

## Headless worlds

A test makes a world of its own and steps it:

```cpp
TUniquePtr<MWorld> World = MWorld::Create();
World->AddSystem<MDriftSystem>(ETickGroup::PrePhysics);
const FEntity Rock = World->CreateEntity("Rock");
Rock.Add<FTransformComponent>();
Rock.Add<FDriftComponent>({.Velocity = {50.0f, 0.0f, 0.0f}});
World->FixedUpdate(1.0f);
CHECK(Rock.Get<FTransformComponent>().World.Location.Equals({50.0f, 0.0f, 0.0f}));
```

Moon Miner's rule tests run whole runs this way, and a recorded test proves that the game on the world gives the same results, bit for bit, as before the world existed.

## What comes next

Saving and loading worlds, `FEntityId` and prefabs (step 3, with reflection); the editor's Outliner and Details panels and its own worlds for editing and play-in-editor (step 6); physics (Box2D, step 4 when a game needs it); a real camera with a view and a projection (step 7).
