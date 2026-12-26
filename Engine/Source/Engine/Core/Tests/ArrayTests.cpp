#include "Core/Containers/Types/TArray.h"
#include "TestHelpers.h"

#include <type_traits>

TEST_CASE("TArray adds, finds and removes elements")
{
    TArray<int32> Numbers = {3, 1, 2};
    CHECK(Numbers.Num() == 3);
    CHECK_FALSE(Numbers.IsEmpty());

    CHECK(Numbers.Add(5) == 3);
    CHECK(Numbers.Last() == 5);
    CHECK(Numbers.Find(2) == 2);
    CHECK(Numbers.Find(42) == IndexNone);
    CHECK(Numbers.Contains(1));

    CHECK(Numbers.AddUnique(1) == 1);
    CHECK(Numbers.Num() == 4);

    Numbers.RemoveAt(0);
    CHECK(Numbers == TArray<int32>{1, 2, 5});

    CHECK(Numbers.Remove(2) == 1);
    CHECK(Numbers == TArray<int32>{1, 5});

    Numbers.Insert(9, 1);
    CHECK(Numbers == TArray<int32>{1, 9, 5});

    CHECK(Numbers.Pop() == 5);
    Numbers.Clear();
    CHECK(Numbers.IsEmpty());
}

TEST_CASE("TArray predicates and sorting")
{
    TArray<int32> Numbers = {5, 3, 8, 1};

    CHECK(Numbers.IndexOfByPredicate([](int32 N)
    {
        return N > 4;
    }) == 0);
    CHECK(*Numbers.FindByPredicate([](int32 N)
    {
        return N > 6;
    }) == 8);
    CHECK(Numbers.FindByPredicate([](int32 N)
    {
        return N > 100;
    }) == nullptr);
    CHECK(Numbers.ContainsByPredicate([](int32 N)
    {
        return N == 1;
    }));

    Numbers.Sort();
    CHECK(Numbers == TArray<int32>{1, 3, 5, 8});

    Numbers.Sort([](int32 A, int32 B)
    {
        return A > B;
    });
    CHECK(Numbers == TArray<int32>{8, 5, 3, 1});

    CHECK(Numbers.RemoveAll([](int32 N)
    {
        return N % 2 == 1;
    }) == 3);
    CHECK(Numbers == TArray<int32>{8});
}
