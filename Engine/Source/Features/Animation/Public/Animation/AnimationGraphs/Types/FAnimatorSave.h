#pragma once

#include "Animation/AnimationGraphs/Types/EAnimationLoop.h"
#include "Core/CoreMinimal.h"

// A value of a graph in a save
struct MSTRUCT() FAnimatorSavedValue final
{
    /** Its name, and what it is, as text */
    MPROPERTY()
    FString Name;

    MPROPERTY()
    FString Text;

    /** How long a trigger still waits */
    MPROPERTY()
    float Hold = 0.0f;
};

// Where a node of a graph is, in a save
struct MSTRUCT() FAnimatorSavedNode final
{
    /** The id of the node */
    MPROPERTY()
    FString Id;

    /** The sequence that it plays; empty for none */
    MPROPERTY()
    FString Sequence;

    /** Where that is: the time in its round, how long a round is, how fast it plays, and how many are over */
    MPROPERTY()
    float PlayTime = 0.0f;

    MPROPERTY()
    float Length = 0.0f;

    MPROPERTY()
    float Speed = 1.0f;

    MPROPERTY()
    int32 Rounds = 0;

    MPROPERTY()
    bool bDone = false;

    /** The id of the node whose sequence it shows */
    MPROPERTY()
    FString Shows;

    /** The slot that it shows instead, by its place among those of the graph; -1 for none */
    MPROPERTY()
    int32 ShowsSlot = -1;

    /** The id of the state of a machine, and that of the arrow whose sequence plays before it */
    MPROPERTY()
    FString State;

    MPROPERTY()
    FString Passing;

    /** What the node keeps itself */
    MPROPERTY()
    float Time = 0.0f;

    MPROPERTY()
    int32 Choice = -1;

    MPROPERTY()
    FVector2 Way;
};

// What plays over a slot of a graph, in a save
struct MSTRUCT() FAnimatorSavedOver final
{
    /** The name of the slot */
    MPROPERTY()
    FString Slot;

    /** The sequence, where it is, and how it plays */
    MPROPERTY()
    FString Sequence;

    MPROPERTY()
    float Time = 0.0f;

    MPROPERTY()
    float Speed = 1.0f;

    MPROPERTY()
    EAnimationLoop Loop = EAnimationLoop::AsTheSequence;

    /** Whether it stays at its end, and whether it is there */
    MPROPERTY()
    bool bHold = false;

    MPROPERTY()
    bool bHeld = false;
};

// Where the graph of an Animator is, for the save of a game. LAnimatorsLibrary::Save makes it and LAnimatorsLibrary::Restore goes back to it
struct MSTRUCT(DisplayName("Animator Save")) FAnimatorSave final
{
    MPROPERTY()
    TArray<FAnimatorSavedValue> Values;

    /** The nodes that ran */
    MPROPERTY()
    TArray<FAnimatorSavedNode> Nodes;

    /** What code plays over its slots */
    MPROPERTY()
    TArray<FAnimatorSavedOver> Overs;

    /** How many random numbers it took */
    MPROPERTY()
    int32 Draws = 0;
};
