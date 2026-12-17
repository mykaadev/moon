#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Turns an entity without end, such as a fan, a coin or a turning platform. With a Collider 3D and a
// Kinematic Body 3D it turns what stands on it along. It changes only the rotation, so a Mover can move
// the same entity
class MSpinner final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnFixedUpdate(float FixedDeltaTime) override;
    //~ End MBehavior

private: // Variables
    /** How fast it turns about its own forward, right and up axes, in degrees per second */
    MPROPERTY(EditAnywhere, Units("\xC2\xB0/s"),
        Tooltip("About its own forward, right and up axes. About up, a positive speed turns forward toward right"))
    FVector TurnRate = FVector(0.0f, 0.0f, 90.0f);
};