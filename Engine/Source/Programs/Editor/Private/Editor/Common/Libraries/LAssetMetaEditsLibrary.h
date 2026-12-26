#pragma once

#include "Core/CoreMinimal.h"

// Changes of the head of an asset's file, each one step that undo takes back
class LAssetMetaEditsLibrary final
{
public: // Functions
    LAssetMetaEditsLibrary() = delete;

    /** Runs Edit on what the head of Asset says now and saves it as a change titled Title */
    [[nodiscard]] static TResult<void> Change(class MEditor& Editor, const struct FAssetId& Asset, FStringView Title,
        const TFunction<void(struct FAssetMeta& Meta)>& Edit);
};
