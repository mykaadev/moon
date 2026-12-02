# 11. Building on the World

**Guide 11 of 18** · Previous: [10. Input Actions](10-InputActions.md) · Next: [12. Using the Editor](12-UsingTheEditor.md) · [All guides](../README.md#guides)

So far your game kept its things in its own members and drew them in `OnRender`. A game that grows puts them in the **world**: each thing is an entity with components, the data the engine reads, and behaviours, the scripts that give it its logic; the engine draws their sprites. Later steps of the engine save worlds, edit them in the editor and drive them with commands, all through the same entities. In this guide you build a field of drifting rocks, a ship, and a blinking light, then test the rules without a window.

You need: a game with a texture in its startup data, as in [guide 4](04-AddingContent.md), and the input actions of [guide 10](10-InputActions.md).

## Step 1: Make entities

The application owns the game's world. In `OnStart`, make entities and give them components:

```cpp
#include "Components/Data/Components.h"
#include "World/MWorld.h"

void MMyGame::OnStart(MApplication& Application)
{
    MWorld& World = Application.GetWorld();
    const FAssetId RockTexture = Application.GetStartupData()->GetAssetId("Sprites.Rock").GetValue();

    for (int32 Index = 0; Index < 10; ++Index)
    {
        const MEntity Rock = World.CreateEntity("Rock");
        Rock.Add<FTransformComponent>({.Local = {{static_cast<float>(Index) * 300.0f, 0.0f, 0.0f}, FQuat::Identity(), FVector::One()}});
        Rock.Add<FSpriteComponent>({.Texture = RockTexture, .Size = {150.0f, 150.0f}});
    }

    const MEntity Camera = World.CreateEntity("Camera");
    Camera.Add<FTransformComponent>();
    Camera.Add<FCameraComponent>({.ViewSize = 3000.0f});
}
```

Run the game: the engine draws the rocks from the camera. There is no code in `OnRender` for them. The world is seen from above: world +X is up on the screen and +Y is to the right ([World](../Reference/World.md#drawing-sprites-and-cameras) explains the plane).

## Step 2: A behaviour

Give the rocks a drift. A behaviour is a script on one entity: it keeps its own variables, and the world runs it each step:

```cpp
#include "World/MBehaviour.h"

// Moves its entity at a steady velocity
class MDrift final : public MBehaviour
{
public:
    void OnFixedUpdate(float FixedDeltaTime) override
    {
        GetEntity().Get<FTransformComponent>().Local.Location += Velocity * FixedDeltaTime;
    }

    /** Velocity, in centimeters per second */
    FVector Velocity{};
};
```

```cpp
// In OnStart, for each rock
Rock.AddBehaviour<MDrift>().Velocity = {0.0f, 40.0f, 0.0f};
```

The world runs each behaviour every fixed step, after your `OnFixedUpdate`. A behaviour runs in a tick group, `PrePhysics` unless its constructor sets another with `SetTickGroup`: `PrePhysics` for movement and rules, `PostPhysics` for what needs where things ended up, `Late` for cameras. In a group, behaviours run in the order they were added. The sprites move smoothly, because the engine blends them between the last two steps.

## Step 3: A ship that follows the controls

The game still reads the input, and hands what the player wants to the ship's behaviour, which does the rest:

```cpp
// Steers its entity from the controls the game gives it
class MShipController final : public MBehaviour
{
public:
    void OnFixedUpdate(float FixedDeltaTime) override
    {
        FTransformComponent& Transform = GetEntity().Get<FTransformComponent>();
        Transform.Local.Location += FVector{Move.Y, Move.X, 0.0f} * Speed * FixedDeltaTime;
    }

    /** Where the player steers, from the Move action */
    FVector2 Move{};

    /** Centimeters per second at full steer */
    float Speed = 600.0f;
};

// In OnFixedUpdate: the controls for the next step
Ship.FindBehaviour<MShipController>()->Move = Application.GetInput().GetAxis2D(MoveAction);
```

A `Late` behaviour on the camera can then follow the ship. Keep the ship's `MEntity` in a member: handles stay safe, and `IsValid()` turns false if it is destroyed.

## Step 4: Behaviours that work together, and a score that lasts

An entity holds as many behaviours as it needs. Give the ship a light that blinks, as a second behaviour; it finds the controller on the same entity, and blinks faster while the ship moves:

```cpp
// Makes its entity's sprite blink, faster while its ship steers
class MBlink final : public MBehaviour
{
public:
    void OnUpdate(float DeltaTime) override
    {
        const MShipController* const Controller = FindBehaviour<MShipController>();
        const float Speed = Controller != nullptr && Controller->Move.Length() > 0.0f ? Rate * 3.0f : Rate;
        Seconds += DeltaTime;
        GetEntity().Get<FSpriteComponent>().bVisible = FMath::Sin(Seconds * Speed * 6.28f) > 0.0f;
    }

    /** Blinks per second */
    float Rate = 1.0f;

private:
    /** Time since the blinking started */
    float Seconds = 0.0f;
};

Ship.AddBehaviour<MBlink>().Rate = 2.0f;
```

It blinks in `OnUpdate`, with real time, because the blink only looks: rules belong in `OnFixedUpdate`. A behaviour has more functions for the rest of its life: `OnSetup` once, before its first step, with the values set after `AddBehaviour` already in place: the place to find other behaviours; `OnStart` before its first step; `OnEnable` and `OnDisable` when it is switched on and off; and `OnDestroy` when it goes, with its entity or by `RemoveBehaviour`. [A behaviour's life](../Reference/World.md#a-behaviours-life) shows them in order.

Something there is only one of, that other code asks for, is a **subsystem**: a manager that is not on an entity, found by its type. Add it to the world, and it lives as long as the world; add it to the session, and it lives across every world, so a score survives a new run:

```cpp
class MScoreKeeper final : public MSubsystem
{
public:
    int32 Best = 0;
};

// In OnStart, once
if (Application.GetSession().GetSubsystem<MScoreKeeper>() == nullptr)
{
    Application.GetSession().AddSubsystem<MScoreKeeper>(ETickGroup::PostPhysics);
}

// Anywhere the world is known, such as in a behaviour: GetWorld().GetSubsystem<MScoreKeeper>()
MScoreKeeper* Scores = World.GetSubsystem<MScoreKeeper>();
Scores->Best = FMath::Max(Scores->Best, Score);
```

Parent another entity to the ship, and it moves with it: `Light.SetParent(Ship)`. Its `Local` transform is then relative to the ship, and it is destroyed with the ship, behaviours and all.

## Step 5: Draw around the world

The engine draws in this order: your `OnRenderBackground` (a backdrop, such as stars), the world's sprites, then your `OnRender` (rings, debug shapes, the HUD). The renderer's camera is the world's camera in both, so `DrawWorldCircle` lines up with the sprites.

## Step 6: Test the rules without a window

A test makes a world of its own, adds the same behaviours, and steps it:

```cpp
TEST_CASE("Rocks drift at their velocity")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Rock = World->CreateEntity("Rock");
    Rock.Add<FTransformComponent>();
    Rock.AddBehaviour<MDrift>().Velocity = {50.0f, 0.0f, 0.0f};

    World->FixedUpdate(1.0f);
    CHECK(Rock.Get<FTransformComponent>().World.Location.Equals({50.0f, 0.0f, 0.0f}));
}
```

Put the behaviours in your module's `Public/` headers so the tests can include them ([guide 6](06-WritingTests.md)).

Moon Miner is the complete example of subsystems and physics (its rules move to behaviours later): its ship, rocks and debris are [physics bodies](../Reference/Physics2D.md), scene subsystems steer them and apply the rules, another keeps the camera, crystals and flame in step, and its tests run whole runs headless.

## Next

[12. Using the Editor](12-UsingTheEditor.md): open your project's editor, add and move entities, and play the game inside it. [World](../Reference/World.md) has every call of this guide.
