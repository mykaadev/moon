#pragma once

#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Authoring/Graphs/Types/FGraphPicture.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Graphs/Types/FGraphViewState.h"

// The Reference Viewer's state: every link of the project, and the graph around the picked asset
struct FReferencesData final
{
    /** Every link of the project, read again after a change */
    FAssetLinks Links;

    /** The scan of the assets that Links was read after */
    uint64 ScanCount = UINT64_MAX;

    /** The asset in the middle */
    FAssetId Asset;

    /** The assets shown before it, the last one last */
    TArray<FAssetId> Back;

    /** How many levels of links are shown, 1 or 2 */
    int32 Depth = 1;

    /** True to show what uses the asset */
    bool bUsers = true;

    /** True to show what the asset uses */
    bool bUses = true;

    /** The boxes and the lines; the first box is the picked asset */
    FGraphPicture Picture;

    /** How the panel looks at them */
    FGraphViewState ViewState;

    /** What a delete of the asset breaks */
    FString DeleteText;

    /** What is wrong with the links of the asset; empty when nothing is */
    FString Problem;
};
