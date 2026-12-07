#pragma once

#include "CoreMinimal.h"
#include "HistoryPanel/HistoryPanelTypes.h"

// The History panel's state
struct FHistoryData final
{
    /** The transactions that show their commands, by when they were made */
    TArray<double> Expanded{};
};
