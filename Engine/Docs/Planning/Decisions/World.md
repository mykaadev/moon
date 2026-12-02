# World

**Status:** built, roadmap step 2. The [World reference](../../Reference/World.md) describes the result; this page keeps the decisions.

Step 2 moves gameplay onto a world of entities, so that later steps can save it (step 3), edit it (step 6) and drive it with commands (step 5). The exit test: **Moon Miner plays the same on the world, and a headless simulation runs in tests.** The [Engine Guide](../EngineGuide.md#5-world-and-gameplay-planned) already decides the shape; this page turns it into an API and a plan.

## Decisions already made

From the [Engine Guide](../EngineGuide.md):

- EnTT, used privately inside `MWorld`. No EnTT type appears in a public header.
- Entities have no inheritance hierarchy. Components are plain data; behaviors are scripts stacked on an entity ([decision of 2026-12-02](#behaviors-on-entities)).
- Two kinds of logic object: `MBehavior`, a script on one entity, and `MSubsystem`, a manager there is one of, in a scene or across the session.
- A runtime entity has a generation-checked handle tied to its world; an authored entity (step 3) also has an immutable `FEntityId` GUID.
- Transforms form parent-child hierarchies, reject cycles, and keep local and world transforms apart.
- Structural changes during iteration are queued and applied afterwards.
- The world owns entity and component lifetimes; no raw ECS handle is ever saved.
- Coordinates: +X forward, +Y right, +Z up, centimeters; runtime rotations are quaternions. A top-down 2D scene is the XY plane: a 2D point (x, y) is the world point X = y, Y = x, and a 2D angle θ is the yaw 90° − θ.
- The renderer reads data extracted from the world, and never edits it.

## Who steps the world

Four choices decide how a world runs:

- **The engine owns the worlds and steps them.** Game code fills a world and reacts to it, but never calls a step itself. With one owner, the order of work is the same in the game, in the editor's Play and in tests.
- **Work runs in tick groups**, in a fixed order: `PrePhysics`, then physics once it exists, then `PostPhysics`, then `Late`, after the world transforms are up to date. Inside a group, behaviors run in the order they were added, so the order never depends on how the entities happen to be stored.
- **The engine draws the world by itself**, from its sprites and cameras. Game code draws only what goes on top, such as the HUD.
- **Steps are fixed**, not one per frame: the same inputs always give the same results, which makes the simulation and its tests deterministic. The frames in between blend the last two steps, so motion stays smooth at any frame rate.

**Decided:** the application owns the world through a world context (one game world in step 2; the editor's world and the play world join in step 6) and steps it in the loop. Behaviors choose a **tick group** (`PrePhysics`, `PostPhysics`, `Late`; physics runs between the first two once it exists) and run in the order they were added inside it. Game code adds behaviors in `OnStart` and never calls a step function; `MGame`'s own `OnFixedUpdate` and `OnUpdate` stay for logic that belongs to the whole game, such as its menus and states. The engine draws the world's sprites, and the game draws its HUD on top in `OnRender`.

## Modules

```text
<Game> ──► Engine ──► World ──► Assets, Core
                         └─ EnTT (private)
```

- **World** (new runtime module): `MWorld`, entities, components, behaviors, subsystems, transforms. It knows nothing of windows, rendering or input, so tests and the CLI run it headless.
- **Core** gains the 3D math the world needs: `FQuat`, `FRotator`, `FTransform` (location, rotation, scale).
- **Engine** owns the game world in a world context, steps it in the loop, and draws its sprites with `FWorldRenderer`.
- **EnTT** is pinned by version and hash in `ThirdParty.cmake`, header-only, private to World.

## The API, in short

```cpp
// In OnStart: the application owns the world and steps it; the game fills it
MWorld& World = Application.GetWorld();
MEntity Ship = World.CreateEntity("Ship");
Ship.Add<FTransformComponent>({.Location = {0.0f, 0.0f, 0.0f}});
Ship.Add<FSpriteComponent>({.Texture = ShipTexture, .Size = {90.0f, 90.0f}});
Ship.AddBehavior<MShipController>();     // a script on the ship; in a tick group, behaviors run in the order they are added

// Nothing to call each frame: the loop steps the world, and the engine draws its sprites
void MMyGame::OnRender(MRenderer& Renderer)
{
    DrawHud(Renderer);                        // on top of the world
}
```

| Part | Is |
| --- | --- |
| `MWorld` | owns entities, components, behaviors and scene subsystems; `CreateEntity`, `DestroyEntity`, `AddSubsystem`, `GetSubsystem`, `Each<...>`, `Find(Name)`; `FixedUpdate` and `Update` are for the application and for tests |
| `MEntity` | a handle: an index, a generation and the world. `IsValid()` turns false when the entity is destroyed, so stale handles never reach a new entity |
| components | plain structs ending in `Component`; `Entity.Add<T>()`, `Get<T>()`, `Find<T>()` (null when missing), `Has<T>()`, `Remove<T>()` |
| `Each<A, B>(Function)` | runs Function for every entity with A and B; adding or destroying entities inside is queued until the loop ends |
| `MBehavior` | a script on one entity: `OnSetup()`, `OnEnable()`, `OnStart()`, `OnFixedUpdate(float)`, `OnUpdate(float)`, `OnDisable()`, `OnDestroy()`, in a tick group; `Entity.AddBehavior<T>()`, `FindBehavior<T>()`, `RemoveBehavior`; its entity owns it, and the world keeps the order it runs in |
| `MSubsystem`, `MSession` | a manager there is one of, found by type, with `OnStart(MWorld&)`, `OnFixedUpdate(MWorld&, float)` and `OnUpdate(MWorld&, float)`; in a world, or in the application's session, which outlives every world |
| `ETickGroup` | `PrePhysics`, `Physics`, `PostPhysics`, `Late`: when in a step a subsystem or a behavior runs |
| `FTransformComponent` | local location, rotation and scale, and a parent; the world computes world transforms after each fixed step and keeps the previous step's for blending |
| `FNameComponent` | a name for people and for `Find` |
| `FSpriteComponent` | a texture (`FAssetId`), a size in centimeters, a tint and a draw order; drawn on the scene's plane |

The frame, with the world stepped by the loop:

1. Each fixed step: the game's `OnFixedUpdate`, then the world: new behaviors start, `PrePhysics` behaviors, (physics, later), `PostPhysics` behaviors, world transforms, `Late` behaviors, queued destructions.
2. Each frame: the game's `OnUpdate`, then the world's real-time update in the same group order.
3. Render: the engine draws the world's sprites, sorted by draw order and blended between the last two steps; then the game's `OnRender` draws on top.

Settings, input and the console stay where they are: behaviors read the application's input through the game, which passes what they need (for example, a controls component that the game fills from actions each step).

## Headless

`MWorld` needs no application. A test creates one, adds behaviors, spawns entities, calls `FixedUpdate` in a loop and checks components:

```cpp
TUniquePtr<MWorld> World = MWorld::Create();
FMiningScene::Spawn(*World, Seed);
for (int32 Step = 0; Step < 600; ++Step)
{
    World->FixedUpdate(1.0f / 60.0f);
}
CHECK(World->Find("Ship").Get<FOxygenComponent>().Oxygen < 100.0f);
```

## Moon Miner on the world

Today the rules are one class, `MMiningRun`, with arrays of rocks and debris, and its tests check them. The port keeps the rules and moves the data:

| Today | On the world |
| --- | --- |
| `FShip` | the Ship entity: transform, velocity, `FShipComponent` (thrust, turn, brake, mining), `FOxygenComponent`, `FCargoComponent` |
| `FOreRock` array | Rock entities: transform, velocity, spin, `FRockComponent` (size, radius, ore) |
| `FDebris` array | Debris entities: transform, velocity, spin, `FDebrisComponent` |
| the base | the Base entity: transform, `FBaseComponent` (radius) |
| `MMiningRun::Step` | behaviors in a fixed order: controls → ship → rocks and debris → mining → collisions → oxygen and time → run end |
| `FShipControls` from actions | the game writes `FShipComponent` controls from the input actions each step; the autopilot writes them instead |
| `DrawWorld` | sprites on the entities, drawn by the engine; a look behavior moves the camera and sizes the crystals and the flame; the game keeps the stars, the rings and the HUD |

**Same game, proven:** before the port, a test records what the autopilot does with seeds 1 to 5 (score, banked ore, run time, end reason, final ship position). After the port, the same test must give the same numbers. The existing rule tests move to the world and keep their names.

## What the build changed

- **EnTT in headers.** `MEntity::Add<T>` and `MWorld::Each<A, B>` are templates, so World's headers include EnTT for them. The rule kept is the one that matters to games: no EnTT type appears in a function or member they use.
- **2D state stayed the truth for Moon Miner** at first. Its rules kept 2D positions and angles, and a behavior wrote the transforms from them. The arithmetic was unchanged, which is what made the recorded test pass bit for bit. The [2D physics](Physics2D.md) later made the transforms the truth: the physics moves the bodies and writes the transforms, and the rules steer them by their velocities.
- **Additions:** `FTopDownPlane` for the top-down mapping, `bTeleport` on transforms for jumps that must not blend, `MApplicationClient::OnRenderBackground` for backdrops under the world, and `MWorldRenderer` (an object, so it keeps the textures it draws).

## Behaviors on entities

Decided on 2026-12-02. It replaces a decision of 2026-12-01, under which `MBehavior` ran over every entity with the components it needed, as the systems of an entity-component-system do, and `MSubsystem` derived from it. That kept gameplay away from the entities it was about: nothing showed on the ship in Details, and its variables could not be edited there. The engine follows composition instead, with scripts stacked on entities:

- **An entity is a container**: a name, a transform, and a stack of components and behaviors.
- **Components stay plain data with the `F` prefix**: what the engine reads and runs, such as a sprite, a body or a collider. The entity storage underneath is unchanged, and the engine's own work over many entities (physics, drawing sprites) still loops over components.
- **`MBehavior` is a script on one entity.** An entity holds several, and they work together: `FindBehavior<T>()` finds another on the same entity, and references reach other entities. A behavior keeps its own variables. Its type registers with the component types, so its `MPROPERTY` variables are saved in scenes and prefabs, undone and edited in Details through the same paths as a component's; the scene file names it without its `M`.
- **The entity owns its behaviors; the world schedules them.** An entity's behaviors live in its list of behaviors, which goes with it. The world keeps pointers to every behavior in the order they were added, because walking the entities does not follow that order and a game must run the same way every time.
- **`MBehavior` has a lifecycle and nothing more**: `OnSetup`, `OnEnable`, `OnStart`, `OnFixedUpdate`, `OnUpdate`, `OnDisable` and `OnDestroy`. New behaviors are set up, enabled and started in rounds, so each sees the others ready. Everything else that happens to an entity is an event on the component it happens to, such as a body's overlaps, which a behavior binds to in `OnStart`. Binding to one entity's event is the filter: a handler never sorts out whose event it is. The events live beside the component, not in its saved data, and a binding goes with the behavior that made it.
- **`MSubsystem` is a manager**, its own class: one of each type, found with `GetSubsystem<T>()`, not on an entity. A scene subsystem lives as long as its world; a session subsystem lives in the application's `MSession`, which every world the application steps runs, so it outlives a world: Play stopping and starting, another scene opening. `GetSubsystem` looks in the world first, then the session. Work over very many entities at once, such as thousands of bullets, belongs in a subsystem.
- **C++ behaviors are always supported.** A script language comes later as a second way to write a behavior, with the same lifecycle and the same fields in Details.
- **Moon Miner** keeps its best score in a session subsystem, `MMoonMinerRecords`. Its rules run in scene subsystems until they move into behaviors on the ship and the rocks.

## What waits

Built since: saving and loading worlds, `FEntityId` and prefabs (step 3), the Outliner and Details (step 2.5), and the 2D physics (step 4). Still waiting: Moon Miner's rules moving from scene subsystems into behaviors on its entities.

## Open questions

1. **Who steps the world.** Decided ([above](#who-steps-the-world)): the application owns the world in a world context and steps it in tick groups; games never call a step function.
2. **How far Moon Miner moves.** Decided: all of it, as in the table above.
3. **A World panel in the overlay now.** Decided: not yet; the editor's Outliner comes in step 6.
