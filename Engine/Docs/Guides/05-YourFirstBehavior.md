# 5. Your First Behavior

**Guide 5 of 12** · Previous: [Adding Content](04-AddingContent.md) · Next: [Reading Input](06-ReadingInput.md)

In this guide, you write your first code: a script that makes the coin spin. A script on an entity is a **behavior**.

## Before you start

- Place the coin from [guide 4](04-AddingContent.md).
- Save the scene with `Ctrl S`.

## 1. Add code to the project

Your project has no code yet.

<img src="Images/G05-AddCode.png" align="right" width="240" alt="The Development menu, with Add C++ Code and Restart at the bottom">

1. Click **Development**, at the top right of the Editor, and select **Add C++ Code and Restart**.

The Editor makes a folder `Source`, builds it, and opens again at the same scene. The first build takes longer than the next ones.

2. Click **Development** again and select **Open Code in IDE**. It opens `CoinPilot.sln` in Rider or Visual Studio, or the folder in Visual Studio Code. To choose which, go to **Settings > Editor > Code Editor**.

These are the new files:

| File | What it is |
| --- | --- |
| `Source/CoinPilot/CoinPilot.cs` | The parts of the engine that your game uses |
| `Source/CoinPilot/Private/MCoinPilotModule.cpp` | The game's module, for things that start with the game |

> [!TIP]
> Names in moon start with a letter that shows their type. `M` is a class with its own state, `F` is plain data, and `E` is a list of choices.

## 2. Write the behavior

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

- moon calls `OnUpdate` for each frame that the game draws. `DeltaTime` is the time since the last frame, in seconds.
- `GetEntity()` is the entity that has this behavior.
- `EditComponent<FTransformComponent>()` gets a component that you want to change.
- The last line turns the entity by a small angle around the Z axis, which points at the camera.
- `MPROPERTY(EditAnywhere)` shows the variable in the Details panel, where you can change it.

You do not have to tell moon about `MSpin`. When it builds, moon finds each behavior and component in your headers, and adds it to the editor.

## 3. Build again

The Editor runs the code that it was built with, so it needs a new build.

1. Save the scene in the Editor with `Ctrl S`.
2. Press `Ctrl Alt R`. This is the **Build Code and Restart Editor** command.

The Editor builds your code, closes, and opens again at the same scene. If the code has a mistake, the Output Log shows the line.

> [!TIP]
> You will do this after each change of the code. Remember `Ctrl S`, then `Ctrl Alt R`.

## 4. Add it to the coin

1. Select *Coin* in the Outliner.
2. Click **Add Component** in Details.
<img src="Images/G05-AddSpin.png" align="right" width="300" alt="The Add Component list filtered by Spin, with Spinner and Spin below Behaviors">

3. Type `Spin` and select **Spin**, below **Behaviors**. **Spinner** is the engine's own, so skip it.
4. Press `Alt P`.

The coin spins.

<img src="Images/G05-Spin.png" align="right" width="300" alt="The coin's Details, with Transform, Sprite and the Spin behavior">

5. Press `Escape` to stop.
6. Change **Speed** in Details and play again.
7. Save the scene.

## Result

You wrote a behavior, and you can change its speed without code. [World](../Technical/World.md) lists all the functions of a behavior.

## Next

[Guide 6: Reading Input](06-ReadingInput.md)
