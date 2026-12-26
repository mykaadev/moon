#include "Rendering/Libraries/LClusterRoomLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("Every run of draws gets the room it asks for when there is enough")
{
    const TArray<uint64> Asked = {100, 300, 0};
    const TArray<uint64> Used = {0, 10, 0};
    const TArray<uint64> Shares = LClusterRoomLibrary::Share(Asked, Used, 400);
    CHECK(Shares[0] == 100);
    CHECK(Shares[1] == 300);
    CHECK(Shares[2] == 0);
}

TEST_CASE("What was used last time comes first when the room is short")
{
    // The second could need much, as shadows could, but takes nothing in most frames
    const TArray<uint64> Asked = {1000, 9000};
    const TArray<uint64> Used = {600, 0};
    const TArray<uint64> Shares = LClusterRoomLibrary::Share(Asked, Used, 2000);
    CHECK(Shares[0] >= 900);
    CHECK(Shares[1] >= 1000);
    CHECK(Shares[0] + Shares[1] <= 2000);
}

TEST_CASE("The room is never given out twice")
{
    const TArray<uint64> Asked = {1000, 9000, 7};
    const TArray<uint64> Used = {1000, 9000, 7};
    const TArray<uint64> Unknown;
    for (const TArray<uint64>* const Before : {&Used, &Unknown})
    {
        const TArray<uint64> Shares = LClusterRoomLibrary::Share(Asked, *Before, 2000);
        CHECK(Shares[0] + Shares[1] + Shares[2] <= 2000);
        CHECK(Shares[1] > Shares[0]);
    }
}
