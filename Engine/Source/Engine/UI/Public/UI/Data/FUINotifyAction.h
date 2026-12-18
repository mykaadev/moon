#pragma once

#include "CoreMinimal.h"

// The button of a notice, such as Keep or Show Shared Game
struct FUINotifyAction final
{
    /** What the button says; empty for a notice without one */
    FString Label;

    /** What a click does, after which the notice goes */
    TFunction<void()> Run;
};
