#include "Placement/Library/FPlacementGrid.h"
#include "Placement/Library/FRegions.h"

#include <doctest/doctest.h>

TEST_CASE("A placement grid keeps the starts of neighboring squares apart, and gives the same start for a square each time")
{
    FPlacementGridSettings Settings;
    Settings.Spacing = 10000.0f;
    Settings.Separation = 4000.0f;
    const TArray<FPlacementSite> Sites = FPlacementGrid::FindSites(Settings, 77, FVector2(-50000.0f, -50000.0f), FVector2(50000.0f, 50000.0f));
    CHECK(Sites.Num() > 80);
    for (int32 A = 0; A < Sites.Num(); ++A)
    {
        for (int32 B = A + 1; B < Sites.Num(); ++B)
        {
            REQUIRE(FVector2::Distance(Sites[A].Location, Sites[B].Location) >= 4000.0f - 0.1f);
        }
        const TOptional<FPlacementSite> Same = FPlacementGrid::GetSite(Settings, 77, Sites[A].Cell);
        REQUIRE(Same.IsSet());
        REQUIRE(Same.GetValue().Location == Sites[A].Location);
        REQUIRE(FRegions::GetRegion(Sites[A].Location, Settings.Spacing) == Sites[A].Cell);
    }

    // Another salt starts elsewhere, and a chance of 0 starts nothing
    FPlacementGridSettings Other = Settings;
    Other.Salt = 1;
    CHECK(FPlacementGrid::GetSite(Other, 77, Sites[0].Cell).GetValue().Location != Sites[0].Location);
    Other.Chance = 0.0f;
    CHECK(FPlacementGrid::FindSites(Other, 77, FVector2(-50000.0f, -50000.0f), FVector2(50000.0f, 50000.0f)).IsEmpty());
    Settings.Chance = 0.5f;
    const int32 Half = FPlacementGrid::FindSites(Settings, 77, FVector2(-200000.0f, -200000.0f), FVector2(200000.0f, 200000.0f)).Num();
    CHECK(Half > 1600 * 0.4f);
    CHECK(Half < 1600 * 0.6f);
}

TEST_CASE("Regions cover the world in squares, found by place, by box and by radius, the nearest first")
{
    CHECK(FRegions::GetRegion(FVector2(-1.0f, 2500.0f), 1000.0f) == FRegion(-1, 2));
    CHECK(FRegions::GetMin(FRegion(-1, 2), 1000.0f) == FVector2(-1000.0f, 2000.0f));
    CHECK(FRegions::GetCenter(FRegion(0, 0), 1000.0f) == FVector2(500.0f, 500.0f));
    CHECK(FRegions::GetRegionsInBox(FVector2(0.0f, 0.0f), FVector2(1500.0f, 999.0f), 1000.0f).Num() == 2);

    const TArray<FRegion> Near = FRegions::GetRegionsInRadius(FVector2(500.0f, 500.0f), 600.0f, 1000.0f);
    REQUIRE(Near.Num() == 5);
    CHECK(Near[0] == FRegion(0, 0));
    CHECK(FRegions::GetSeed(1, FRegion(0, 0)) != FRegions::GetSeed(1, FRegion(0, 1)));
}
