#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIStyle.h"
#include "CommandsPanel/CommandsPanelTypes.h"

// The Commands panel's state: the one source of truth for the tool, which only its library reads and writes
struct FCommandsData final
{
    /** How many command runs the panel has shown */
    int32 SeenRuns = 0;
};
