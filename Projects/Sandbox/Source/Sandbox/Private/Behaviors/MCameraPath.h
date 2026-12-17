#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Flies its entity along a straight line at a steady speed, one fixed step at a time, so a
// benchmark sees the same frames on every machine. The Sandbox runs it only while it measures
// a scene; otherwise the camera stays where the scene put it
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
