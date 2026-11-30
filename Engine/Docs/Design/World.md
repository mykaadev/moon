# World

**Status:** design for review, roadmap step 2. Nothing here is built yet.

Step 2 moves gameplay onto a world of entities, so that later steps can save it (step 3), edit it (step 6) and drive it with commands (step 5). The exit test: **Moon Miner plays the same on the world, and a headless simulation runs in tests.** The [Engine Guide](EngineGuide.md#5-world-and-gameplay-planned) already decides the shape; this page turns it into an API and a plan.

## Decisions already made

From the [Engine Guide](EngineGuide.md):

- EnTT, used privately inside `MWorld`. No EnTT type appears in a public header.
- Entities have no inheritance hierarchy. Components are mostly plain data; systems query component sets.
- Behaviors (`MBehavior` with `OnStart`, `OnUpdate`, `OnFixedUpdate`, `OnDestroy`) for one-off gameplay on single entities.
- A runtime entity has a generation-checked handle tied to its world; an authored entity (step 3) also has an immutable `FEntityId` GUID.
- Transforms form parent-child hierarchies, reject cycles, and keep local and world transforms apart.
- Structural changes during iteration are queued and applied afterwards.
- The world owns entity and component lifetimes; no raw ECS handle is ever saved.
- Coordinates: +X forward, +Y right, +Z up, centimeters; runtime rotations are quaternions. A top-down 2D level is the XY plane: a 2D point (x, y) is the world point X = y, Y = x, and a 2D angle θ is the yaw 90° − θ.
- The renderer reads data extracted from the world, and never edits it.

## Modules

```text
<Game> ──► Engine ──► World ──► Assets, Core
                         └─ EnTT (private)
```

- **World** (new runtime module): `MWorld`, entities, components, systems, behaviors, transforms. It knows nothing of windows, rendering or input, so tests and the CLI run it headless.
- **Core** gains the 3D math the world needs: `FQuat`, `FRotator`, `FTransform` (location, rotation, scale).
- **Engine** gains `FWorldRenderer`, which draws a world's sprites with the renderer, and nothing else world-specific.
- **EnTT** is pinned by version and hash in `ThirdParty.cmake`, header-only, private to World.

## The API, in short

```cpp
// A game owns its world and steps it from its callbacks
World = MWorld::Create();
World->AddSystem<MMovementSystem>();         // systems run in the order they are added

FEntity Ship = World->CreateEntity("Ship");
Ship.Add<FTransformComponent>({.Location = {0.0f, 0.0f, 0.0f}});
Ship.Add<FVelocityComponent>();
Ship.Add<FSpriteComponent>({.Texture = ShipTexture, .Size = {90.0f, 90.0f}});
Ship.AddBehavior<MShipBehavior>();

void MMyGame::OnFixedUpdate(MApplication& Application, float FixedDeltaTime)
{
    World->FixedUpdate(FixedDeltaTime);       // systems, then behaviors, then queued changes, then transforms
}

void MMyGame::OnRender(MRenderer& Renderer)
{
    FWorldRenderer::Draw(*World, Renderer, Alpha);   // sprites, blended between the last two steps
}
```

| Part | Is |
| --- | --- |
| `MWorld` | owns entities, components, systems and behaviors; `Create`, `CreateEntity`, `DestroyEntity`, `FixedUpdate`, `Update`, `Each<...>`, `Find(Name)` |
| `FEntity` | a handle: an index, a generation and the world. `IsValid()` turns false when the entity is destroyed, so stale handles never reach a new entity |
| components | plain structs ending in `Component`; `Entity.Add<T>()`, `Get<T>()`, `Find<T>()` (null when missing), `Has<T>()`, `Remove<T>()` |
| `Each<A, B>(Function)` | runs Function for every entity with A and B; adding or destroying entities inside is queued until the loop ends |
| `MSystem` | a class with `OnFixedUpdate(MWorld&, float)` and `OnUpdate(MWorld&, float)`; one instance per world |
| `MBehavior` | per-entity gameplay with `OnStart`, `OnFixedUpdate`, `OnUpdate`, `OnDestroy`, and `GetEntity()`; the world owns it |
| `FTransformComponent` | local location, rotation and scale, and a parent; the world computes world transforms after each fixed step and keeps the previous step's for blending |
| `FNameComponent` | a name for people and for `Find` |
| `FSpriteComponent` | a texture (`FAssetId`), a size in centimeters, a tint and a draw order; drawn on the level's plane |

The frame, for a game with a world:

1. `OnFixedUpdate` → `World->FixedUpdate`: systems in order, then behaviors, then queued creations and destructions, then world transforms.
2. `OnUpdate` → `World->Update`: the same for real-time work (camera feel, effects).
3. `OnRender` → `FWorldRenderer::Draw`: sprites sorted by draw order, positions blended with `GetFixedStepAlpha()`.

Settings, input and the console stay where they are: systems and behaviors read the application's input through the game, which passes what they need (for example, a controls component that the game fills from actions each step).

## Headless

`MWorld` needs no application. A test creates one, adds systems, spawns entities, calls `FixedUpdate` in a loop and checks components:

```cpp
TUniquePtr<MWorld> World = MWorld::Create();
FMiningLevel::Spawn(*World, Seed);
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
| `FMiningRun::Step` | systems in a fixed order: controls → ship → rocks and debris → mining → collisions → oxygen and time → run end |
| `FShipControls` from actions | the game writes `FShipComponent` controls from the input actions each step; the autopilot writes them instead |
| `DrawWorld` | `FWorldRenderer` for sprites; the game keeps the HUD, the stars and the effects |

**Same game, proven:** before the port, a test records what the autopilot does with seeds 1 to 5 (score, banked ore, run time, end reason, final ship position). After the port, the same test must give the same numbers. The existing rule tests move to the world and keep their names.

## What waits

- Saving and loading worlds, `FEntityId`, prefabs: step 3, with reflection.
- The Outliner and Details panels: step 6, with the editor. Until then, the developer overlay gets a small **World** panel: entities by name with their components, read-only.
- Physics (Box2D): step 4, when a game needs it.

## Open questions

1. **Who steps the world.** Proposed: the game owns `MWorld` and calls `FixedUpdate`, `Update` and `FWorldRenderer::Draw` from its callbacks; three clear calls, and a game may have more than one world. The other option is an application-owned "current world" stepped by the engine, which the editor (step 6) will need for play-in-editor; it can be added then.
2. **How far Moon Miner moves.** Proposed: all of it, as in the table above, so the step 2 exit test is met in full. The other option keeps `FMiningRun` as one behavior on one entity, which proves less about the world.
3. **A World panel in the overlay now**, read-only, before the editor's Outliner. Proposed: yes, small, following the Outliner's look on the canvas.
