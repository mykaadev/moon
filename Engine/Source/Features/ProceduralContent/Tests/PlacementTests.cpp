#include "ProceduralContent/Placement/Libraries/LPlacementGridLibrary.h"
#include "ProceduralContent/Placement/Libraries/LRegionsLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("A placement grid keeps the starts of neighboring squares apart, and gives the same start for a square each time")
{
    FPlacementGridSettings Settings;
    Settings.Spacing = 10000.0f;
    Settings.Separation = 4000.0f;
    const TArray<FPlacementSite> Sites = LPlacementGridLibrary::FindSites(Settings, 77, FVector2(-50000.0f, -50000.0f), FVector2(50000.0f, 50000.0f));
    CHECK(Sites.Num() > 80);
    for (int32 A = 0; A < Sites.Num(); ++A)
    {
        for (int32 B = A + 1; B < Sites.Num(); ++B)
        {
            REQUIRE(FVector2::Distance(Sites[A].Location, Sites[B].Location) >= 4000.0f - 0.1f);
        }
        const TOptional<FPlacementSite> Same = LPlacementGridLibrary::GetSite(Settings, 77, Sites[A].Cell);
        REQUIRE(Same.IsSet());
        REQUIRE(Same.GetValue().Location == Sites[A].Location);
        REQUIRE(LRegionsLibrary::GetRegion(Sites[A].Location, Settings.Spacing) == Sites[A].Cell);
    }

    // Another salt starts elsewhere, and a chance of 0 starts nothing
    FPlacementGridSettings Other = Settings;
    Other.Salt = 1;
    CHECK(LPlacementGridLibrary::GetSite(Other, 77, Sites[0].Cell).GetValue().Location != Sites[0].Location);
    Other.Chance = 0.0f;
    CHECK(LPlacementGridLibrary::FindSites(Other, 77, FVector2(-50000.0f, -50000.0f), FVector2(50000.0f, 50000.0f)).IsEmpty());
    Settings.Chance = 0.5f;
    const int32 Half = LPlacementGridLibrary::FindSites(Settings, 77, FVector2(-200000.0f, -200000.0f), FVector2(200000.0f, 200000.0f)).Num();
    CHECK(Half > 1600 * 0.4f);
    CHECK(Half < 1600 * 0.6f);
}
