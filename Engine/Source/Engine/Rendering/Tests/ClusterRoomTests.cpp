#include "Rendering/Libraries/LClusterRoomLibrary.h"

#include <doctest/doctest.h>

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

    // The room grows to what was used and some to spare, but not past what could ever be needed
    CHECK(LClusterRoomLibrary::GetWanted(Asked, Unknown) == 0);
    const TArray<uint64> Half = {100, 9000, 0};
    CHECK(LClusterRoomLibrary::GetWanted(Asked, Half) == 150 + 9000);
}
