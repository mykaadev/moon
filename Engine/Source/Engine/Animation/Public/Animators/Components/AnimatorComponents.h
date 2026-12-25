#pragma once

#include "Animators/Data/FAnimatorPlay.h"
#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "World/TBehaviorEvent.h"

// What an Animator tells, for behaviors to bind to; never saved
struct FAnimatorEvents final
{
    /** Fires with the name of a Name notify, and with the event of a flipbook's frame */
    TBehaviorEvent<const FString&> OnNotify;

    /** Fires with the name of a Name notify whose range ends */
    TBehaviorEvent<const FString&> OnNotifyEnd;

    /** Fires with the name of a sequence that starts */
    TBehaviorEvent<const FString&> OnStarted;

    /** Fires with the name of a sequence each time that it starts again by itself */
    TBehaviorEvent<const FString&> OnLooped;

    /** Fires with the name of a sequence that does not loop when it reaches its end */
    TBehaviorEvent<const FString&> OnCompleted;

    /** Fires with the name of a state that the graph comes to */
    TBehaviorEvent<const FString&> OnStateEntered;

    /** Fires with the name of a state that the graph leaves */
    TBehaviorEvent<const FString&> OnStateLeft;

    /** Fires with the name of a sequence of PlayOver that ended: true at its end, and false when something took its place or no slot shows it any more */
    TBehaviorEvent<const FString&, bool> OnOverEnded;
};

// A set whose pictures are shown in place of those of the Animator's own set
struct MSTRUCT(DisplayName("Skin")) FAnimatorSkin final
{
    /** The layer that it dresses; empty for all */
    MPROPERTY(EditAnywhere, Options("AnimationLayers"), Tooltip("The layer that it dresses. Empty for all"))
    FString Layer;

    MPROPERTY(EditAnywhere, AssetType("AnimationSet"))
    FAssetId Set;
};

// Plays the sequences of an animation set, on the mesh of its entity or on its sprite and those of its layers. A graph can say which one
struct MSTRUCT(DisplayName("Animator")) FAnimatorComponent final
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
    MPROPERTY(EditAnywhere, DisplayName("Ignore Time Scale"), Tooltip("Plays at full speed while the game is in slow motion. It still stops while the game is paused"))
    bool bIgnoreTimeScale = false;

    /** Sets that dress it, the last one on top */
    MPROPERTY(EditAnywhere, Tooltip("Sets that dress it, such as another armor. A picture that a skin does not have comes from the set"))
    TArray<FAnimatorSkin> Skins;
};

// Marks a sprite as a layer of the Animator of its parent
struct MSTRUCT(DisplayName("Animation Layer")) FAnimationLayerComponent final
{
    /** The layer of the set that it shows */
    MPROPERTY(EditAnywhere, Options("AnimationLayers"), Tooltip("The layer of the set that it shows, such as Weapon"))
    FString Layer;
};

// Where an Animator is; never saved
struct FAnimatorStateComponent final
{
    /** The set that plays */
    FAssetId Set;

    /** What it shows */
    FAnimatorPlay Main;

    /** The layers that show something else */
    TArray<FAnimatorPlay> Layers;

    /** True to start the sequence again in the next step, also when it plays already */
    bool bRestart = false;
};
