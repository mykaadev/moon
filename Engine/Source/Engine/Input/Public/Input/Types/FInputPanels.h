#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

// The ids of the input's own panels. Layout files save them, so they never change
struct FInputPanels final
{
    /** The Input Monitor, the keys, buttons and actions as they change */
    static constexpr FName Monitor = FName("Debug.Input");
};
