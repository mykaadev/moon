#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("A job system runs every item once, with workers or without")
{
    for (const int32 Workers : {0, 3})
    {
        MJobSystem Jobs(Workers);
        CHECK(Jobs.GetWorkerCount() == Workers);
        TArray<int32> Counts;
        Counts.SetNum(1000);
        Jobs.ParallelFor(Counts.Num(), 16, [&Counts](int32 Begin, int32 End, int32)
        {
            for (int32 Index = Begin; Index < End; ++Index)
            {
                Counts[Index] += 1;
            }
        });
        for (const int32 Count : Counts)
        {
            CHECK(Count == 1);
        }
    }
}

TEST_CASE("Waiting on its own job runs its queued batches on the waiting thread when no worker is free")
{
    // The only worker is held by a blocking job, so the own job stays queued until the waiter runs it
    MJobSystem Jobs(1);
    TAtomic<int32> Started;
    TAtomic<int32> Release;
    const FJobHandle Blocker = Jobs.Start(1, 1, [&Started, &Release](int32, int32, int32)
    {
        Started.Store(1);
        while (Release.Load() == 0)
        {
            LSystemLibrary::YieldThread();
        }
    });
    while (Started.Load() == 0)
    {
        LSystemLibrary::YieldThread();
    }
    TAtomic<int32> OwnThread;
    OwnThread.Store(-1);
    const FJobHandle Own = Jobs.Start(1, 1, [&OwnThread](int32, int32, int32 WorkerIndex)
    {
        OwnThread.Store(WorkerIndex);
    });

    Jobs.WaitOwn(Own);
    CHECK(OwnThread.Load() == 0);
    CHECK_FALSE(MJobSystem::IsDone(Blocker));
    Release.Store(1);
    Jobs.Wait(Blocker);
}
