# 6. Your First Behavior

**Guide 6 of 10** · Previous: 5. Using the Editor · Next: 7. Making Things Collide

You will write a behavior that makes a rock drift, put it on a rock in the editor, and test it without a window.

You need: a project open in its editor (guide 5).

## 1. Write it

In your gameplay module, add `Public/Rocks/MDrift.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/Data/Components.h"
#include "World/MBehavior.h"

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

`OnFixedUpdate` runs 60 times a second, so the rock moves the same on every computer. `MPROPERTY(EditAnywhere)` lets the editor show and change `Velocity`, and saves it with the scene.

## 2. Register it

Tell the engine about it in your game class:

```cpp
static void RegisterComponents(MComponentRegistry& Types)
{
    Types.Register<MDrift>();
}
```

## 3. Use it in the editor

1. Build and open the editor.
2. Drag a rock picture from the Content Browser into the view.
3. In Details, press **Add → Drift**, and set **Velocity** Y to `100`.
4. Press **Play**: the rock drifts to the right. Press **Stop**: it is back where you put it.
5. Save the scene with **Ctrl S**. The drift is saved with the rock.

## 4. Test it

A test makes its own world, with no window, and steps it:

```cpp
TEST_CASE("A rock drifts at its velocity")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Rock = World->CreateEntity("Rock");
    Rock.Add<FTransformComponent>();
    Rock.AddBehavior<MDrift>().Velocity = {50.0f, 0.0f, 0.0f};

    World->FixedUpdate(1.0f);

    CHECK(Rock.Get<FTransformComponent>().World.Location.Equals({50.0f, 0.0f, 0.0f}));
}
```

Run it with `Engine/Build.sh --project <your project> --test`.

## Next

[World](Reference-World.md) explains entities, behaviors and subsystems. 7. Making Things Collide gives the rock a body.
