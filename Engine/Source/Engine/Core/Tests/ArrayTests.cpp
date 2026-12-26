#include "Core/Containers/Types/TArray.h"
#include "Core/Containers/Types/TArrayView.h"
#include "Core/Containers/Types/TStaticArray.h"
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

TEST_CASE("TArray RemoveAtSwap moves the last element into the gap")
{
    TArray<int32> Numbers = {10, 20, 30, 40};
    Numbers.RemoveAtSwap(1);
    CHECK(Numbers == TArray<int32>{10, 40, 30});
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

TEST_CASE("TArray holds move-only and string elements")
{
    TArray<FString> Names;
    Names.Emplace("Alice");
    Names.Add(FString("Bob"));
    TArray<FString> More = {"Carol"};
    Names.Append(MoveTemp(More));

    CHECK(Names.Num() == 3);
    CHECK(Names[2] == "Carol");

    int32 TotalLength = 0;
    for (const FString& Name : Names)
    {
        TotalLength += Name.Len();
    }
    CHECK(TotalLength == 13);
}

TEST_CASE("TArrayView sees a TArray without copying")
{
    TArray<int32> Numbers = {1, 2, 3, 4};
    const TArrayView<int32> View = Numbers;
    CHECK(View.Num() == 4);

    View[0] = 100;
    CHECK(Numbers[0] == 100);

    const TArrayView<int32> Middle = View.Slice(1, 2);
    CHECK(Middle.Num() == 2);
    CHECK(Middle[0] == 2);

    const TArray<int32>& ConstNumbers = Numbers;
    const TArrayView<const int32> ReadOnly = ConstNumbers;
    int32 Sum = 0;
    for (const int32 Number : ReadOnly)
    {
        Sum += Number;
    }
    CHECK(Sum == 109);
}

TEST_CASE("TStaticArray starts zeroed and can be filled")
{
    TStaticArray<int32, 4> Values;
    CHECK(Values.Num() == 4);
    CHECK(Values[3] == 0);

    Values.Fill(7);
    CHECK(Values[0] == 7);
    CHECK(Values[3] == 7);

    TStaticArray<bool, 2> Flags;
    CHECK_FALSE(Flags[1]);
}

TEST_CASE("TStaticArray takes one value per element from braces")
{
    const TStaticArray<int32, 3> Values = {4, 5, 6};
    CHECK(Values[0] == 4);
    CHECK(Values[2] == 6);

    static constexpr TStaticArray<float, 2> Halves = {0.5f, 1.5f};
    static_assert(Halves[1] == 1.5f);

    const TStaticArray<int32, 3> Copy = Values;
    CHECK(Copy == Values);

    // Too few or too many values do not compile
    static_assert(!std::is_constructible_v<TStaticArray<int32, 3>, int32, int32>);
    static_assert(!std::is_constructible_v<TStaticArray<int32, 3>, int32, int32, int32, int32>);
    static_assert(std::is_constructible_v<TStaticArray<int32, 3>, int32, int32, int32>);
}
