# 6. Reading Input

**Guide 6 of 13** · Previous: [Your First Behavior](05-YourFirstBehavior.md) · Next: [Making Things Collide](07-MakingThingsCollide.md)

In this guide, you fly the ship with `WASD`.

A game does not read keys directly. It reads **actions**, such as *Move*, and a file says which keys make each action. You can change the keys later and leave the code alone.

## Before you start

- Finish [guide 5](05-YourFirstBehavior.md).

## 1. Make the input file

1. Make a folder called `Input` in `Content`.
2. Make a file called `CoinPilot.input` in it:

```toml
[Contexts.Game]
Priority = 0

[Contexts.Game.Actions.Move]
Type = "Axis2D"
Bindings = [
    { Input = "Keyboard.D" },
    { Input = "Keyboard.A", bNegate = true },
    { Input = "Keyboard.W", Axis = "Y" },
    { Input = "Keyboard.S", Axis = "Y", bNegate = true },
]
```

*Move* is a direction with two numbers. `D` and `A` change the first number, X. `W` and `S` change the second, Y. `Game` is a **context**, a group of actions that you turn on together.

## 2. Load the file

1. Open `MCoinPilotGame.cpp`.
2. Add two includes below the first one:

```cpp
#include "Assets/MAssetRegistry.h"
#include "Input/FInputAssetTypes.h"
```

3. Add this code at the end of `OnStart`:

```cpp
const TResult<FAssetEntry> Actions = Application.GetSubsystem<MAssetRegistry>().Resolve("Input/CoinPilot", FInputAssetTypes::InputActions);
if (Actions.IsOk() && Application.AddInputActions(Actions->Id).IsOk())
{
    Application.GetSubsystem<MInput>().ActivateContext("Game");
}
```

## 3. Write the ship's behavior

1. Make `MShip.h` in the `Behaviors` folder:

```cpp
#pragma once

#include "Input/MInput.h"
#include "Physics2D/Components/Physics2DComponents.h"
#include "World/MBehavior.h"
#include "World/MWorld.h"

// Flies the ship with the Move action
class MShip final : public MBehavior
{
public: // Functions
    void OnStart() override
    {
        Input = GetWorld().FindSubsystem<MInput>();
        if (Input != nullptr)
        {
            MoveAction = Input->FindAction("Move");
        }
    }

    void OnFixedUpdate(float /*FixedDeltaTime*/) override
    {
        if (Input != nullptr && GetEntity().HasComponent<FBody2DComponent>())
        {
            GetEntity().EditComponent<FBody2DComponent>().Velocity = Input->GetAxis2D(MoveAction) * Speed;
        }
    }

public: // Variables
    /** How fast it flies, in centimeters per second */
    MPROPERTY(EditAnywhere)
    float Speed = 500.0f;

private: // Variables
    /** The player's input, or null where there is none */
    MInput* Input = nullptr;

    /** The action that moves the ship */
    FInputActionId MoveAction;
};
```

The code sets the speed of the ship's **body**, and the physics moves it. Physics runs at a fixed rate, so the code uses `OnFixedUpdate`.

2. Add the include and `Types.Register<MShip>();` to `MCoinPilotModule.cpp`, as you did for `MSpin`.
3. Save the scene, then press `Ctrl Alt R`.

## 4. Set up the ship

1. Select *Ship*.
2. Add a **Body 2D** component.
3. Switch on **Fixed Rotation** in it, so that the ship never tips over.
4. Add the **Ship** behavior.
5. Save the scene and play.

The ship flies with `WASD`. It goes through the coin, because neither of them is solid yet.

## Result

You control the ship. [Input](../Technical/Input.md) shows how to add a gamepad.

## Next

[Guide 7: Making Things Collide](07-MakingThingsCollide.md)
