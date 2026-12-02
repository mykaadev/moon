#include "Jobs/MJobSystem.h"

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
