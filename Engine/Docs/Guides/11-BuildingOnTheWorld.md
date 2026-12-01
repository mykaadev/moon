# 11. Building on the World

**Guide 11 of 13** · Previous: [10. Input Actions](10-InputActions.md) · Next: [12. Using the Editor](12-UsingTheEditor.md) · [All guides](../README.md#guides)

So far your game kept its things in its own members and drew them in `OnRender`. A game that grows puts them in the **world**: each thing is an entity with components, systems move many entities at once, and the engine draws their sprites. Later steps of the engine save worlds, edit them in the editor and drive them with commands, all through the same entities. In this guide you build a field of drifting rocks, a ship, and a blinking light, then test the rules without a window.

You need: a game with a texture in its startup data, as in [guide 4](04-AddingContent.md), and the input actions of [guide 10](10-InputActions.md).

## Step 1: Make entities

The application owns the game's world. In `OnStart`, make entities and give them components:

```cpp
#include "World/Components.h"
#include "World/World.h"

void MMyGame::OnStart(MApplication& Application)
{
    MWorld& World = Application.GetWorld();
    const FAssetId RockTexture = Application.GetStartupData()->GetAssetId("Sprites.Rock").GetValue();

    for (int32 Index = 0; Index < 10; ++Index)
    {
        const FEntity Rock = World.CreateEntity("Rock");
        Rock.Add<FTransformComponent>({.Local = {{static_cast<float>(Index) * 300.0f, 0.0f, 0.0f}, FQuat::Identity(), FVector::One()}});
        Rock.Add<FSpriteComponent>({.Texture = RockTexture, .Size = {150.0f, 150.0f}});
    }

    const FEntity Camera = World.CreateEntity("Camera");
    Camera.Add<FTransformComponent>();
    Camera.Add<FCameraComponent>({.ViewSize = 3000.0f});
}
```

Run the game: the engine draws the rocks from the camera. There is no code in `OnRender` for them. The world is seen from above: world +X is up on the screen and +Y is to the right ([World](../Reference/World.md#drawing-sprites-and-cameras) explains the plane).

## Step 2: A component and a system

Give the rocks a drift, and a system that moves everything that drifts:

```cpp
// How fast a thing drifts
struct FDriftComponent final
{
    /** Velocity, in centimeters per second */
    FVector Velocity{};
};

// Moves everything that drifts
class MDriftSystem final : public MSystem
{
public:
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override
    {
        World.Each<FTransformComponent, FDriftComponent>([FixedDeltaTime](FEntity, FTransformComponent& Transform, FDriftComponent& Drift)
        {
            Transform.Local.Location += Drift.Velocity * FixedDeltaTime;
        });
    }
};
```

```cpp
// In OnStart
World.AddSystem<MDriftSystem>(ETickGroup::PrePhysics);
Rock.Add<FDriftComponent>({.Velocity = {0.0f, 40.0f, 0.0f}});
```

The world runs the system every fixed step, after your `OnFixedUpdate`. Systems in a tick group run in the order you add them: `PrePhysics` for movement and rules, `PostPhysics` for what needs where things ended up, `Late` for cameras. The sprites move smoothly, because the engine blends them between the last two steps.

## Step 3: A ship that follows the controls

The game still reads the input; it writes what the player wants into a component, and a system does the rest:

```cpp
struct FPlayerComponent final
{
    /** Where the player steers, from the Move action */
    FVector2 Move{};
};

// In OnFixedUpdate: the controls for the next step
Ship.Get<FPlayerComponent>().Move = Application.GetInput().GetAxis2D(MoveAction);
```

A `PrePhysics` system then turns `Move` into motion, and a `Late` system can point the camera at the ship. Keep the ship's `FEntity` in a member: handles stay safe, and `IsValid()` turns false if it is destroyed.

## Step 4: A behavior for one thing

For gameplay that belongs to one entity, a behavior is simpler than a system:

```cpp
class MBlinkBehavior final : public MBehavior
{
public:
    void OnFixedUpdate(float FixedDeltaTime) override
    {
        Seconds += FixedDeltaTime;
        GetEntity().Get<FSpriteComponent>().bVisible = FMath::Sin(Seconds * 6.0f) > 0.0f;
    }

private:
    float Seconds = 0.0f;
};

const FEntity Light = World.CreateEntity("Light");
Light.Add<FTransformComponent>();
Light.Add<FSpriteComponent>({.Texture = LightTexture, .Size = {40.0f, 40.0f}, .DrawOrder = 5});
Light.AddBehavior<MBlinkBehavior>();
```

Parent the light to the ship, and it moves with it: `Light.SetParent(Ship)`. Its `Local` transform is then relative to the ship, and it is destroyed with the ship.

## Step 5: Draw around the world

The engine draws in this order: your `OnRenderBackground` (a backdrop, such as stars), the world's sprites, then your `OnRender` (rings, debug shapes, the HUD). The renderer's camera is the world's camera in both, so `DrawWorldCircle` lines up with the sprites.

## Step 6: Test the rules without a window

A test makes a world of its own, adds the same systems, and steps it:

```cpp
TEST_CASE("Rocks drift at their velocity")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    World->AddSystem<MDriftSystem>(ETickGroup::PrePhysics);
    const FEntity Rock = World->CreateEntity("Rock");
    Rock.Add<FTransformComponent>();
    Rock.Add<FDriftComponent>({.Velocity = {50.0f, 0.0f, 0.0f}});

    World->FixedUpdate(1.0f);
    CHECK(Rock.Get<FTransformComponent>().World.Location.Equals({50.0f, 0.0f, 0.0f}));
}
```

Put the components and systems in your module's `Public/` headers so the tests can include them ([guide 6](06-WritingTests.md)).

Moon Miner is the complete example: its rules are seven systems over the ship, rocks and debris, a look system keeps the camera, crystals and flame in step, and its tests run whole runs headless.

## Next

[12. Using the Editor](12-UsingTheEditor.md): open your project's editor, add and move entities, and play the game inside it. [World](../Reference/World.md) has every call of this guide.
