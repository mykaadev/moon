#pragma once

#include "CoreMinimal.h"

// Changes of an asset's .meta file, each one step that undo takes back
class FAssetMetaEdits final
{
public: // Functions
    FAssetMetaEdits() = delete;

    /** Runs Edit on what the .meta of Asset says now and saves it as a change titled Title */
    [[nodiscard]] static TResult<void> Change(class MEditor& Editor, const struct FAssetId& Asset, FStringView Title,
        const TFunction<void(struct FAssetMeta& Meta)>& Edit);
};
