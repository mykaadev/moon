#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/FWidgetStyleSet.h"
#include "GameUI/Types/FWidgetTree.h"

// The widgets of one screen with the styles they draw with
struct FWidgetScreenLook final
{
    /** The widgets; none when the file cannot be read */
    FWidgetTree Tree;

    /** The styles that the widgets name */
    FWidgetStyleSet Styles;
};
