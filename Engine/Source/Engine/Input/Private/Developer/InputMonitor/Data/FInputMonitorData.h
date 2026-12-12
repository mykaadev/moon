#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"

// The Input Monitor's state: the newest action events. Only the FInputMonitor library writes it
struct FInputMonitorData final
{
    /** The most events kept */
    static constexpr int32 MaxEvents = 60;

    /** The newest events, oldest first */
    TArray<FInputActionEvent> Events;
};

// The actions of the Input Monitor, sorted by how it shows them
struct FInputMonitorActions final
{
    /** The two-axis actions, drawn as pads */
    TArray<FInputActionInfo> Pads;

    /** Every other action, drawn as a lamp */
    TArray<FInputActionInfo> Lamps;
};
