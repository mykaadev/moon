#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"

#if !ENGINE_BUILD_SHIPPING

// The Input panel's state: the newest action events. Only the FDeveloperInput library writes it
struct FDeveloperInputData final
{
    /** The most events kept */
    static constexpr int32 MaxEvents = 60;

    /** True between Start and Stop */
    bool bStarted = false;

    /** The newest events, oldest first */
    TArray<FInputActionEvent> Events;
};

// The actions of the Input panel, sorted by how it shows them
struct FDeveloperInputActions final
{
    /** The two-axis actions, drawn as pads */
    TArray<FInputActionInfo> Pads;

    /** Every other action, drawn as a lamp */
    TArray<FInputActionInfo> Lamps;
};

#endif
