#pragma once

#include "Core/CoreMinimal.h"

// What one layer of a character shows in place of what the rest of it does
struct FAnimationLayerOutput final
{
    /** The layer of the set */
    FString Layer;

    /** The memory whose sequence it shows, by its place in CAnimationGraphStateComponent::Memories */
    int32 Play = IndexNone;

    /** Where it looks; not set for where the rest does */
    TOptional<FVector2> Facing;
};

// What passes through a link of an animation graph: which sequence shows, and where the character looks
struct FAnimationOutput final
{
public: // Functions
    /** What Layer shows on its own, or null when it shows what the rest does */
    [[nodiscard]] const FAnimationLayerOutput* FindLayer(FStringView Layer) const
    {
        return Layers.FindByPredicate([Layer](const FAnimationLayerOutput& Each) { return Each.Layer == Layer; });
    }

public: // Variables
    /** The memory whose sequence shows, by its place in CAnimationGraphStateComponent::Memories; IndexNone for nothing new */
    int32 Play = IndexNone;

    /** The pose that shows, for a character with a model, by its place in CAnimationGraphStateComponent::Steps; IndexNone for nothing new */
    int32 Pose = IndexNone;

    /** How much of the pose there is, from 0 to 1. It is less while something comes or goes where nothing else shows, such as over a slot without a link */
    float Share = 1.0f;

    /** Where the character looks on the plane of the scene; not set for where the Animator looks */
    TOptional<FVector2> Facing;

    /** The layers that show something else */
    TArray<FAnimationLayerOutput> Layers;
};
