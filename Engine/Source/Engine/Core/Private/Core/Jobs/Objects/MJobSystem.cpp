#include "Core/Jobs/Objects/MJobSystem.h"

#include "Core/Misc/Libraries/LSystemLibrary.h"

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

// How long a waiting thread looks whether a job is done before it sleeps, in nanoseconds. Most jobs of a frame end within it, and going to
// sleep and waking up takes about as long
static constexpr uint64 LookTime = 50'000;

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
    /** Guards all below but Workers */
    std::mutex Mutex;

    /** Wakes workers when batches arrive or the system stops */
    std::condition_variable Wake;

    /** The batches waiting to run, oldest first */
    std::deque<FJobBatch> Batches;

    /** Wakes the threads that sleep until a job is done */
    std::condition_variable Done;

    /** How many threads sleep until a job is done, and how many of them would run batches of other jobs */
    int32 Sleeping = 0;
    int32 SleepingHelpers = 0;

    /** True while the workers are asked to stop */
    bool bStopping = false;

    /** The worker threads */
    TArray<std::thread> Workers;
};

// The worker index of each thread; 0 for threads that are not workers
static thread_local int32 ThreadWorkerIndex = 0;

// Runs one batch and counts it done; the last one of a job wakes who waits for it
static void RunBatch(FJobQueue& Queue, const FJobBatch& Batch)
{
    Batch.State->Work(Batch.Begin, Batch.End, ThreadWorkerIndex);
    if (Batch.State->Remaining.FetchAdd(-1) == 1)
    {
        const std::scoped_lock Lock(Queue.Mutex);
        if (Queue.Sleeping > 0)
        {
            Queue.Done.notify_all();
        }
    }
}

// Takes a batch of Job out of the queue, else the oldest of any other job when bAnyJob; without a state when there is none
static FJobBatch TakeBatch(FJobQueue& Queue, const FJobState& Job, bool bAnyJob)
{
    const std::scoped_lock Lock(Queue.Mutex);
    auto Found = std::find_if(Queue.Batches.begin(), Queue.Batches.end(), [&Job](const FJobBatch& Batch) { return Batch.State.Get() == &Job; });
    if (Found == Queue.Batches.end() && bAnyJob)
    {
        Found = Queue.Batches.begin();
    }
    FJobBatch Batch;
    if (Found != Queue.Batches.end())
    {
        Batch = MoveTemp(*Found);
        Queue.Batches.erase(Found);
    }
    return Batch;
}

// Waits until the workers have done Job, or until a batch of any job is there to run when bAnyJob. It never yields the core: when other programs
// keep all cores busy, a thread that does gets it back only many milliseconds later, while one that is woken runs soon
static void WaitForWorkers(FJobQueue& Queue, const FJobState& Job, bool bAnyJob)
{
    const uint64 Start = LSystemLibrary::GetMonotonicNanoseconds();
    while (LSystemLibrary::GetMonotonicNanoseconds() - Start < LookTime)
    {
        if (Job.Remaining.Load() == 0)
        {
            return;
        }
    }
    std::unique_lock Lock(Queue.Mutex);
    ++Queue.Sleeping;
    Queue.SleepingHelpers += bAnyJob ? 1 : 0;
    Queue.Done.wait(Lock, [&Queue, &Job, bAnyJob]()
    {
        return Job.Remaining.Load() == 0 || (bAnyJob && !Queue.Batches.empty());
    });
    Queue.SleepingHelpers -= bAnyJob ? 1 : 0;
    --Queue.Sleeping;
}

