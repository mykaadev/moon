#pragma once

#include "CoreMinimal.h"
#include "HistoryPanel/HistoryPanelTypes.h"

// The History panel's state: the one source of truth for the tool, which only its library reads and writes
struct FHistoryData final
{
    /** The transactions that show their commands, by when they were made */
    TArray<double> Expanded{};
};
