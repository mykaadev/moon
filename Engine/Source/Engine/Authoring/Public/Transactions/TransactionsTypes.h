#pragma once

#include "Commands/CommandsTypes.h"
#include "CoreMinimal.h"

// One change that can be undone, as History lists it
struct FTransactionInfo final
{
    /** What it did, for people, such as "Delete" */
    FString Title{};

    /** Who made it */
    EChangeSource Source = EChangeSource::Editor;

    /** When it was made, in seconds on the trace clock (FTrace::Now), which starts with the program */
    double Time = 0.0;

    /** The commands it ran, as they would be typed, in order */
    TArray<FString> Commands{};
};
