#pragma once

#include "CoreMinimal.h"

// A value of a blueprint in a save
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

// Where a node of a blueprint is, in a save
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

// Where the blueprint of an Animator is, for the save of a game. FAnimators::Save makes it and FAnimators::Restore goes back to it
struct MSTRUCT(DisplayName("Animator Save")) FAnimatorSave final
{
    MPROPERTY()
    TArray<FAnimatorSavedValue> Values;

    /** The nodes that ran */
    MPROPERTY()
    TArray<FAnimatorSavedNode> Nodes;
};
