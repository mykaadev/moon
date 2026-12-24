#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "EditorRegistries/Data/FPlacedEntity.h"

// What the editor shows of animation sets outside of their window
class FAnimationAssets final
{
public: // Functions
    FAnimationAssets() = delete;

    /** The character that the blueprint Entry puts into a scene, with the layers of its set */
    [[nodiscard]] static TOptional<FPlacedEntity> GetPlacedBlueprint(class MEditorContext& Editor, const struct FAssetEntry& Entry);

    /** Shows the first picture of the set of the blueprint Entry in View */
    static void DescribeBlueprint(MEditorContext& Editor, const FAssetEntry& Entry, struct FAssetThumbnailView& View);

    /** The character that the set Entry puts into a scene: a sprite with an Animator, and a child for each other layer */
    [[nodiscard]] static TOptional<FPlacedEntity> GetPlaced(MEditorContext& Editor, const FAssetEntry& Entry);

    /** Shows the first picture of the set Entry in View */
    static void Describe(MEditorContext& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View);

    /** The sequences of the set that lies beside the field Row */
    [[nodiscard]] static TOptional<TArray<FString>> GetSequences(MEditorContext& Editor, const struct FPropertyRowView& Row);

    /** The layers of the Animator on the selected entity, or on its parent */
    [[nodiscard]] static TOptional<TArray<FString>> GetLayers(MEditorContext& Editor, const FPropertyRowView& Row);

private: // Functions
    /** A sprite named Name with an Animator, and a child for each other layer of Set */
    [[nodiscard]] static FPlacedEntity MakeCharacter(FStringView Name, const struct FAnimationSet& Set);

    /** Shows the first picture of Set in View */
    static void DescribeSet(MEditorContext& Editor, const FAnimationSet& Set, FAssetThumbnailView& View);
};
