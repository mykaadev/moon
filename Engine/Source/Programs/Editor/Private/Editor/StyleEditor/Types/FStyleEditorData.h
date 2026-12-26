#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "GameUI/Types/FWidgetStyleSet.h"

// The style editor's state. Its library writes it; its view reads it to draw
struct FStyleEditorData final
{
    /** The .style file that is open */
    FAssetId Asset;

    /** Why the file cannot be read; empty when it can */
    FString Problem;

    /** The styles, with a change that is being made */
    FWidgetStyleSet Set;

    /** The chosen style, by its place, or IndexNone */
    int32 Selected = IndexNone;

    /** True when the file does not have the last change yet */
    bool bChanged = false;
};
