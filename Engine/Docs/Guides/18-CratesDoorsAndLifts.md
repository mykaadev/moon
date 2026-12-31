# 18. Crates, Doors and Lifts

**Guide 18 of 26** · Previous: [Models and Materials](17-ModelsAndMaterials.md) · Next: [Making the Land](19-MakingTheLand.md)

In this guide, you use the 3D physics. The player pushes a crate, rides on a lift, walks through a door that opens by itself, and kicks what is in the way.

Two components make a thing solid. A **collider** gives it a shape that others touch. A **body** lets it move:

| Type of body | What moves it | Use it for |
| --- | --- | --- |
| No body | Nothing | Walls and floors |
| `Dynamic` | Gravity, and everything that hits it | Crates and balls |
| `Kinematic` | Only your code. It pushes others | Lifts, doors and the player |

## Before you start

- Make a player that walks, as in [guide 14](14-WalkingAround.md).
- The door goes into the house from [guide 15](15-BuildingRooms.md). Without a house, put it on the open ground.

## 1. Make a crate that falls

The parts in `Blockout/Prefabs` have a collider already, so a crate needs only a body.

1. Drag `Block` from `Blockout/Prefabs` in the Content Browser into the Viewport.
2. Press `F2` and call it `Crate`. If you made the material `Wood` in [guide 17](17-ModelsAndMaterials.md), set it as the **Material** in **Static Mesh**.
3. Set the third number of its **Location** to `300`, so that it hangs in the air.
4. Add a **Body 3D** component.
5. Set **Density** in **Collider 3D** to `100`. The crate is one cubic meter, so it weighs 100 kg. With the default, `1000`, it is as heavy as water, and too heavy for the player.
6. Press `Alt P`.

The crate falls. Walk into it, and the player pushes it.

7. Press `Escape`, and make two more with `Ctrl D`. Put one on top of another.

## 2. Make a lift

A **Mover** moves its entity between two places. It is a behavior of the engine, so you do not write code.

1. Drag another `Block` into the scene and call it `Lift`.
2. Set its **Scale** to `2`, `2`, `0.2`, and its **Material** to `Moving`.
3. Add a **Body 3D** and set **Type** to `Kinematic`.
4. Add a **Mover**. **End Offset** is `0`, `0`, `300`: the lift goes up three meters.
5. Play, and step on the lift.

It carries the player, and also a crate.

## 3. Make the door

The door is a mover too, but it waits for the player.

1. Drag another `Block` into the scene and call it `Door`.
2. Set its **Scale** to `0.2`, `1`, `2`, and put it into the opening of the house.
3. Add a **Body 3D** with the type `Kinematic`.
4. Add a **Mover**. Set **End Offset** to `0`, `0`, `-199`, so that the door goes into the ground. Set **Travel Time** to `0.6`, and turn **Loops** off.

Something must notice the player. A **sensor** is a collider that stops nothing, and only tells you what is inside it.

5. Press `Ctrl Shift N` for an empty entity, and call it `DoorSensor`.
6. Put it at the door. Add a **Collider 3D**, set **Shape** to `Box` and **Size** to `400`, `200`, `200`, and turn on **Sensor**.

## 4. Open it from code

