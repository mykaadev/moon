#pragma once

#include "Core/CoreMinimal.h"

// What an Animator does now
struct FAnimatorNow final
{
    /** The sequence that plays; empty for none */
    FString Sequence;

    /** Seconds from the start of its round */
    float Time = 0.0f;

    /** How long a round is, in seconds */
    float Length = 0.0f;

    /** How many rounds are over */
    int32 Rounds = 0;

    /** The direction that it shows, counted from 0 */
    int32 Direction = 0;

    /** True when a sequence that does not loop reached its end */
    bool bDone = false;
};

// A box of a sequence as it lies in the scene now
struct FAnimatorBox final
{
    /** Its name, such as Hit */
    FString Name;

    /** Its middle on the plane of the scene */
    FVector2 Middle;

    /** Its size, in centimeters */
    FVector2 Size;

    /** How far it is turned, in radians counterclockwise */
    float Angle = 0.0f;
};
