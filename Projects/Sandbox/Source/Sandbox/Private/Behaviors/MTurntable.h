#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Turns its entity around the world's up axis at a steady speed, such as a sun whose shadows never stand still
class MTurntable final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnFixedUpdate(float FixedDeltaTime) override;
    //~ End MBehavior

private: // Variables
    /** How far it turns each second */
    MPROPERTY(EditAnywhere, Units("deg"))
    float DegreesPerSecond = 10.0f;
};
