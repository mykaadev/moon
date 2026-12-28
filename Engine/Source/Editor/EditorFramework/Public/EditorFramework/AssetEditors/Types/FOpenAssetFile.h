#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// What every editor of an asset file knows about its file. The state of such an editor is made from it and adds what the file holds
struct FOpenAssetFile
{
    /** The file that is open */
    FAssetId Asset;

    /** Why the file cannot be read; empty when it can */
    FString Problem;

    /** True when the asset belongs to a module, so that only a copy of it can change */
    bool bReadOnly = false;

    /** Set it when something changed; true until the file has the change */
    bool bChanged = false;

    /** What the history calls the change, such as "Turn Jump"; empty for "Change" and the name of the asset */
    FString Title;
};
