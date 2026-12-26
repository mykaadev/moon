#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/EditorRegistries/Types/FPlacedEntity.h"

// What the editor shows of animation sets outside of their window
class LAnimationAssetsLibrary final
{
public: // Functions
    LAnimationAssetsLibrary() = delete;

    /** The character that the graph Entry puts into a scene, with the layers of its set */
    [[nodiscard]] static TOptional<FPlacedEntity> GetPlacedGraph(class IEditorContext& Editor, const struct FAssetEntry& Entry);

    /** Shows the first picture of the set of the graph Entry, or its model, in View */
    static void DescribeGraph(IEditorContext& Editor, const FAssetEntry& Entry, struct FAssetThumbnailView& View);

    /** The character that the set Entry puts into a scene: its model with an Animator, or a sprite with one and a child for each other layer */
    [[nodiscard]] static TOptional<FPlacedEntity> GetPlaced(IEditorContext& Editor, const FAssetEntry& Entry);

    /** Shows the first picture of the set Entry, or its model, in View */
    static void Describe(IEditorContext& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View);

    /** The sequences of the set that lies beside the field Row */
    [[nodiscard]] static TOptional<TArray<FString>> GetSequences(IEditorContext& Editor, const struct FPropertyRowView& Row);

    /** The layers of the Animator on the selected entity, or on its parent */
    [[nodiscard]] static TOptional<TArray<FString>> GetLayers(IEditorContext& Editor, const FPropertyRowView& Row);

private: // Functions
    /** The model of Set with an Animator, or a sprite with one and a child for each other layer. It is named Name */
    [[nodiscard]] static FPlacedEntity MakeCharacter(FStringView Name, const struct FAnimationSet& Set);

    /** Shows the first picture of Set, or its model, in View */
    static void DescribeSet(IEditorContext& Editor, const FAnimationSet& Set, FAssetThumbnailView& View);
};
