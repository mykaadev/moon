# 7. Making Things Collide

**Guide 7 of 12** · Previous: [6. Your First Behavior](06-YourFirstBehavior.md) · Next: [8. Making a Prefab](08-MakingAPrefab.md)

You will give a ship and a wall bodies so they bump, add gravity, and make a pickup that a behavior removes when the ship touches it.

You need: a scene with a ship picture and a rock picture in it (guide 5).

## 1. Give the ship a body

Select the ship. In Details, press **Add → Body 2D**, then **Add → Collider 2D**.

![A rock's Body 2D and Collider 2D in Details, its circle drawn in the view](../Images/Guide-Collide.png)

- **Body 2D** makes it move. **Type** says how: `Dynamic` bounces off what it touches, `Kinematic` moves only at its velocity and pushes others, `Static` never moves.
- **Collider 2D** is the shape it touches with: a circle or a box. Set **Radius** to about half the picture.

To see the shapes, open the view's **Show** menu and tick **Physics → Moving Bodies** and **Static Colliders**.

## 2. Add a wall

Put the rock to the right of the ship, and add only a **Collider 2D** to it. Without a body, a collider is a wall that never moves.

Set the ship's **Body 2D → Velocity** to `200, 0` and press **Play**: the ship flies right and stops at the rock. Set the ship's **Collider 2D → Restitution** to `0.8` to make it bounce.

## 3. Turn on gravity

Gravity belongs to the scene. Open **World Settings → Physics 2D** and set **Gravity**:

| Scene | Gravity |
| --- | --- |
| Top-down, the default | `0, 0` |
| Side view: **World Settings → Plane** set to `Side` | `0, -980` |

A body's **Gravity Scale** says how strongly it is pulled: `0` floats.

The physics steps at a fixed rate, apart from the frames, and takes from the world only what changed since its last step: [Inside the physics](../Reference/Physics2D.md#inside-the-physics) shows the flow. A 3D body works the same way, with more to it: [3D](../Reference/Physics3D.md#inside-the-physics).

## 4. React to a touch

Make the rock a pickup: tick its collider's **Sensor**. A sensor stops nothing; it only notices what goes into it. Then add this behavior to it:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Physics2D/Components/Physics2DComponents.h"
#include "World/MBehavior.h"
#include "World/MWorld.h"

// A pickup that disappears when a body goes into it
class MPickup final : public MBehavior
{
public: // Functions
    /** Listens for bodies going into the pickup */
    void OnSetup() override
    {
        GetEntity().FindOrAdd<FBody2DEvents>().OnTouchBegin.Add(this, &MPickup::OnTouchBegin);
    }

private:
    /** Takes the pickup away */
    void OnTouchBegin(const FTouch2D& Touch)
    {
        Taker = Touch.Other;
        GetWorld().DestroyEntity(GetEntity());
    }

    /** The entity that took it */
    MEntity Taker;
};
```

- `OnTouchBegin` fires right after the physics step in which the touch began. `OnTouchEnd` fires when it ends.
- `FTouch2D` holds the other entity, the point and the direction of the touch.
- You never unbind: a removed behavior's bindings go on their own, and a switched-off behavior hears nothing.

Register it as in guide 6, rebuild, and fly the ship into the rock.

Moon Miner's debris does the same: `MDebris` hits the ship from `OnTouchBegin` and stops when `OnTouchEnd` says the ship left.

## Next

[Physics 2D](../Reference/Physics2D.md) has every setting. [8. Making a Prefab](08-MakingAPrefab.md) turns the rock into a reusable prefab.
