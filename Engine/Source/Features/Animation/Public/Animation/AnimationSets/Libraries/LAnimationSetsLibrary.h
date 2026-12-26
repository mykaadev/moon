#pragma once

#include "Animation/AnimationSets/Types/FAnimationSet.h"
#include "Core/CoreMinimal.h"
#include "World/Flipbooks/Types/FFlipbook.h"

// The arithmetic of animation sets: which picture is due
class LAnimationSetsLibrary final
{
public: // Functions
    LAnimationSetsLibrary() = delete;

    /** The sequence Name of Set, or null */
    [[nodiscard]] static const FAnimationSequence* FindSequence(const FAnimationSet& Set, FStringView Name);

    /** The direction of Sequence that is nearest to Facing, a way on the plane of the scene. Between two it stays at Now, and without a length too */
    [[nodiscard]] static int32 FindDirection(const FAnimationSequence& Sequence, FVector2 Facing, int32 Now);

    /** The picture of Sequence for Layer and Direction, or that of the nearest direction that has one; null when the layer has none */
    [[nodiscard]] static const FSequencePicture* FindPicture(const FAnimationSequence& Sequence, FStringView Layer, int32 Direction);

    /** The name that the pictures of the layer Layer of Set hold: empty for the first one */
    [[nodiscard]] static FStringView GetLayerKey(const FAnimationSet& Set, FStringView Layer);

    /** How far in front of the first layer the layer Layer of Set lies when it shows Picture, which may be null. A Picture with an Order lies between two layers */
    [[nodiscard]] static int32 GetPart(const FAnimationSet& Set, FStringView Layer, const FSequencePicture* Picture);

    /** The names that the pictures of each layer of Set hold, the first one empty */
    [[nodiscard]] static TArray<FString> GetLayerKeys(const FAnimationSet& Set);

    /** How long one round of Flipbook takes, in seconds */
    [[nodiscard]] static float GetLength(const FFlipbook& Flipbook);

    /** The frame of Flipbook at Share of its round, from 0 to 1, by its place, or IndexNone without frames */
    [[nodiscard]] static int32 GetFrameAt(const FFlipbook& Flipbook, float Share);

    /** Own with everything of Base that it does not have itself */
    [[nodiscard]] static FAnimationSet Merge(const FAnimationSet& Base, const FAnimationSet& Own);
};
