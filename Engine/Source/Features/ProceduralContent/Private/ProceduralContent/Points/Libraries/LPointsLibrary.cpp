#include "ProceduralContent/Points/Libraries/LPointsLibrary.h"

#include "ProceduralContent/Noise/Libraries/LSeedLibrary.h"
#include "ProceduralContent/Points/Libraries/LPointSeedsLibrary.h"

namespace
{
    /** The uses of a point's seed in Randomize */
    constexpr uint64 OffsetAngleUse = 2;
    constexpr uint64 OffsetDistanceUse = 3;
    constexpr uint64 YawUse = 4;
    constexpr uint64 ScaleUse = 5;
    constexpr uint64 PickUse = 6;

    // Points sorted into squares of the ground, to find the near ones without looking at all of them
    class FPointBuckets final
    {
    public: // Functions
        /** Buckets of CellSize, larger than any two extents together */
        explicit FPointBuckets(float InCellSize)
            : CellSize(LMathLibrary::Max(InCellSize, 1.0f))
        {
        }

        /** Puts Point, the Index of a list, in its square */
        void Add(const FProceduralPoint& Point, int32 Index) { Buckets.FindOrAdd(GetKey(GetColumn(Point.Location.X), GetColumn(Point.Location.Y))).Add(Index); }

        /** True when Visit gives true for an index near Point */
        template <typename FunctionType>
        bool AnyNear(const FProceduralPoint& Point, FunctionType&& Visit) const
        {
            const int32 Column = GetColumn(Point.Location.X);
            const int32 Row = GetColumn(Point.Location.Y);
            for (int32 Y = Row - 1; Y <= Row + 1; ++Y)
            {
                for (int32 X = Column - 1; X <= Column + 1; ++X)
                {
                    if (const TArray<int32>* const Found = Buckets.Find(GetKey(X, Y)))
                    {
                        for (const int32 Index : *Found)
                        {
                            if (Visit(Index))
                            {
                                return true;
                            }
                        }
                    }
                }
            }
            return false;
        }

    private: // Functions
        /** The square along one axis that Value falls in */
        [[nodiscard]] int32 GetColumn(float Value) const { return static_cast<int32>(LMathLibrary::Floor(Value / CellSize)); }

        /** The key of the square (X, Y) */
        [[nodiscard]] static uint64 GetKey(int32 X, int32 Y) { return (static_cast<uint64>(static_cast<uint32>(X)) << 32) | static_cast<uint32>(Y); }

    private: // Variables
        /** The side of a square */
        float CellSize = 1.0f;

        /** The indices in each square */
        TMap<uint64, TArray<int32>> Buckets;
    };

    /** True when A and B, spheres of their extents, overlap */
    bool Overlap(const FProceduralPoint& A, const FProceduralPoint& B)
    {
        const float Reach = A.Extent + B.Extent;
        const FVector Offset = A.Location - B.Location;
        return Reach > 0.0f && FVector::DotProduct(Offset, Offset) < Reach * Reach;
    }

    /** The largest extent among Points */
    float GetLargestExtent(TArrayView<const FProceduralPoint> Points)
    {
        float Largest = 0.0f;
        for (const FProceduralPoint& Point : Points)
        {
            Largest = LMathLibrary::Max(Largest, Point.Extent);
        }
        return Largest;
    }
}

void LPointsLibrary::FilterByDensity(TArray<FProceduralPoint>& Points, float Min, float Max)
{
    Points.RemoveAll([Min, Max](const FProceduralPoint& Point) { return Point.Density < Min || Point.Density > Max; });
}

void LPointsLibrary::Thin(TArray<FProceduralPoint>& Points, const FPointDensity& Density)
{
    for (FProceduralPoint& Point : Points)
    {
        if (Density)
        {
            Point.Density *= LMathLibrary::Clamp(Density(FVector2(Point.Location.X, Point.Location.Y)), 0.0f, 1.0f);
        }
    }
    Points.RemoveAll([](const FProceduralPoint& Point) { return LPointSeedsLibrary::GetStayFraction(Point) >= Point.Density; });
}

