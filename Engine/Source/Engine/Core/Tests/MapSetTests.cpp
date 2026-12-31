#include "Core/Containers/Types/TDenseMap.h"
#include "Core/Containers/Types/TMap.h"
#include "Core/Containers/Types/TSet.h"
#include "Core/Math/Types/FRandomStream.h"
#include "Core/Misc/Types/FGuid.h"
#include "TestHelpers.h"

#include <array>
#include <cstring>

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

TEST_CASE("TDenseMap holds the same as a TMap whatever is added and removed")
{
    // Keys in steps of 256 and with bits high up, as entity numbers and pairs of them have
    FRandomStream Random(7);
    TDenseMap<uint64, int32> Dense;
    TMap<uint64, int32> Map;
    bool bSame = true;
    for (int32 Turn = 0; Turn < 20000; ++Turn)
    {
        const uint64 Key = static_cast<uint64>(Random.IntInRange(0, 400)) << (Turn % 2 == 0 ? 8 : 40);
        if (Random.IntInRange(0, 2) == 0)
        {
            bSame = bSame && Dense.Remove(Key) == Map.Remove(Key);
        }
        else
        {
            Dense.Add(Key, Turn);
            Map.Add(Key, Turn);
        }
    }
    for (const auto& [Key, Value] : Dense)
    {
        bSame = bSame && Map.Contains(Key) && Map.FindRef(Key) == Value;
    }
    for (const auto& [Key, Value] : Map)
    {
        bSame = bSame && Dense.Contains(Key) && Dense.FindChecked(Key) == Value;
    }
    CHECK(bSame);
    CHECK(Dense.Num() == Map.Num());
    Dense.Clear();
    CHECK_FALSE(Dense.Contains(0));
}

TEST_CASE("Core.natvis finds what TMap and TSet hold")
{
    // The views of the debuggers read both by position, so a new C++ library that moves these must fail here
    const auto CheckViews = []<typename ContainerType>(const ContainerType& Container, int32 Expected)
    {
        std::array<uint64, sizeof(ContainerType) / sizeof(uint64)> Words = {};
        std::memcpy(Words.data(), &Container, sizeof(ContainerType));
        CHECK(Words[4] == static_cast<uint64>(Container.Num()));
        uint64 Value = 0;
        std::memcpy(&Value, reinterpret_cast<const uint8*>(Words[3]) + sizeof(void*), sizeof(Value));
        CHECK(static_cast<int32>(Value) == Expected);
    };
    TMap<int32, int32> Map;
    Map.Add(42, 7);
    CheckViews(Map, 42);
    CheckViews(TSet<int32>({42}), 42);
}
