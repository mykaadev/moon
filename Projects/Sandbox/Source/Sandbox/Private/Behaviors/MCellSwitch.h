#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Switches the cell its entity's Static Mesh shows once a set time has passed, as a sign that
// changes its picture: a test of how a still mesh's new cell reaches its picture and its shadow
class MCellSwitch final : public MBehavior
{
public: // Functions
    /** Counts the time and switches the cell once it has passed */
    void OnUpdate(float DeltaTime) override;

private: // Variables
    /** The cell to show, counted across then down from 0 */
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 Cell = 1;

    /** How long after the start to switch, in seconds */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("s"))
    float AfterSeconds = 1.0f;

    /** The seconds since the start, until the switch */
    float Elapsed = 0.0f;

    /** True once the cell has been switched */
    bool bSwitched = false;
};
