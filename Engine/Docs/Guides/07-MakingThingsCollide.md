# 7. Making Things Collide

**Guide 7 of 12** · Previous: [Reading Input](06-ReadingInput.md) · Next: [Making a Prefab](08-MakingAPrefab.md)

In this guide, the ship collects the coin when they touch.

For this, both need a **collider**, the shape that the physics uses. The coin's collider will be a **sensor**. A sensor notices a touch, but it does not push anything away.

## Before you start

- Make the ship fly, as in [guide 6](06-ReadingInput.md).

## 1. Count the coins

The ship must remember how many coins it has.

1. Open `BShipBehavior.h`.
2. Add this variable below `Speed`:

```cpp
/** How many coins it has */
MPROPERTY(VisibleAnywhere)
int32 Coins = 0;
```

`VisibleAnywhere` shows the number in Details, but nobody can change it there.

## 2. Write the coin's behavior

1. Make `BCoinBehavior.h` in the `Behaviors` folder:

```cpp
#pragma once

#include "CoinPilot/Behaviors/BShipBehavior.h"
#include "Physics2D/Types/FBody2DEvents.h"
#include "World/Behaviors/BBehavior.h"

// A coin that the ship collects when they touch
class BCoinBehavior final : public BBehavior
{
public: // Functions
    void OnSetup() override
    {
        GetEntity().FindOrAddComponent<FBody2DEvents>().OnTouchBegin.Add(this, &BCoinBehavior::OnTouchBegin);
    }

    void OnTouchBegin(const FTouch2D& Touch)
    {
        if (BShipBehavior* Ship = Touch.Other.FindBehavior<BShipBehavior>())
        {
            ++Ship->Coins;
            GetEntity().Destroy();
        }
    }
};
```

`OnSetup` runs one time. It asks the physics to call `OnTouchBegin` when something touches the coin. `Touch.Other` is the entity that touched it. If that entity is a ship, the ship gets one coin and the coin disappears.

2. Save the scene, then press `Ctrl Alt R`.

## 3. Add the colliders

1. Select *Ship*.
2. Add a **Collider 2D** component.
3. Set its **Radius** to `45`.
4. Select *Coin*.
5. Add a **Collider 2D** component.
6. Set its **Radius** to `32`.
7. Switch on **Sensor**.
8. Add the **Coin** behavior.
9. Save the scene.

Sometimes it helps to see the shapes. Turn on **Show > Moving Bodies** in the Viewport for the ship, and **Show > Triggers** for the coin. Here is the ship, with a circle for its collider:

![The ship with a thin circle around it, next to the values of its Collider 2D](Images/Guide-Collide.png)

## 4. Play

1. Press `Alt P`.
2. Click *Ship* in the Outliner, and look at **Coins** in Details.
3. Click the Viewport, then fly into the coin.

The coin disappears, and **Coins** changes to 1.

> [!NOTE]
> Does nothing happen? Make sure that the coin has all three parts: a collider, **Sensor** switched on, and the **Coin** behavior.

## Result

The game has a goal: collect the coin. [Physics 2D](../Technical/Physics2D.md) tells you about walls, gravity and other shapes.

## Next

[Guide 8: Making a Prefab](08-MakingAPrefab.md)
