#include "Jobs/MJobSystem.h"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

// The shared state of one job: its work, and how many of its batches are not done yet
struct FJobState final
{
    /** The work of every batch */
    FJobWork Work;

    /** Batches not finished yet */
    TAtomic<int32> Remaining;
};

// One batch of a job, in the queue
struct FJobBatch final
{
    /** The job it belongs to */
    TSharedPtr<FJobState> State;

    /** Its items */
    int32 Begin = 0;
    int32 End = 0;
};

// The workers and the batches waiting for them
struct FJobQueue final
{
    /** Guards Batches and bStopping */
    std::mutex Mutex;

    /** Wakes workers when batches arrive or the system stops */
    std::condition_variable Wake;

    /** The batches waiting to run, oldest first */
    std::deque<FJobBatch> Batches;

    /** True while the workers are asked to stop */
    bool bStopping = false;

    /** The worker threads */
    std::vector<std::thread> Workers;
};

// The worker index of each thread; 0 for threads that are not workers
static thread_local int32 ThreadWorkerIndex = 0;

// Runs one batch and counts it done
static void RunBatch(const FJobBatch& Batch)
{
    Batch.State->Work(Batch.Begin, Batch.End, ThreadWorkerIndex);
    Batch.State->Remaining.FetchAdd(-1);
}

MJobSystem::MJobSystem(int32 WorkerCount)
    : Queue(MakeUnique<FJobQueue>())
{
    for (int32 Index = 1; Index <= WorkerCount; ++Index)
    {
        Queue->Workers.emplace_back([this, Index]()
        {
            ThreadWorkerIndex = Index;
            while (true)
            {
                FJobBatch Batch;
                {
                    std::unique_lock Lock(Queue->Mutex);
                    Queue->Wake.wait(Lock, [this]()
                    {
                        return Queue->bStopping || !Queue->Batches.empty();
                    });
                    if (Queue->Batches.empty())
                    {
                        return;
                    }
                    Batch = MoveTemp(Queue->Batches.front());
                    Queue->Batches.pop_front();
                }
                RunBatch(Batch);
            }
        });
    }
}

MJobSystem::~MJobSystem()
{
    {
        const std::scoped_lock Lock(Queue->Mutex);
        Queue->bStopping = true;
    }
    Queue->Wake.notify_all();
    for (std::thread& Worker : Queue->Workers)
    {
        Worker.join();
    }
}

int32 MJobSystem::GetDefaultWorkerCount()
{
    const int32 Cores = static_cast<int32>(std::thread::hardware_concurrency());
    return FMath::Clamp(Cores - 1, 0, 8);
}

int32 MJobSystem::GetWorkerCount() const
{
    return static_cast<int32>(Queue->Workers.size());
}

FJobHandle MJobSystem::Start(int32 Count, int32 MinBatch, FJobWork Work)
{
    if (Count <= 0)
    {
        return {};
    }

    // Without workers the job runs now, in one batch
    if (Queue->Workers.empty())
    {
        Work(0, Count, ThreadWorkerIndex);
        return {};
    }

    // About four batches per thread, so threads that finish early find more
    const int32 Threads = GetWorkerCount() + 1;
    const int32 BatchSize = FMath::Max(FMath::Max(MinBatch, 1), (Count + Threads * 4 - 1) / (Threads * 4));
    const int32 BatchCount = (Count + BatchSize - 1) / BatchSize;
    TSharedPtr<FJobState> State = MakeShared<FJobState>();
    State->Work = MoveTemp(Work);
    State->Remaining.Store(BatchCount);
    {
        const std::scoped_lock Lock(Queue->Mutex);
        for (int32 Begin = 0; Begin < Count; Begin += BatchSize)
        {
            Queue->Batches.push_back({State, Begin, FMath::Min(Begin + BatchSize, Count)});
        }
    }
    Queue->Wake.notify_all();
    return {State};
}

void MJobSystem::Wait(const FJobHandle& Job)
{
    if (!Job.IsValid())
    {
        return;
    }

    // Take batches while the job is not done: its own first, else any other
    while (Job.State->Remaining.Load() > 0)
    {
        FJobBatch Batch;
        {
            const std::scoped_lock Lock(Queue->Mutex);
            if (Queue->Batches.empty())
            {
                Batch.State = nullptr;
            }
            else
            {
                auto Found = Queue->Batches.begin();
                for (auto It = Queue->Batches.begin(); It != Queue->Batches.end(); ++It)
                {
                    if (It->State == Job.State)
                    {
                        Found = It;
                        break;
                    }
                }
                Batch = MoveTemp(*Found);
                Queue->Batches.erase(Found);
            }
        }
        if (Batch.State.IsValid())
        {
            RunBatch(Batch);
        }
        else
        {
            std::this_thread::yield();
        }
    }
}

void MJobSystem::WaitOwn(const FJobHandle& Job)
{
    if (!Job.IsValid())
    {
        return;
    }

    // Take the job's own batches; once workers hold the rest, yield until they finish
    while (Job.State->Remaining.Load() > 0)
    {
        FJobBatch Batch;
        {
            const std::scoped_lock Lock(Queue->Mutex);
            for (auto It = Queue->Batches.begin(); It != Queue->Batches.end(); ++It)
            {
                if (It->State == Job.State)
                {
                    Batch = MoveTemp(*It);
                    Queue->Batches.erase(It);
                    break;
                }
            }
        }
        if (Batch.State.IsValid())
        {
            RunBatch(Batch);
        }
        else
        {
            std::this_thread::yield();
        }
    }
}

bool MJobSystem::IsDone(const FJobHandle& Job)
{
    return !Job.IsValid() || Job.State->Remaining.Load() == 0;
}

void MJobSystem::ParallelFor(int32 Count, int32 MinBatch, FJobWork Work)
{
    Wait(Start(Count, MinBatch, MoveTemp(Work)));
}

int32 MJobSystem::GetCurrentWorkerIndex()
{
    return ThreadWorkerIndex;
}
