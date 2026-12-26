#pragma once

#include "Core/CoreMinimal.h"

// What the Physics panel keeps between frames
struct FPhysicsPanelData final
{
    /** The text the bodies and contacts are filtered by */
    FString Search;

    /** True to list only the bodies that move now */
    bool bAwakeOnly = false;
};
