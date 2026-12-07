#pragma once

#include "CommandsPanel/CommandsPanelTypes.h"
#include "CoreMinimal.h"
#include "UI/Data/FUIStyle.h"

// The Commands panel's state
struct FCommandsData final
{
    /** How many command runs the panel has shown */
    int32 SeenRuns = 0;
};
