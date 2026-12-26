#pragma once

#include "Animation/AnimationSets/Types/FAnimationNotify.h"
#include "Core/CoreMinimal.h"

// When in the life of a notify it is called
enum class ENotifyMoment : uint8
{
    Begin,
    Tick,
    End,
};

// A notify that waits until every Animator moved on, as what it does may add and remove entities
struct FNotifyCall final
{
    /** The notify, or null for the event of a flipbook's frame */
    const FAnimationNotify* Notify = nullptr;

    /** What the frame tells, when there is no notify */
    FString Event;

    /** When it is called */
    ENotifyMoment Moment = ENotifyMoment::Begin;

    /** The entity and the sequence */
    FAnimationNotifyRun Run;
};
