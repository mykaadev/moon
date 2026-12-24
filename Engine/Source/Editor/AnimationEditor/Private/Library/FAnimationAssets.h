#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "EditorRegistries/Data/FPlacedEntity.h"

// What the editor shows of animation sets outside of their window
class FAnimationAssets final
{
public: // Functions
    FAnimationAssets() = delete;

    /** The character that the set Entry puts into a scene: a sprite with an Animator, and a child for each other layer */
    [[nodiscard]] static TOptional<FPlacedEntity> GetPlaced(class MEditorContext& Editor, const struct FAssetEntry& Entry);

    /** Shows the first picture of the set Entry in View */
    static void Describe(MEditorContext& Editor, const FAssetEntry& Entry, struct FAssetThumbnailView& View);

    /** The sequences of the set that lies beside the field Row */
    [[nodiscard]] static TOptional<TArray<FString>> GetSequences(MEditorContext& Editor, const struct FPropertyRowView& Row);

    /** The layers of the Animator on the selected entity, or on its parent */
    [[nodiscard]] static TOptional<TArray<FString>> GetLayers(MEditorContext& Editor, const FPropertyRowView& Row);
};
