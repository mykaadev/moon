#include "Rendering/Library/FShadowPages.h"

#include "Rendering/RenderingTypes.h"

FVector FShadowPages::GetSunDirection(const FSceneView& View, bool bInSteps)
{
    const FVector Exact = View.SunDirection.GetSafeNormal();
    const FVector Sun = Exact.IsNearlyZero() ? FVector(0.0f, 0.0f, -1.0f) : Exact;
    if (!bInSteps)
    {
        return Sun;
    }

    // Within half a degree of straight up or down it stands still, as its turn means nothing there
    static constexpr float StepsPerDegree = 10.0f;
    const int32 Pitch =
        FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Sun.Z, -1.0f, 1.0f))) * StepsPerDegree);
    if (FMath::Abs(Pitch) >= 895)
    {
        return FVector(0.0f, 0.0f, Pitch > 0 ? 1.0f : -1.0f);
    }
    const int32 Yaw = FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Atan2(Sun.Y, Sun.X)) * StepsPerDegree);
    const float YawRadians = FMath::DegreesToRadians(static_cast<float>(Yaw) / StepsPerDegree);
    const float PitchRadians = FMath::DegreesToRadians(static_cast<float>(Pitch) / StepsPerDegree);
    return FVector(FMath::Cos(PitchRadians) * FMath::Cos(YawRadians), FMath::Cos(PitchRadians) * FMath::Sin(YawRadians),
        FMath::Sin(PitchRadians));
}

FShadowPages::FAxes FShadowPages::GetAxes(const FVector& Along)
{
    const FVector Reference = FMath::Abs(Along.Z) < 0.99f ? FVector::Up() : FVector::Forward();
    FAxes Axes;
    Axes.Right = FVector::CrossProduct(Reference, Along).GetSafeNormal();
    Axes.Down = FVector::CrossProduct(Axes.Right, Along);
    Axes.Along = Along;
    return Axes;
}

float FShadowPages::GetTexelSize(int32 Level)
{
    return SharpestTexel * static_cast<float>(1 << Level);
}

int32 FShadowPages::GetLevelCount(float Distance)
{
    // The eye may be at the edge of its page, so one page less than the lasting ones is sure
    for (int32 Level = 0; Level < MaxLevels - 1; ++Level)
    {
        if (GetTexelSize(Level) * static_cast<float>((LastingPages - 1) * PageInside) >= Distance)
        {
            return Level + 1;
        }
    }
    return MaxLevels;
}

FShadowPageLevel FShadowPages::GetLevel(const FAxes& Axes, const FVector& Eye, int32 Level)
{
    FShadowPageLevel Made;
    Made.TexelSize = GetTexelSize(Level);
    Made.PageSize = Made.TexelSize * static_cast<float>(PageInside);
    const double Column = GetAlong(Axes.Right, Eye) / static_cast<double>(Made.PageSize);
    const double Row = GetAlong(Axes.Down, Eye) / static_cast<double>(Made.PageSize);
    const double WholeColumn = FMath::Floor(Column);
    const double WholeRow = FMath::Floor(Row);
    Made.EyeColumn = static_cast<int32>(WholeColumn);
    Made.EyeRow = static_cast<int32>(WholeRow);
    Made.EyePlace = FVector2(static_cast<float>(Column - WholeColumn), static_cast<float>(Row - WholeRow));
    return Made;
}

FShadowPages::FDepthCell FShadowPages::GetDepthCell(const FAxes& Axes, const FVector& Eye, float Distance)
{
    // The map reaches two and a half times the distance up and down the light: a page is drawn again when the eye
    // is more than two cells from where it was, and then shadows still end inside its depth
    FDepthCell Made;
    Made.Size = Distance * 0.5f;
    Made.DepthPerCentimeter = 1.0f / (Distance * 5.0f);
    const double Along = GetAlong(Axes.Along, Eye) / static_cast<double>(Made.Size);
    const double Whole = FMath::Floor(Along + 0.5);
    Made.Cell = static_cast<int32>(Whole);
    Made.EyeDepth = static_cast<float>((Along - Whole) * static_cast<double>(Made.Size));
    return Made;
}

int32 FShadowPages::GetPageCount(uint32 Width, uint32 Height)
{
    // A page for every 39 by 39 pixels, in whole rows of the pool
    static constexpr uint64 PixelsPerPage = 1536;
    const uint64 Asked = static_cast<uint64>(Width) * static_cast<uint64>(Height) / PixelsPerPage;
    const int32 Pages = static_cast<int32>(FMath::Clamp<uint64>(Asked, 256, 2048));
    return (Pages + PoolAcross - 1) / PoolAcross * PoolAcross;
}

int32 FShadowPages::GetTileCount(int32 PageCount)
{
    // The pages of one surface lie side by side, so a tile draws about eight of its sixteen
    static constexpr int32 PagesPerTile = 8;
    const int32 Tiles = FMath::Clamp(PageCount / PagesPerTile, 32, 64);
    return (Tiles + TilesAcross - 1) / TilesAcross * TilesAcross;
}

double FShadowPages::GetAlong(const FVector& Axis, const FVector& Point)
{
    return static_cast<double>(Axis.X) * static_cast<double>(Point.X)
        + static_cast<double>(Axis.Y) * static_cast<double>(Point.Y)
        + static_cast<double>(Axis.Z) * static_cast<double>(Point.Z);
}
