#include "Placement/Library/FRegions.h"

#include "Noise/Library/FSeed.h"

FRegion FRegions::GetRegion(FVector2 Location, float Size)
{
    const float Side = FMath::Max(Size, 1.0f);
    FRegion Region;
    Region.X = static_cast<int32>(FMath::Floor(Location.X / Side));
    Region.Y = static_cast<int32>(FMath::Floor(Location.Y / Side));
    return Region;
}

FVector2 FRegions::GetMin(FRegion Region, float Size)
{
    return FVector2(static_cast<float>(Region.X), static_cast<float>(Region.Y)) * FMath::Max(Size, 1.0f);
}

FVector2 FRegions::GetCenter(FRegion Region, float Size)
{
    return GetMin(Region, Size) + FVector2::One() * (FMath::Max(Size, 1.0f) * 0.5f);
}

TArray<FRegion> FRegions::GetRegionsInBox(FVector2 Min, FVector2 Max, float Size)
{
    TArray<FRegion> Regions;
    const FRegion First = GetRegion(Min, Size);
    const FRegion Last = GetRegion(Max, Size);
    for (int32 Y = First.Y; Y <= Last.Y; ++Y)
    {
        for (int32 X = First.X; X <= Last.X; ++X)
        {
            FRegion Region;
            Region.X = X;
            Region.Y = Y;
            Regions.Add(Region);
        }
    }
    return Regions;
}

TArray<FRegion> FRegions::GetRegionsInRadius(FVector2 Center, float Radius, float Size)
{
    const float Side = FMath::Max(Size, 1.0f);
    const FVector2 Reach = FVector2::One() * FMath::Max(Radius, 0.0f);
    TArray<FRegion> Regions = GetRegionsInBox(Center - Reach, Center + Reach, Side);

    // The nearest point of each square to the middle of the circle tells whether the square touches it
    const auto GetGap = [Center, Side](FRegion Region)
    {
        const FVector2 Low = GetMin(Region, Side);
        const FVector2 Nearest = FVector2(FMath::Clamp(Center.X, Low.X, Low.X + Side), FMath::Clamp(Center.Y, Low.Y, Low.Y + Side));
        return FVector2::DistanceSquared(Center, Nearest);
    };
    Regions.RemoveAll([&](FRegion Region) { return GetGap(Region) > Radius * Radius; });
    Regions.StableSort([&](FRegion A, FRegion B)
    {
        return FVector2::DistanceSquared(Center, GetCenter(A, Side)) < FVector2::DistanceSquared(Center, GetCenter(B, Side));
    });
    return Regions;
}

uint64 FRegions::GetSeed(uint64 Seed, FRegion Region)
{
    return FSeed::Hash(Seed, Region.X, Region.Y);
}
