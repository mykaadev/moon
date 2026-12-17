# 5. Your First Behavior

**Guide 5 of 13** · Previous: [Adding Content](04-AddingContent.md) · Next: [Reading Input](06-ReadingInput.md)

In this guide, you write your first code: a script that makes the coin spin. A script on an entity is a **behavior**.

## Before you start

- Place the coin from [guide 4](04-AddingContent.md).
- Open `Projects/CoinPilot` in your code editor.

## 1. Write the behavior

1. Make a folder called `Behaviors` in `Source/CoinPilot/Private`.
2. Make a file called `MSpin.h` in it, with this code:

```cpp
#pragma once

#include "Components/Data/Components.h"
#include "World/MBehavior.h"
#include "World/MWorld.h"

// Turns its entity around
class MSpin final : public MBehavior
{
public: // Functions
    void OnUpdate(float DeltaTime) override
    {
        FTransform& Local = GetEntity().EditComponent<FTransformComponent>().Local;
        const float Angle = FMath::DegreesToRadians(Speed * DeltaTime);
        Local.Rotation = FQuat::FromAxisAngle(FVector(0.0f, 0.0f, 1.0f), Angle) * Local.Rotation;
    }

public: // Variables
    /** How fast it turns, in degrees per second */
    MPROPERTY(EditAnywhere)
    float Speed = 90.0f;
};
```

Read it from the top:

- moon calls `OnUpdate` for each picture that the game draws. `DeltaTime` is the time since the last one, in seconds.
- `GetEntity()` is the entity that has this behavior.
- `EditComponent<FTransformComponent>()` gets a component that you want to change.
- The last line turns the entity by a small angle around the Z axis, which points at you.
- `MPROPERTY(EditAnywhere)` shows the variable in the Editor.

## 2. Register the behavior

moon must know that the behavior exists.

1. Open `MCoinPilotModule.cpp`.
2. Add this line at the top of the file:

```cpp
#include "Behaviors/MSpin.h"
```

3. Replace the `Register` function:

```cpp
void Register(MRegistries& Registries) override
{
    Registries.GetRegistry<MComponentRegistry>().Register<MSpin>();
}
```

## 3. Build again

The Editor runs the code that it was built with, so it needs a new build.

1. Save the scene in the Editor with `Ctrl S`.
2. Press `Ctrl Alt R`. This is the **Rebuild and Restart** command.

The Editor builds your code, closes, and opens again at the same scene. If the code has a mistake, the Output Log shows the line.

> [!TIP]
> You will do this after each change of the code. Remember `Ctrl S`, then `Ctrl Alt R`.

## 4. Add it to the coin

1. Select *Coin* in the Outliner.
2. Click **Add** in Details.
3. Select **Spin**, below **Behaviors**.
4. Press `Alt P`.

The coin spins.

5. Press `Escape` to stop.
6. Change **Speed** in Details and play again.
7. Save the scene.

## Result

You wrote a behavior, and you can change its speed without code. [World](../Technical/World.md) lists all the functions of a behavior.

## Next

[Guide 6: Reading Input](06-ReadingInput.md)
