# 6. Reading Input

**Guide 6 of 12** · Previous: [Your First Behavior](05-YourFirstBehavior.md) · Next: [Making Things Collide](07-MakingThingsCollide.md)

In this guide, you fly the ship with `WASD`.

A game does not read keys directly. It reads **actions**, such as *Move*, and a file says which keys make each action. You can change the keys later and leave the code alone.

## Before you start

- Finish [guide 5](05-YourFirstBehavior.md).

## 1. Look at the input file

1. In the Content Browser, open the `Input` folder and double-click `Play`.
2. Click **Move** in the list of actions.
3. Hold `W`. The dot beside **Move** turns green.

*Move* is a direction with two numbers. `D` and `A` change the first number, X. `W` and `S` change the second, Y. `Play` is a **context**, a group of actions that you turn on together.

To change a key, click it and press the new one. `Ctrl Z` takes it back.

The engine loads this file each time the game starts, because the project names it. You see it in the editor, in **Edit > Settings > Scenes & Startup**, as **Input Actions**.

## 2. Write the ship's behavior

1. Make `BShipBehavior.h` in the `Behaviors` folder:

```cpp
#pragma once

#include "Input/Subsystems/SInputSubsystem.h"
#include "Physics2D/Components/CBody2DComponent.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Objects/MWorld.h"

// Flies the ship with the Move action
class BShipBehavior final : public BBehavior
{
public: // Functions
    void OnSetup() override
    {
        Input = GetWorld().FindSubsystem<SInputSubsystem>();
        if (Input != nullptr)
        {
            Input->ActivateContext("Play");
            MoveAction = Input->FindAction("Move");
        }
    }

    void OnFixedUpdate(float /*FixedDeltaTime*/) override
    {
        if (Input != nullptr && GetEntity().HasComponent<CBody2DComponent>())
        {
            GetEntity().EditComponent<CBody2DComponent>().Velocity = Input->GetAxis2D(MoveAction) * Speed;
        }
    }

public: // Variables
    /** How fast it flies, in centimeters per second */
    MPROPERTY(EditAnywhere)
    float Speed = 500.0f;

private: // Variables
    /** The player's input, or null where there is none */
    SInputSubsystem* Input = nullptr;

    /** The action that moves the ship */
    FInputActionId MoveAction;
};
```

`OnSetup` runs one time, before the first frame. It finds the input and its *Move* action, so each step only reads them. `ActivateContext` turns the keys of *Play* on. Then the code sets the speed of the ship's **body**, and the physics moves it. Physics runs at a fixed rate, so the code uses `OnFixedUpdate`.

2. Save the scene, then press `Ctrl Alt R`.

## 3. Set up the ship

1. Select *Ship*.
2. Add a **Body 2D** component.
3. Switch on **Fixed Rotation** in it, so that the ship never tips over.
4. Add the **Ship** behavior.
5. Save the scene and play.

The ship flies with `WASD`. The arrow keys and the left stick of a gamepad work too, because *Move* has them. It goes through the coin, because neither of them is solid yet.

## Result

You control the ship. [Input](../Technical/Input.md) shows how to add your own actions and keys.

## Next

[Guide 7: Making Things Collide](07-MakingThingsCollide.md)
