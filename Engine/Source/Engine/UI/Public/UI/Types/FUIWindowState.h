#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/UITypes.h"

// How a floating window shows, and the place it goes back to
struct FUIWindowState final
{
    /** Whether it is rolled up to its title bar, or fills the main window */
    EUIWindowSize Size = EUIWindowSize::Normal;

    /** The corner it goes back to, in points */
    FVector2 Position;

    /** The size it goes back to, in points */
    FVector2 Extent;

    /** The sizes its docks go back to, by dock node */
    TMap<uint32, FVector2> DockSizes;
};
