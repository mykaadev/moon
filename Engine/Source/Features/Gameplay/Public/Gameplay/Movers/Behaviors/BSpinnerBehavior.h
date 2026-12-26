#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// Turns an entity without end, such as a fan or a coin
class BSpinnerBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnFixedUpdate(float FixedDeltaTime) override;
    //~ End BBehavior

private: // Variables
    /** How fast it turns about its own forward, right and up axes, in degrees per second */
    MPROPERTY(EditAnywhere, Units("\xC2\xB0/s"),
        Tooltip("About its own forward, right and up axes. About up, a positive speed turns forward toward right"))
    FVector TurnRate = FVector(0.0f, 0.0f, 90.0f);
};