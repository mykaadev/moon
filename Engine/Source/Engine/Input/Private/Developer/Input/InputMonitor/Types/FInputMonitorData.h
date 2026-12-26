#pragma once

#include "Core/CoreMinimal.h"
#include "Input/Types/InputTypes.h"

// The Input Monitor's state: the newest action events. Only the LInputMonitorLibrary library writes it
struct FInputMonitorData final
{
    /** The most events kept */
    static constexpr int32 MaxEvents = 60;

    /** The newest events, oldest first */
    TArray<FInputActionEvent> Events;
};
