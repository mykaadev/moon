#pragma once

#include "CoreMinimal.h"

class MAssetTypes;

// Turns each content file of a registered type into an asset file
class FAssetImporter final
{
public: // Functions
    FAssetImporter() = delete;

    /** Takes back a crashed change, then imports new files in Content */
    static TResult<int32> ImportNewFiles(FStringView ContentDirectory, const MAssetTypes& AssetTypes);
};
