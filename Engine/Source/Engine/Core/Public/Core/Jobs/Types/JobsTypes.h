#pragma once

#include "Core/CoreMinimal.h"

// A job's work: one range [Begin, End) run by WorkerIndex, which is 0 on the main thread
using FJobWork = TFunction<void(int32 Begin, int32 End, int32 WorkerIndex)>;

// A started job; wait on it to know its work is done; an empty handle is already finished
struct FJobHandle final
{
    /** The job's shared state; null once there is nothing to wait for */
    TSharedPtr<struct FJobState> State;

    /** True when the handle refers to a job */
    [[nodiscard]] bool IsValid() const { return State.IsValid(); }
};