MJobSystem::MJobSystem(int32 WorkerCount)
    : Queue(MakeUnique<FJobQueue>())
{
    for (int32 Index = 1; Index <= WorkerCount; ++Index)
    {
        Queue->Workers.Emplace([this, Index]()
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
                RunBatch(*Queue, Batch);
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
    const int32 Cores = LSystemLibrary::GetLogicalCoreCount();
    return LMathLibrary::Clamp(Cores - 1, 0, 8);
}

int32 MJobSystem::GetWorkerCount() const
{
    return Queue->Workers.Num();
}

FJobHandle* MJobSystem::StartTask(TFunction<void()> Task, TArray<TUniquePtr<FJobHandle>>& Handles)
{
    Handles.Add(MakeUnique<FJobHandle>(Start(1, 1, [Task = MoveTemp(Task)](int32, int32, int32)
    {
        Task();
    })));
    return Handles.Last().Get();
}

FJobHandle MJobSystem::Start(int32 Count, int32 MinBatch, FJobWork Work)
{
    if (Count <= 0)
    {
        return {};
    }

    // Without workers the job runs now, in one batch
    if (Queue->Workers.IsEmpty())
    {
        Work(0, Count, ThreadWorkerIndex);
        return {};
    }

    // About four batches per thread, so threads that finish early find more
    const int32 Threads = GetWorkerCount() + 1;
    const int32 BatchSize = LMathLibrary::Max(LMathLibrary::Max(MinBatch, 1), (Count + Threads * 4 - 1) / (Threads * 4));
    const int32 BatchCount = (Count + BatchSize - 1) / BatchSize;
    TSharedPtr<FJobState> State = MakeShared<FJobState>();
    State->Work = MoveTemp(Work);
    State->Remaining.Store(BatchCount);
    {
        const std::scoped_lock Lock(Queue->Mutex);
        for (int32 Begin = 0; Begin < Count; Begin += BatchSize)
        {
            Queue->Batches.push_back(FJobBatch(State, Begin, LMathLibrary::Min(Begin + BatchSize, Count)));
        }
        if (Queue->SleepingHelpers > 0)
        {
            Queue->Done.notify_all();
        }
    }

    // One sleeping worker for each batch, as more would find nothing; one that is awake looks in the queue before it sleeps
    if (BatchCount < GetWorkerCount())
    {
        for (int32 Batch = 0; Batch < BatchCount; ++Batch)
        {
            Queue->Wake.notify_one();
        }
    }
    else
    {
        Queue->Wake.notify_all();
    }
    return FJobHandle(State);
}

void MJobSystem::Wait(const FJobHandle& Job)
{
    WaitFor(Job, true);
}

void MJobSystem::WaitOwn(const FJobHandle& Job)
{
    WaitFor(Job, false);
}

void MJobSystem::WaitFor(const FJobHandle& Job, bool bAnyJob)
{
    if (!Job.IsValid())
    {
        return;
    }

    // A job queues all its batches at once, so when none of its own is left none will come
    bool bMayFind = true;
    while (!IsDone(Job))
    {
        const FJobBatch Batch = bMayFind ? TakeBatch(*Queue, *Job.State, bAnyJob) : FJobBatch();
        bMayFind = bAnyJob || Batch.State.IsValid();
        if (Batch.State.IsValid())
        {
            RunBatch(*Queue, Batch);
        }
        else
        {
            WaitForWorkers(*Queue, *Job.State, bAnyJob);
        }
    }
}

bool MJobSystem::IsDone(const FJobHandle& Job)
{
    return !Job.IsValid() || Job.State->Remaining.Load() == 0;
}

void MJobSystem::ParallelFor(int32 Count, int32 MinBatch, FJobWork Work)
{
    // What fits in one batch is done before a worker would wake up
    if (Count > 0 && Count <= MinBatch)
    {
        Work(0, Count, ThreadWorkerIndex);
        return;
    }

    // The batch of another job could be long, such as the load of a file, and what waits here has no time for it
    WaitOwn(Start(Count, MinBatch, MoveTemp(Work)));
}

void MJobSystem::RunEach(MJobSystem* Jobs, int32 Count, int32 MinBatch, const TFunction<void(int32 Index)>& Work)
{
    const auto Run = [&Work](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            Work(Index);
        }
    };
    if (Jobs != nullptr)
    {
        Jobs->ParallelFor(Count, MinBatch, Run);
    }
    else
    {
        Run(0, Count, 0);
    }
}
