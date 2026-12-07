#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"

// A command run as the Commands panel shows it
struct FCommandRunView final
{
    /** How long ago it ran, such as "4 min" */
    FString Age{};

    /** Who ran it: the console, or you */
    FStringView Who{};

    /** The tone of who ran it */
    EUITone WhoTone = EUITone::Accent;

    /** The command line */
    FString Line{};

    /** What it did, or why it failed */
    FString Result{};

    /** The tone of the result: an error when it failed */
    EUITone ResultTone = EUITone::Muted;
};
