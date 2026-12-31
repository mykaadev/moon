#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/GameUITypes.h"

// A mouse button or a finger that holds a widget, for as long as it is down
struct FWidgetHold final
{
    /** The box of the widget, in points from the corner of the canvas */
    FWidgetRect Rect;

    /** Where it went down, in points from the corner of the canvas */
    FVector2 Start;

    /** Where it is, in points from the corner of the canvas */
    FVector2 Position;

    /** Points per unit of the screen */
    float Scale = 1.0f;
};
