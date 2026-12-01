#pragma once

#include "CoreMinimal.h"
#include "Settings/MSettings.h"

// The Agent Session's state: the one source of truth for the tool, which only its library reads and writes
struct FAgentData final
{
    /** What an agent may do without asking: ask, destructive or all; a user setting */
    TSetting<FString> Policy;
};
