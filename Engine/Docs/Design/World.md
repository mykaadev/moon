# World

**Status:** built, roadmap step 2. The [World reference](../Reference/World.md) describes the result; this page keeps the decisions.

Step 2 moves gameplay onto a world of entities, so that later steps can save it (step 3), edit it (step 6) and drive it with commands (step 5). The exit test: **Moon Miner plays the same on the world, and a headless simulation runs in tests.** The [Engine Guide](EngineGuide.md#5-world-and-gameplay-planned) already decides the shape; this page turns it into an API and a plan.

## Decisions already made

From the [Engine Guide](EngineGuide.md):

- EnTT, used privately inside `MWorld`. No EnTT type appears in a public header.
- Entities have no inheritance hierarchy. Components are mostly plain data; behaviours query component sets.
- One kind of logic object, `MBehaviour`; a subsystem is a behaviour there is one of, in a world or across the session ([later decision](#behaviours-and-subsystems)). This replaced the first plan of systems plus per-entity behaviours.
- A runtime entity has a generation-checked handle tied to its world; an authored entity (step 3) also has an immutable `FEntityId` GUID.
- Transforms form parent-child hierarchies, reject cycles, and keep local and world transforms apart.
- Structural changes during iteration are queued and applied afterwards.
- The world owns entity and component lifetimes; no raw ECS handle is ever saved.
- Coordinates: +X forward, +Y right, +Z up, centimeters; runtime rotations are quaternions. A top-down 2D scene is the XY plane: a 2D point (x, y) is the world point X = y, Y = x, and a 2D angle θ is the yaw 90° − θ.
- The renderer reads data extracted from the world, and never edits it.

## How Unreal steps its worlds

The owner asked to compare with Unreal before deciding who steps the world:

- **The engine owns the worlds.** `UGameEngine` (and `UEditorEngine` in the editor) keeps each `UWorld` in an `FWorldContext`, which also tracks the current play-in-editor world and travelling between scenes. World contexts are internal to the engine classes.
- **The engine ticks them.** Each frame the engine calls `UWorld::Tick`; game code never does. Inside, actors and components run the tick functions they registered, grouped into **tick groups** in a fixed order: `TG_PrePhysics`, the physics groups, `TG_PostPhysics`, and later groups. Tick dependencies order work inside a group. Objects outside the world tick through `FTickableGameObject` or tickable world subsystems.
- **The renderer draws the world by itself**, from its own scene that the components feed; game code draws only the HUD and UI on top.
- **The tick is variable:** one delta per frame, with physics substeps. Moon keeps its fixed steps, which make simulation and tests deterministic.

Sources: [Actor ticking](https://dev.epicgames.com/documentation/unreal-engine/actor-ticking-in-unreal-engine), [`ETickingGroup`](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/ETickingGroup), [`FWorldContext`](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/FWorldContext?lang=en-US), [`UWorld::Tick`](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UWorld/Tick).

**Proposed for Moon, the same ownership:** the application owns the world through a world context (one game world in step 2; the editor's world and play-in-editor worlds join in step 6) and steps it in the loop. Systems choose a **tick group** (`PrePhysics`, `PostPhysics`, `Late`; physics runs between the first two once it exists) and run in the order they were added inside it. Game code adds behaviours in `OnStart` and never calls a step function; `MGame`'s own `OnFixedUpdate` and `OnUpdate` stay for game-wide logic, as a game mode does in Unreal. The engine draws the world's sprites, and the game draws its HUD on top in `OnRender`.

## Modules

```text
<Game> ──► Engine ──► World ──► Assets, Core
                         └─ EnTT (private)
```

- **World** (new runtime module): `MWorld`, entities, components, behaviours, subsystems, transforms. It knows nothing of windows, rendering or input, so tests and the CLI run it headless.
- **Core** gains the 3D math the world needs: `FQuat`, `FRotator`, `FTransform` (location, rotation, scale).
- **Engine** owns the game world in a world context, steps it in the loop, and draws its sprites with `FWorldRenderer`.
- **EnTT** is pinned by version and hash in `ThirdParty.cmake`, header-only, private to World.

## The API, in short

```cpp
// In OnStart: the application owns the world and steps it; the game fills it
MWorld& World = Application.GetWorld();
World.AddBehaviour<MMovement>(ETickGroup::PrePhysics);   // in a group, behaviours run in the order they are added

FEntity Ship = World.CreateEntity("Ship");
Ship.Add<FTransformComponent>({.Location = {0.0f, 0.0f, 0.0f}});
Ship.Add<FVelocityComponent>();
Ship.Add<FSpriteComponent>({.Texture = ShipTexture, .Size = {90.0f, 90.0f}});

// Nothing to call each frame: the loop steps the world, and the engine draws its sprites
void MMyGame::OnRender(MRenderer& Renderer)
{
    DrawHud(Renderer);                        // on top of the world
}
```

| Part | Is |
| --- | --- |
| `MWorld` | owns entities, components, behaviours and world subsystems; `CreateEntity`, `DestroyEntity`, `AddBehaviour`, `AddSubsystem`, `GetSubsystem`, `Each<...>`, `Find(Name)`; `FixedUpdate` and `Update` are for the application and for tests |
| `FEntity` | a handle: an index, a generation and the world. `IsValid()` turns false when the entity is destroyed, so stale handles never reach a new entity |
| components | plain structs ending in `Component`; `Entity.Add<T>()`, `Get<T>()`, `Find<T>()` (null when missing), `Has<T>()`, `Remove<T>()` |
| `Each<A, B>(Function)` | runs Function for every entity with A and B; adding or destroying entities inside is queued until the loop ends |
| `MBehaviour` | a class with `OnStart(MWorld&)`, `OnFixedUpdate(MWorld&, float)` and `OnUpdate(MWorld&, float)`, in a tick group; the world owns it |
| `MSubsystem`, `MSession` | a behaviour there is one of, found by type; in a world, or in the application's session, which outlives every world |
| `ETickGroup` | `PrePhysics`, `PostPhysics`, `Late`: when in a step a behaviour runs |
| `FTransformComponent` | local location, rotation and scale, and a parent; the world computes world transforms after each fixed step and keeps the previous step's for blending |
| `FNameComponent` | a name for people and for `Find` |
| `FSpriteComponent` | a texture (`FAssetId`), a size in centimeters, a tint and a draw order; drawn on the scene's plane |

The frame, with the world stepped by the loop:

1. Each fixed step: the game's `OnFixedUpdate`, then the world: new behaviours start, `PrePhysics` behaviours, (physics, later), `PostPhysics` behaviours, world transforms, `Late` behaviours, queued destructions.
2. Each frame: the game's `OnUpdate`, then the world's real-time update in the same group order.
3. Render: the engine draws the world's sprites, sorted by draw order and blended between the last two steps; then the game's `OnRender` draws on top.

Settings, input and the console stay where they are: behaviours read the application's input through the game, which passes what they need (for example, a controls component that the game fills from actions each step).

## Headless

`MWorld` needs no application. A test creates one, adds behaviours, spawns entities, calls `FixedUpdate` in a loop and checks components:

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

Today the rules are one class, `FMiningRun`, with arrays of rocks and debris, and its tests check them. The port keeps the rules and moves the data:

| Today | On the world |
| --- | --- |
| `FShip` | the Ship entity: transform, velocity, `FShipComponent` (thrust, turn, brake, mining), `FOxygenComponent`, `FCargoComponent` |
| `FOreRock` array | Rock entities: transform, velocity, spin, `FRockComponent` (size, radius, ore) |
| `FDebris` array | Debris entities: transform, velocity, spin, `FDebrisComponent` |
| the base | the Base entity: transform, `FBaseComponent` (radius) |
| `FMiningRun::Step` | behaviours in a fixed order: controls → ship → rocks and debris → mining → collisions → oxygen and time → run end |
| `FShipControls` from actions | the game writes `FShipComponent` controls from the input actions each step; the autopilot writes them instead |
| `DrawWorld` | sprites on the entities, drawn by the engine; a look behaviour moves the camera and sizes the crystals and the flame; the game keeps the stars, the rings and the HUD |

**Same game, proven:** before the port, a test records what the autopilot does with seeds 1 to 5 (score, banked ore, run time, end reason, final ship position). After the port, the same test must give the same numbers. The existing rule tests move to the world and keep their names.

## What the build changed

- **EnTT in headers.** `FEntity::Add<T>` and `MWorld::Each<A, B>` are templates, so World's headers include EnTT for them. The rule kept is the one that matters to games: no EnTT type appears in a function or member they use.
- **2D state stays the truth for Moon Miner.** Its rules keep 2D positions and angles, and a behaviour writes the transforms from them. The arithmetic is unchanged, which is what makes the recorded test pass bit for bit; physics will work the same way, owning its bodies and writing transforms.
- **Additions:** `FTopDownPlane` for the top-down mapping, `bTeleport` on transforms for jumps that must not blend, `MApplicationClient::OnRenderBackground` for backdrops under the world, and `MWorldRenderer` (an object, so it keeps the textures it draws).

## Behaviours and subsystems

Decided on 2026-12-01, after the first version shipped with two kinds of logic object: systems over many entities, and behaviours attached to one entity. Two kinds that both "run gameplay each step" were one too many, and per-entity objects work against data in components.

- **One kind of logic: `MBehaviour`.** It runs over the entities that have the components it needs. Logic for one special entity is a behaviour over a component only that entity has. Components stay plain data with the `F` prefix; behaviours own nothing but their own settings.
- **Subsystems come from behaviours.** `MSubsystem` derives from `MBehaviour`: it still runs each step, and there is one of each type, found with `GetSubsystem<T>()`.
- **Two scopes.** A world subsystem lives as long as its world. A session subsystem lives in the application's `MSession`, which every world the application steps runs, so it outlives a world: an editor's Play stopping and starting, another scene opening. `GetSubsystem` looks in the world first, then the session.
- **Moon Miner** keeps its best score in a session subsystem, `MMoonMinerRecords`.

## What waits

- Saving and loading worlds, `FEntityId`, prefabs: step 3, with reflection.
- The Outliner and Details panels: step 6, with the editor.
- Physics (Box2D): step 4, when Moon Miner needs it.

## Open questions

1. **Who steps the world.** Decided, after comparing with Unreal (above): the application owns the world in a world context and steps it in tick groups; games never call a step function.
2. **How far Moon Miner moves.** Decided: all of it, as in the table above.
3. **A World panel in the overlay now.** Decided: not yet; the editor's Outliner comes in step 6.
