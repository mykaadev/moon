#pragma once

#include "Animation/Animators/Types/FAnimatorSkin.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// Plays the sequences of an animation set, on the mesh of its entity or on its sprite and those of its layers. A graph can say which one
struct MSTRUCT(DisplayName("Animator")) CAnimatorComponent final
{
    /** What it can play. Without one, a graph plays the set that it has itself */
    MPROPERTY(EditAnywhere, AssetType("AnimationSet"), Tooltip("What it can play. Empty for the set of the graph"))
    FAssetId Set;

    /** What decides which sequence plays; without one it is Sequence */
    MPROPERTY(EditAnywhere, AssetType("AnimationGraph"), Tooltip("Decides what plays, by states and values. Empty to play the sequence below"))
    FAssetId Graph;

    /** What it plays */
    MPROPERTY(EditAnywhere, Options("AnimatorSequences"), Tooltip("The sequence that it plays without a graph. Empty for the first one of the set"))
    FString Sequence;

    /** Where it looks on the plane of the scene, for sequences with directions */
    MPROPERTY(EditAnywhere, Tooltip("Where it looks: X to the right and Y up. It picks the direction of the sequence"))
    FVector2 Facing = FVector2(1.0f, 0.0f);

    /** How fast it plays: 2 is twice as fast, and a negative number plays backwards */
    MPROPERTY(EditAnywhere, Tooltip("2 plays twice as fast, and a negative number plays backwards"))
    float Speed = 1.0f;

    /** False to hold the frame it is on */
    MPROPERTY(EditAnywhere)
    bool bPlaying = true;

    /** True to play on at full speed while the game is in slow motion */
    MPROPERTY(EditAnywhere, Advanced, DisplayName("Ignore Time Scale"), Tooltip("Plays at full speed while the game is in slow motion. It still stops while the game is paused"))
    bool bIgnoreTimeScale = false;

    /** Sets that dress it, the last one on top */
    MPROPERTY(EditAnywhere, Advanced, Tooltip("Sets that dress it, such as another armor. A picture that a skin does not have comes from the set"))
    TArray<FAnimatorSkin> Skins;
};
