#pragma once

#include "Core/CoreMinimal.h"

// One row of the UI inspector's widget tree, as the panel draws it
struct FUIInspectorRow final
{
    /** The index of the row's widget in the frame's records */
    int32 Widget = 0;

    /** How many containers hold it */
    int32 Depth = 0;

    /** True when other widgets are inside it */
    bool bHasChildren = false;

    /** True when its children show below it */
    bool bOpen = false;

    /** True for the picked widget */
    bool bSelected = false;

    /** The keys of its path, which the folds of FUIInspectorData use */
    FString PathKey;
};
