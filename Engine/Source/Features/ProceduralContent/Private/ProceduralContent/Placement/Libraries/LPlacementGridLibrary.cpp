#include "ProceduralContent/Placement/Libraries/LPlacementGridLibrary.h"

#include "ProceduralContent/Noise/Libraries/LSeedLibrary.h"
#include "ProceduralContent/Placement/Libraries/LRegionsLibrary.h"

namespace
{
    /** The uses of a square's random number */
    constexpr uint64 ChanceUse = 1;
    constexpr uint64 XUse = 2;
    constexpr uint64 YUse = 3;
    constexpr uint64 SiteUse = 4;

    /** A number from 0 to 1 for Use of Hash, spread as Spread says */
    float GetShare(uint64 Hash, uint64 Use, EPlacementSpread Spread)
    {
        const float First = LSeedLibrary::ToFraction(LSeedLibrary::Combine(Hash, Use));
        if (Spread == EPlacementSpread::Uniform)
        {
            return First;
        }
        return (First + LSeedLibrary::ToFraction(LSeedLibrary::Combine(Hash, Use + 16))) * 0.5f;
    }
}

TOptional<FPlacementSite> LPlacementGridLibrary::GetSite(const FPlacementGridSettings& Settings, uint64 Seed, FRegion Cell)
{
    const uint64 GridSeed = LSeedLibrary::Combine(Seed, static_cast<uint64>(static_cast<uint32>(Settings.Salt)));
    const uint64 Hash = LRegionsLibrary::GetSeed(GridSeed, Cell);
    if (LSeedLibrary::ToFraction(LSeedLibrary::Combine(Hash, ChanceUse)) >= Settings.Chance)
    {
        return {};
    }

    // A start lies in the first Spacing - Separation of its square, so the next square's start is Separation away
    const float Spacing = LMathLibrary::Max(Settings.Spacing, 1.0f);
    const float Free = LMathLibrary::Max(Spacing - LMathLibrary::Clamp(Settings.Separation, 0.0f, Spacing), 0.0f);
    FPlacementSite Site;
    Site.Cell = Cell;
    Site.Location = LRegionsLibrary::GetMin(Cell, Spacing)
                    + FVector2(GetShare(Hash, XUse, Settings.Spread), GetShare(Hash, YUse, Settings.Spread)) * Free;
    Site.Seed = LSeedLibrary::Combine(Hash, SiteUse);
    return Site;
}

TArray<FPlacementSite> LPlacementGridLibrary::FindSites(const FPlacementGridSettings& Settings, uint64 Seed, FVector2 Min, FVector2 Max)
{
    TArray<FPlacementSite> Sites;
    for (const FRegion Cell : LRegionsLibrary::GetRegionsInBox(Min, Max, Settings.Spacing))
    {
        const TOptional<FPlacementSite> Site = GetSite(Settings, Seed, Cell);
        if (Site.IsSet())
        {
            const FVector2 Location = Site.GetValue().Location;
            if (Location.X >= Min.X && Location.Y >= Min.Y && Location.X <= Max.X && Location.Y <= Max.Y)
            {
                Sites.Add(Site.GetValue());
            }
        }
    }
    return Sites;
}
