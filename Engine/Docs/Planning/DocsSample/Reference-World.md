# World

The world holds everything in a running game. It is made of **entities**, and each entity carries two kinds of things:

- **Components** are plain data that the engine reads: a transform, a sprite, a physics body.
- **Behaviors** are scripts with the entity's own logic and variables: a ship's controls, a rock that drifts.

```
World
├─ Ship     Transform · Sprite · Body 2D      MShipController · MBlink
├─ Rock     Transform · Sprite · Body 2D      MDrift
└─ Camera   Transform · Camera
```

The world also has **subsystems**: managers there is one of, such as the physics or a score keeper.
?issue: why are we talking about  something and we do not show it right away? like if we are talking about behavior and then subsystems the enxt example should be a subsystem, otherwise the reader gets lost

## A behavior

```cpp
// Moves its entity at a steady velocity
class MDrift final : public MBehavior
{
public:
    void OnFixedUpdate(float FixedDeltaTime) override
    {
        GetEntity().Get<FTransformComponent>().Local.Location += Velocity * FixedDeltaTime;
    }

    /** Centimeters per second */
    MPROPERTY(EditAnywhere)
    FVector Velocity{};
};
```

Register it once with `Types.Register<MDrift>()` in your game's `RegisterComponents`. Then it shows in the editor's **Add** menu, its `Velocity` is edited in Details, and it is saved in scenes and prefabs.

In code:

```cpp
const MEntity Rock = World.CreateEntity("Rock");
Rock.Add<FTransformComponent>();
Rock.AddBehavior<MDrift>().Velocity = {0.0f, 40.0f, 0.0f};
```

## A behavior's life

| Function | Runs |
| --- | --- |
| `OnSetup` | once, before its first step: find the other behaviors it works with |
| `OnEnable`, `OnDisable` | when it, or its entity, is switched on or off |
| `OnStart` | once, after every new behavior is set up |
| `OnFixedUpdate` | every fixed step (60 a second): rules and movement |
| `OnUpdate` | every frame: what only looks, such as a blink |
| `OnDestroy` | when it is removed, or its entity is destroyed |

Each behavior runs in a **tick group**, which sets when in the step it runs: `PrePhysics` (the default) for controls and rules, then the physics moves the bodies, then `PostPhysics` for what needs where things ended up, then `Late` for cameras.

## A subsystem

```cpp
World.AddSubsystem<MScoreKeeper>(ETickGroup::PostPhysics);   // lives as long as the world
MScoreKeeper* Score = World.GetSubsystem<MScoreKeeper>();
```

Use a subsystem for what belongs to the whole game rather than to one entity. One added to `Application.GetSession()` survives when the world is replaced, such as when Play stops in the editor.

## How it is stored

The world is like a spreadsheet: a row for each entity, a column for each component type. The engine keeps each column as one packed array (with the [EnTT](https://github.com/skypjack/entt) library), and an `MEntity` is just a row number plus its world.

| Gives | Costs |
| --- | --- |
| loops over one component type, such as drawing every sprite, run fast, in a straight line through memory | adding or removing a component moves data, so do it on events, not every frame |
| a destroyed entity's `MEntity` turns invalid instead of crashing | keep `MEntity` handles, never pointers to components |

## Next

[Guide 11](../../Guides/11-BuildingOnTheWorld.md) builds a small game with entities, behaviors and a subsystem.
