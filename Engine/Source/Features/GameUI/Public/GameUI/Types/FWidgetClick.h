#pragma once

#include "Core/CoreMinimal.h"

// A click on a button of a screen, which the game hears in the same frame or the next
struct FWidgetClick final
{
    /** The name of the button; empty for no click */
    FString Button;

    /** The application's frame that drew the screen with this click */
    uint64 Frame = 0;

    /** The button for a game that asks in the frame Now; empty when the screen was not drawn since the frame before */
    [[nodiscard]] const FString& GetButton(uint64 Now) const
    {
        static const FString None;
        return Now - Frame <= 1 ? Button : None;
    }
};
