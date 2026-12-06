#pragma once

#include "CoreMinimal.h"

// The work of a job: one range of its items, [Begin, End), run by the thread with WorkerIndex.
// WorkerIndex is 0 on the thread that started or waits on the job, and 1 to GetWorkerCount on
// the workers, so work can keep data per thread without locks
using FJobWork = TFunction<void(int32 Begin, int32 End, int32 WorkerIndex)>;

// A job that was started: wait on it to know its work is done. An empty handle is a job that
// already finished
struct FJobHandle final
{
    /** The job's shared state; null once there is nothing to wait for */
    TSharedPtr<struct FJobState> State;

    /** True when the handle refers to a job */
    [[nodiscard]] bool IsValid() const { return State.IsValid(); }
};
