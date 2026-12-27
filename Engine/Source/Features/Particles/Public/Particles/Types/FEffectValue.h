#pragma once

#include "Core/CoreMinimal.h"

// A number of an effect that a game can set while it plays, such as Heat
struct MSTRUCT(DisplayName("Value")) FEffectValue final
{
    /** What numbers of the effect and the game call it by */
    MPROPERTY(EditAnywhere, Tooltip("Numbers of the effect, and the game, find it by this name"))
    FString Name;

    /** What it is until a game sets it */
    MPROPERTY(EditAnywhere, Tooltip("What it is until the game sets it"))
    float Number = 1.0f;
};
