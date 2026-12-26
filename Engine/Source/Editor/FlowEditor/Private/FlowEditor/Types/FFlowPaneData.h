#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// The state of the panel beside a flow
struct FFlowPaneData final
{
    /** The flow */
    FAssetId Asset;

    /** The numbers of its runs in the game that plays, in the order they were started */
    TArray<int32> Runs;

    /** The run that shows; 0 for none */
    int32 Run = 0;

    /** The signal that a person writes to send */
    FString Signal;
};
