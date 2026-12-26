#pragma once

#include "Core/CoreMinimal.h"
#include "Input/Types/InputTypes.h"

// The actions of the Input Monitor, sorted by how it shows them
struct FInputMonitorActions final
{
    /** The two-axis actions, drawn as pads */
    TArray<FInputActionInfo> Pads;

    /** Every other action, drawn as a lamp */
    TArray<FInputActionInfo> Lamps;
};
