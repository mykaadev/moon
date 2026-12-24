#pragma once

#include "AnimationSets/FAnimationNotify.h"
#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "World/FWorldAssetTypes.h"

// The flipbook that a sequence shows for one layer and one direction
struct MSTRUCT(DisplayName("Picture")) FSequencePicture final
{
    /** The layer; empty for the first one */
    MPROPERTY(EditAnywhere, Options("AnimationLayers"))
    FString Layer;

    /** The direction, counted from 0 */
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 Direction = 0;

    MPROPERTY(EditAnywhere, AssetType(FWorldAssetTypes::Flipbook))
    FAssetId Flipbook;

    /** True to show it the other way around, so one flipbook serves left and right */
    MPROPERTY(EditAnywhere, Tooltip("Shows it the other way around, so one flipbook serves left and right"))
    bool bMirror = false;

    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("Moves the picture: X to the right and Y up"))
    FVector2 Offset;

    /** Moves it in front of layers after its own, or behind those before it when negative */
    MPROPERTY(EditAnywhere, Tooltip("Layers lie over those before them. 1 moves this picture one layer to the front, -1 one to the back"))
    int32 Order = 0;
};

// Something that happens at a time of a sequence
struct MSTRUCT(DisplayName("Notify")) FSequenceNotify final
{
    /** The row of the timeline that it is on, only for people */
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 Track = 0;

    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"))
    float Start = 0.0f;

    /** How long it lasts; 0 for a moment */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"), Tooltip("How long it lasts. 0 for a moment"))
    float Length = 0.0f;

    /** What happens */
    MPROPERTY(EditAnywhere)
    TAnyOf<FAnimationNotify> Value;
};

// One thing that a character can play, such as Walk
struct MSTRUCT(DisplayName("Sequence")) FAnimationSequence final
{
    /** What blueprints and behaviors play it by */
    MPROPERTY(EditAnywhere)
    FString Name;

    /** The folder of the list that it lies in, only for people */
    MPROPERTY(EditAnywhere)
    FString Category;

    /** True to start again at the end; false to stay on the last frame */
    MPROPERTY(EditAnywhere, DisplayName("Loop"))
    bool bLoop = true;

    /** In how many directions it is drawn, spread evenly around the character */
    MPROPERTY(EditAnywhere, ClampMin(1), ClampMax(16))
    int32 Directions = 1;

    /** Where the first direction points, in degrees from the right, counterclockwise */
    MPROPERTY(EditAnywhere, Units("deg"), Tooltip("Where the first direction points: 0 is right, 90 is up"))
    float FirstAngle = 0.0f;

    MPROPERTY()
    TArray<FSequencePicture> Pictures;

    MPROPERTY()
    TArray<FSequenceNotify> Notifies;
};

// All that one character can play, by name
struct MSTRUCT(DisplayName("Animation Set"), Tooltip("What a character can play, by name")) FAnimationSet final
{
    /** The set that this one takes everything from that it does not have itself */
    MPROPERTY(EditAnywhere, AssetType("AnimationSet"), Tooltip("This set has all that the base has, and changes only what it names itself. Use it for skins and for characters that are alike"))
    FAssetId Base;

    /** The parts of the character that lie over each other, the first at the back. Empty for one picture */
    MPROPERTY(EditAnywhere, Tooltip("The parts that lie over each other, from the back, such as Body and Weapon. Empty for one picture"))
    TArray<FString> Layers;

    MPROPERTY()
    TArray<FAnimationSequence> Sequences;
};
