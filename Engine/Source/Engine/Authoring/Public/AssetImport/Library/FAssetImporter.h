#pragma once

#include "CoreMinimal.h"

class MAssetTypes;

// Gives each content file of a registered type without a .meta file one
class FAssetImporter final
{
public: // Functions
    FAssetImporter() = delete;

    /** Takes back a crashed change, then makes missing .meta files */
    static TResult<int32> ImportNewFiles(FStringView ContentDirectory, const MAssetTypes& AssetTypes);
};
