#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIStyle.h"

// A command run as the Commands panel shows it
struct FCommandRunView final
{
    FString Age{};
    FStringView Who{};
    EUITone WhoTone = EUITone::Accent;
    FString Line{};
    FString Result{};
    EUITone ResultTone = EUITone::Muted;
};

// The Commands panel's state: the one source of truth for the tool, which only its library reads and writes
struct FCommandsData final
{
    /** How many command runs the panel has shown */
    int32 SeenRuns = 0;
};