void LPointsLibrary::Prune(TArray<FProceduralPoint>& Points, EPruneOrder Order)
{
    const float Largest = GetLargestExtent(Points);
    if (Largest <= 0.0f)
    {
        return;
    }
    TArray<int32> Turns;
    Turns.Reserve(Points.Num());
    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        Turns.Add(Index);
    }
    if (Order != EPruneOrder::InOrder)
    {
        const bool bLargest = Order == EPruneOrder::LargestFirst;
        Turns.StableSort([&Points, bLargest](int32 A, int32 B)
        {
            return bLargest ? Points[A].Extent > Points[B].Extent : Points[A].Extent < Points[B].Extent;
        });
    }

    FPointBuckets Buckets(Largest * 2.0f);
    TArray<uint8> Kept;
    Kept.SetNum(Points.Num(), 0);
    for (const int32 Index : Turns)
    {
        const FProceduralPoint& Point = Points[Index];
        if (!Buckets.AnyNear(Point, [&](int32 Other) { return Overlap(Point, Points[Other]); }))
        {
            Buckets.Add(Point, Index);
            Kept[Index] = 1;
        }
    }
    TArray<FProceduralPoint> Left;
    Left.Reserve(Points.Num());
    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        if (Kept[Index] != 0)
        {
            Left.Add(Points[Index]);
        }
    }
    Points = MoveTemp(Left);
}

void LPointsLibrary::Subtract(TArray<FProceduralPoint>& Points, TArrayView<const FProceduralPoint> Others)
{
    const float Largest = LMathLibrary::Max(GetLargestExtent(Points), GetLargestExtent(Others));
    if (Largest <= 0.0f || Others.IsEmpty())
    {
        return;
    }
    FPointBuckets Buckets(Largest * 2.0f);
    for (int32 Index = 0; Index < Others.Num(); ++Index)
    {
        Buckets.Add(Others[Index], Index);
    }
    Points.RemoveAll([&](const FProceduralPoint& Point)
    {
        return Buckets.AnyNear(Point, [&](int32 Other) { return Overlap(Point, Others[Other]); });
    });
}

void LPointsLibrary::Randomize(TArray<FProceduralPoint>& Points, const FPointJitter& Jitter)
{
    for (FProceduralPoint& Point : Points)
    {
        if (Jitter.Offset > 0.0f)
        {
            // The square root spreads the points evenly over the disc, not crowded at its middle
            const float Angle = LSeedLibrary::ToFraction(LPointSeedsLibrary::Get(Point, OffsetAngleUse)) * 6.28318531f;
            const float Distance = Jitter.Offset * LMathLibrary::Sqrt(LSeedLibrary::ToFraction(LPointSeedsLibrary::Get(Point, OffsetDistanceUse)));
            const FVector2 Offset = FVector2::FromAngle(Angle) * Distance;
            Point.Location += FVector(Offset.X, Offset.Y, 0.0f);
        }
        Point.Yaw = LSeedLibrary::ToRange(LPointSeedsLibrary::Get(Point, YawUse), Jitter.MinYaw, Jitter.MaxYaw);
        const float Scale = LSeedLibrary::ToRange(LPointSeedsLibrary::Get(Point, ScaleUse), Jitter.MinScale, Jitter.MaxScale);
        Point.Scale *= Scale;
        Point.Extent *= Scale;
    }
}

void LPointsLibrary::SetExtent(TArray<FProceduralPoint>& Points, float Extent)
{
    for (FProceduralPoint& Point : Points)
    {
        Point.Extent = LMathLibrary::Max(Extent, 0.0f);
    }
}

int32 LPointsLibrary::PickWeighted(const FProceduralPoint& Point, TArrayView<const float> Weights)
{
    return LSeedLibrary::PickWeighted(LPointSeedsLibrary::Get(Point, PickUse), Weights);
}
