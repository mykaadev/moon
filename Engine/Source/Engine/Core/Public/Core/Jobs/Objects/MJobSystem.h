#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Jobs/Types/JobsTypes.h"

// Runs work on worker threads; waiting threads help, and with no workers jobs run at once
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

    /** Starts Task once and keeps its handle in Handles */
    FJobHandle* StartTask(TFunction<void()> Task, TArray<TUniquePtr<FJobHandle>>& Handles);

    /** Returns once the job is done, running its batches and others meanwhile */
    void Wait(const FJobHandle& Job);

    /** Returns once the job is done, running only its own batches meanwhile */
    void WaitOwn(const FJobHandle& Job);

    /** True when Job's work is all done; true for an empty handle */
    [[nodiscard]] static bool IsDone(const FJobHandle& Job);

    /** Runs Work over Count items, in batches of at least MinBatch, and returns once all are done. This thread runs batches too,
     * but none of other jobs; up to MinBatch items it runs alone */
    void ParallelFor(int32 Count, int32 MinBatch, FJobWork Work);

    /** Runs Work for each of Count items and returns once all are done, as ParallelFor of Jobs does; all on this thread when Jobs is null */
    static void RunEach(MJobSystem* Jobs, int32 Count, int32 MinBatch, const TFunction<void(int32 Index)>& Work);

private: // Functions
    /** Returns once the job is done, running other jobs' batches too when bAnyJob */
    void WaitFor(const FJobHandle& Job, bool bAnyJob);

private: // Variables
    /** The workers and the queue of batches they take from */
    TUniquePtr<struct FJobQueue> Queue;
};
