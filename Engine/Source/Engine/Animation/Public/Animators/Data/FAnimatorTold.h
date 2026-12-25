#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"

// What an Animator can tell behaviors after a step
enum class EAnimatorTold : uint8
{
    Started,
    StateEntered,
    StateLeft,
    Looped,
    Completed,
    OverCompleted,
    OverCancelled,
};

// Something that an Animator tells once every Animator moved on
struct FAnimatorTold final
{
    /** Its entity */
    MEntity Entity;

    /** The sequence or the state */
    FString Name;

    /** What happened */
    EAnimatorTold What = EAnimatorTold::Started;
};
