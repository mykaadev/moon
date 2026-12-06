#include "Containers/TMap.h"
#include "Containers/TSet.h"
#include "Misc/FGuid.h"
#include "TestHelpers.h"

TEST_CASE("TMap adds, finds, replaces and removes")
{
    TMap<FString, int32> Scores;
    Scores.Add("Alice", 10);
    Scores.Add("Bob", 20);
    CHECK(Scores.Num() == 2);

    REQUIRE(Scores.Find("Alice") != nullptr);
    CHECK(*Scores.Find("Alice") == 10);
    CHECK(Scores.Find("Carol") == nullptr);
    CHECK(Scores.Contains("Bob"));

    Scores.Add("Alice", 15);
    CHECK(Scores.FindChecked("Alice") == 15);
    CHECK(Scores.Num() == 2);

    Scores.FindOrAdd("Carol") += 5;
    CHECK(Scores.FindRef("Carol") == 5);
    CHECK(Scores.FindRef("Nobody") == 0);

    CHECK(Scores.Remove("Bob"));
    CHECK_FALSE(Scores.Remove("Bob"));
    CHECK(Scores.Num() == 2);
}

TEST_CASE("TMap iterates with structured bindings")
{
    TMap<int32, int32> Squares;
    for (int32 Number = 1; Number <= 4; ++Number)
    {
        Squares.Add(Number, Number * Number);
    }

    int32 KeySum = 0;
    int32 ValueSum = 0;
    for (const auto& [Key, Value] : Squares)
    {
        KeySum += Key;
        ValueSum += Value;
    }
    CHECK(KeySum == 10);
    CHECK(ValueSum == 30);

    TArray<int32> Keys = Squares.GetKeys();
    Keys.Sort();
    CHECK(Keys == TArray<int32>{1, 2, 3, 4});
}

TEST_CASE("TMap and TSet accept engine types as keys")
{
    const FGuid Id = FGuid::NewGuid();
    TMap<FGuid, FString> Names;
    Names.Add(Id, "Player");
    CHECK(Names.FindRef(Id) == "Player");

    TSet<FString> Visited = {"Start"};
    CHECK(Visited.Add("Forest"));
    CHECK_FALSE(Visited.Add("Start"));
    CHECK(Visited.Contains("Forest"));
    CHECK(Visited.Num() == 2);
    CHECK(Visited.Remove("Start"));
    CHECK(Visited.ToArray() == TArray<FString>{"Forest"});
}
