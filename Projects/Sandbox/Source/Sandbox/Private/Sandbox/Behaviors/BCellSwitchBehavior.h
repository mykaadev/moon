#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// Switches its entity's Static Mesh cell after a set time, to test how it reaches the picture
class BCellSwitchBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnUpdate(float DeltaTime) override;
    //~ End BBehavior

private: // Variables
    /** The cell to show, counted across then down from 0 */
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 Cell = 1;

    /** How long after the start to switch, in seconds */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("s"))
    float AfterSeconds = 1.0f;

    /** The seconds since the start, until just past the switch */
    float Elapsed = 0.0f;
};
