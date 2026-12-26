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

TEST_CASE("A started job runs while the starter works, and its worker indices stay in range")
{
    MJobSystem Jobs(2);
    TAtomic<int32> Sum;
    TAtomic<int32> BadIndex;
    const FJobHandle Job = Jobs.Start(100, 1, [&Sum, &BadIndex, &Jobs](int32 Begin, int32 End, int32 WorkerIndex)
    {
        if (WorkerIndex < 0 || WorkerIndex > Jobs.GetWorkerCount())
        {
            BadIndex.Store(1);
        }
        for (int32 Index = Begin; Index < End; ++Index)
        {
            Sum.FetchAdd(Index);
        }
    });
    Jobs.Wait(Job);
    CHECK(Sum.Load() == 4950);
    CHECK(BadIndex.Load() == 0);
    CHECK(MJobSystem::GetCurrentWorkerIndex() == 0);
}

TEST_CASE("Small jobs wake as many workers as they have batches")
{
    // The parts of a round wait for each other and this thread runs none, so a round ends only when every worker woke.
    // Many rounds, as the workers are then on their way to sleep when the next round starts
    static constexpr int32 Workers = 3;
    MJobSystem Jobs(Workers);
    const auto Meet = [](TAtomic<int32>& Arrived)
    {
        Arrived.FetchAdd(1);
        while (Arrived.Load() < Workers)
        {
            LSystemLibrary::YieldThread();
        }
    };
    for (int32 Round = 0; Round < 2000; ++Round)
    {
        TAtomic<int32> Arrived;
        const FJobHandle Two = Jobs.Start(2, 1, [&Arrived, &Meet](int32, int32, int32) { Meet(Arrived); });
        const FJobHandle One = Jobs.Start(1, 1, [&Arrived, &Meet](int32, int32, int32) { Meet(Arrived); });
        while (!MJobSystem::IsDone(Two) || !MJobSystem::IsDone(One))
        {
            LSystemLibrary::YieldThread();
        }
        REQUIRE(Arrived.Load() == Workers);
    }
}

TEST_CASE("Waiting on its own job runs no other job on the waiting thread")
{
    // The only worker takes the own job, which lasts a while; a foreign job queues behind it
    MJobSystem Jobs(1);
    TAtomic<int32> Started;
    const FJobHandle Own = Jobs.Start(1, 1, [&Started](int32, int32, int32)
    {
        Started.Store(1);
        LSystemLibrary::Sleep(0.05);
    });
    while (Started.Load() == 0)
    {
        LSystemLibrary::YieldThread();
    }
    TAtomic<int32> ForeignThread;
    ForeignThread.Store(-1);
    const FJobHandle Foreign = Jobs.Start(1, 1, [&ForeignThread](int32, int32, int32 WorkerIndex)
    {
        ForeignThread.Store(WorkerIndex);
    });

    Jobs.WaitOwn(Own);
    CHECK(MJobSystem::IsDone(Own));
    CHECK(ForeignThread.Load() != 0);

    // The worker runs the foreign job once it is free
    while (!MJobSystem::IsDone(Foreign))
    {
        LSystemLibrary::YieldThread();
    }
    CHECK(ForeignThread.Load() == 1);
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
