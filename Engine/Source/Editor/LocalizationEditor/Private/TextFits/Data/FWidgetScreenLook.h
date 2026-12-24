#pragma once

#include "CoreMinimal.h"
#include "GameUI/Data/FWidgetStyleSet.h"
#include "GameUI/Data/FWidgetTree.h"

// The widgets of one screen with the styles they draw with
struct FWidgetScreenLook final
{
    /** The widgets; none when the file cannot be read */
    FWidgetTree Tree;

    /** The styles that the widgets name */
    FWidgetStyleSet Styles;
};
