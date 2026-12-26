#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

// The ids of the UI's own panels. Layout files save them, so they never change
struct FUIPanels final
{
    /** The UI Inspector, the widgets of the last frame and the one picked */
    static constexpr FName Inspector = FName("Debug.UIInspector");
};
