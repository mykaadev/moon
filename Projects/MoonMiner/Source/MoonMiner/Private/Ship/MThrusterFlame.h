#pragma once

#include "CoreMinimal.h"
#include "Ship/MShipController.h"
#include "World/MBehavior.h"
#include "World/TBehaviorRef.h"

// When a thruster's flame shows
enum class EThrusterFiring : uint8
{
    Thrust,    // while the engine pushes the ship forward
    TurnLeft,  // while the ship turns left
    TurnRight, // while the ship turns right
};

// Shows one of the ship's flames while its controller fires that way: the main flame while it
// thrusts, a side puff while it turns. A ship holds one for each flame
class MThrusterFlame final : public MBehavior
{
public: // Functions
    /** Draws after the ship has moved */
    MThrusterFlame();

    /** Finds the flame */
    void OnSetup() override;

    /** Finds the flame again after Flame changes */
    void OnValidate() override;

    /** Shows the flame while the controller fires this way */
    void OnUpdate(float DeltaTime) override;

    /** Hides the flame */
    void OnDisable() override;

public: // Variables
    /** The controller whose firing shows the flame */
    MPROPERTY(EditAnywhere)
    TBehaviorRef<MShipController> Controller{};

    /** The flame's entity under this one, by child names, such as "Look/Flame" */
    MPROPERTY(EditAnywhere)
    FString Flame{};

    /** When the flame shows */
    MPROPERTY(EditAnywhere)
    EThrusterFiring FiresWhen = EThrusterFiring::Thrust;

    /** Seconds the flame stays after the firing stops, so a tap still shows */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Linger = 0.0f;

private:
    /** Shows or hides the flame */
    void SetShown(bool bShown);

private: // Variables
    /** The flame's entity, or an invalid one when Flame names none */
    MEntity FlameEntity{};

    /** Seconds the flame still shows */
    float ShownFor = 0.0f;
};
