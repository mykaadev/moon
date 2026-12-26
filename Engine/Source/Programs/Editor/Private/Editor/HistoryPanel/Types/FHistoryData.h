#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/HistoryPanel/Types/HistoryPanelTypes.h"

// The History panel's state
struct FHistoryData final
{
    /** The transactions that show their commands, by when they were made */
    TArray<double> Expanded;
};
