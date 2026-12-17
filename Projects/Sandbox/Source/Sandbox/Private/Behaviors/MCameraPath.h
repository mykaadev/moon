#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Flies its entity along a straight line at a steady speed for steady benchmarks
class MCameraPath final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnFixedUpdate(float FixedDeltaTime) override;
    //~ End MBehavior

private: // Variables
    /** How far it flies each second, along each axis of the world */
    MPROPERTY(EditAnywhere, Units("cm/s"))
    FVector Velocity = FVector(1000.0f, 0.0f, 0.0f);
};
