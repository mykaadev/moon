#pragma once

#include "Animation/Animators/Types/FSequencePlay.h"
#include "Core/CoreMinimal.h"

// What an Animator shows, or one of its layers when that shows something else
struct FAnimatorPlay final
{
    /** The layer; empty for all that show nothing else */
    FString Layer;

    /** The sequence */
    FSequencePlay Play;

    /** How long a round of it is, in seconds, and how fast it plays */
    float Length = 0.0f;
    float Speed = 1.0f;

    /** The direction that shows, and whether its picture is mirrored */
    int32 Direction = 0;
    bool bMirror = false;

    /** The memory of the graph that plays it, by its place; IndexNone without a graph */
    int32 From = IndexNone;
};
