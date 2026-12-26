#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// Flies its entity along a straight line at a steady speed for steady benchmarks
class BCameraPathBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnFixedUpdate(float FixedDeltaTime) override;
    //~ End BBehavior

private: // Variables
    /** How far it flies each second, along each axis of the world */
    MPROPERTY(EditAnywhere, Units("cm/s"))
    FVector Velocity = FVector(1000.0f, 0.0f, 0.0f);
};
