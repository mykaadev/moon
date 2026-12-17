#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Switches its entity's Static Mesh cell after a set time, to test how it reaches the picture
class MCellSwitch final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnUpdate(float DeltaTime) override;
    //~ End MBehavior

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
