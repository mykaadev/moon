#pragma once

#include "CoreMinimal.h"
#include "Jobs/JobsTypes.h"

// Runs work on worker threads. A job splits a range of items into batches; workers take
// batches, and the thread that waits on a job takes batches too instead of sleeping, so no
// thread idles while there is work. With no workers, every job runs at once, on the thread
// that starts it. The application owns one; loading, decoding and physics use it, while
// gameplay stays on the main thread
//
//     Jobs.ParallelFor(Rocks.Num(), 64, [&Rocks](int32 Begin, int32 End, int32)
//     {
//         for (int32 Index = Begin; Index < End; ++Index) { Rocks[Index].Update(); }
//     });
class MJobSystem final
{
public: // Functions
    /** A job system with WorkerCount worker threads; 0 runs every job on the thread that starts it */
    explicit MJobSystem(int32 WorkerCount);

    /** Finishes the jobs that are queued, then stops the workers */
    ~MJobSystem();

    MJobSystem(const MJobSystem&) = delete;
    MJobSystem& operator=(const MJobSystem&) = delete;

    /** A worker count that leaves one core for the main thread, at most 8 */
    [[nodiscard]] static int32 GetDefaultWorkerCount();

    /** The number of worker threads */
    [[nodiscard]] int32 GetWorkerCount() const;

    /** Starts Work over Count items, in batches of at least MinBatch, and returns at once */
    [[nodiscard]] FJobHandle Start(int32 Count, int32 MinBatch, FJobWork Work);

    /** Starts Task once, keeps its handle in Handles until the caller empties them, and returns the handle */
    FJobHandle* StartTask(TFunction<void()> Task, TArray<TUniquePtr<FJobHandle>>& Handles);

    /** Returns once the job is done, running its batches and others meanwhile */
    void Wait(const FJobHandle& Job);

    /** Returns once the job is done, running only its own batches meanwhile, so the caller never runs unrelated work */
    void WaitOwn(const FJobHandle& Job);

    /** True when Job's work is all done; true for an empty handle */
    [[nodiscard]] static bool IsDone(const FJobHandle& Job);

    /** Runs Work over Count items, in batches of at least MinBatch, and returns once all are done */
    void ParallelFor(int32 Count, int32 MinBatch, FJobWork Work);

    /** The index of the calling thread: 0 for any thread that is not a worker, 1 to GetWorkerCount for the workers */
    [[nodiscard]] static int32 GetCurrentWorkerIndex();

private: // Functions
    /** Returns once the job is done, running its own batches meanwhile, and other jobs' batches too when bAnyJob */
    void WaitFor(const FJobHandle& Job, bool bAnyJob);

private: // Variables
    /** The workers and the queue of batches they take from */
    TUniquePtr<struct FJobQueue> Queue;
};
