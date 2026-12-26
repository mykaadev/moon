#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// Turns its entity around the world's up axis at a steady speed, such as a sun whose shadows never stand still
class BTurntableBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnFixedUpdate(float FixedDeltaTime) override;
    //~ End BBehavior

private: // Variables
    /** How far it turns each second */
    MPROPERTY(EditAnywhere, Units("deg"))
    float DegreesPerSecond = 10.0f;
};
