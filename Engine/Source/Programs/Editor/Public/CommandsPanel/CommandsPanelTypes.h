#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"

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