If Island has no code yet, click **Development** and select **Add C++ Code and Restart**, as in [guide 5](05-YourFirstBehavior.md#1-add-code-to-the-project).

1. Make the folder `Island/Behaviors` in `Source/Island/Private`, and the file `BDoorSensorBehavior.h` in it:

```cpp
#pragma once

#include "Gameplay/Characters/Behaviors/BPlayerControlBehavior.h"
#include "Gameplay/Movers/Behaviors/BMoverBehavior.h"
#include "Physics3D/Types/FBody3DEvents.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Objects/MWorld.h"
#include "World/Types/TBehaviorRef.h"

// Opens a door while the player is near it
class BDoorSensorBehavior final : public BBehavior
{
public: // Functions
    void OnSetup() override
    {
        FBody3DEvents& Events = GetEntity().FindOrAddComponent<FBody3DEvents>();
        Events.OnTouchBegin.Add(this, &BDoorSensorBehavior::OnTouchBegin);
        Events.OnTouchEnd.Add(this, &BDoorSensorBehavior::OnTouchEnd);
    }

    void OnTouchBegin(const FTouch3D& Touch)
    {
        BMoverBehavior* const Mover = Door.Resolve(GetWorld());
        if (Mover != nullptr && Touch.Other.FindBehavior<BPlayerControlBehavior>() != nullptr)
        {
            Mover->GoToEnd();
        }
    }

    void OnTouchEnd(FEntity Other)
    {
        BMoverBehavior* const Mover = Door.Resolve(GetWorld());
        if (Mover != nullptr && Other.FindBehavior<BPlayerControlBehavior>() != nullptr)
        {
            Mover->GoToStart();
        }
    }

public: // Variables
    /** The door, which needs a Mover */
    MPROPERTY(EditAnywhere)
    TBehaviorRef<BMoverBehavior> Door;
};
```

The physics calls the two functions when something goes into the sensor and when it leaves. A crate also does that, so the code looks for a **Player Control**. `TBehaviorRef` is a field where you select an entity that has a certain behavior, here a **Mover**.

2. Save the scene, then press `Ctrl Alt R`.
3. Add **Door Sensor** to the entity `DoorSensor`, and set its **Door** to `Door`.
4. Play, and walk to the door.

## 5. Kick with a ray

A **ray** is a line that finds the first collider on its way. Shots, a view line and a kick all work like this.

1. Open `Play` in the folder `Input` of the Content Browser. Click **+** above the actions, type `Kick`, press `Enter`, then press `F`.
2. Make `BKickBehavior.h` beside the other file:

```cpp
#pragma once

#include "Input/Subsystems/SInputSubsystem.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Objects/MWorld.h"

// Kicks what is in front of the player
class BKickBehavior final : public BBehavior
{
public: // Functions
    void OnSetup() override
    {
        Input = GetWorld().FindSubsystem<SInputSubsystem>();
        if (Input != nullptr)
        {
            KickAction = Input->FindAction("Kick");
        }
    }

    void OnUpdate(float /*DeltaTime*/) override
    {
        SPhysics3DSubsystem* const Physics = GetWorld().FindSubsystem<SPhysics3DSubsystem>();
        if (Input == nullptr || Physics == nullptr || !Input->WasActionPressed(KickAction))
        {
            return;
        }

        // A line from the knees, along the way that the player faces
        const FTransform Feet = GetEntity().ComputeWorldTransform();
        const FVector Forward = Feet.Rotation.RotateVector(FVector::Forward());
        const FVector Start = Feet.Location + FVector::Up() * 50.0f;
        const TOptional<FHit3D> Hit = Physics->CastRay(Start, Start + Forward * Reach, GetEntity());
        if (Hit.IsSet())
        {
            const FVector Push = (Forward + FVector::Up() * 0.6f) * Strength;
            Physics->AddImpulseAt(Hit->Entity, Push, Hit->Point);
        }
    }

public: // Variables
    /** How far the foot reaches, in centimeters */
    MPROPERTY(EditAnywhere)
    float Reach = 150.0f;

    /** How hard it kicks, in kilograms times centimeters per second */
    MPROPERTY(EditAnywhere)
    float Strength = 50000.0f;

private: // Variables
    /** The player's input, or null where there is none */
    SInputSubsystem* Input = nullptr;

    /** The action that kicks */
    FInputActionId KickAction;
};
```

`CastRay` leaves out the player, its third argument. When the ray hits something, `AddImpulseAt` pushes it at that point, so the crate also turns. Walls have no `Dynamic` body, and the push does nothing to them.

3. Save the scene, then press `Ctrl Alt R`.
4. Select `Player` and add **Kick**.
5. Save, play, walk up to a crate and press `F`.

> [!TIP]
> To see the shapes of the physics, turn on **Show > Moving Bodies** and **Show > Triggers** in the Viewport.

## Result

![Crates of planks, the player, the house with an orange door, and the lift beside it](Images/Guide-Physics.png)

Things fall, move and react to the player. [3D Physics](../Technical/Physics3D.md) shows the other shapes, hinges and wheels, and [Gameplay Parts](../Technical/Gameplay.md) lists the ready-made behaviors.

## Next

[Guide 19: Making the Land](19-MakingTheLand.md)
