#include "ProceduralContent/Points/Libraries/LScatterLibrary.h"

#include "ProceduralContent/Noise/Libraries/LSeedLibrary.h"
#include "ProceduralContent/Points/Libraries/LPointSeedsLibrary.h"

namespace
{
    inline constexpr FLogCategory LogScatter("Scatter");

    /** How many tries Poisson disk makes around each point before it gives the point up */
    constexpr int32 PoissonTries = 30;

    /** The most squares that one scatter looks at, so a slip in the units does not fill the memory */
    constexpr int64 MostCells = 16 * 1024 * 1024;

    /** A point at Location with a seed of its place */
    FProceduralPoint MakePoint(FVector2 Location, uint64 Seed)
    {
        FProceduralPoint Point;
        Point.Location = FVector(Location.X, Location.Y, 0.0f);
        Point.Seed = Seed;
        return Point;
    }
}

TArray<FProceduralPoint> LScatterLibrary::PoissonDisk(FVector2 Min, FVector2 Max, float Spacing, uint64 Seed, const FPointDensity& Density)
{
    TArray<FProceduralPoint> Points;
    const FVector2 Size = Max - Min;
    if (Size.X <= 0.0f || Size.Y <= 0.0f || Spacing <= 0.0f)
    {
        return Points;
    }

    // A square of the background grid holds at most one point, so a check looks at the 5 by 5 squares around it
    const float CellSize = Spacing / 1.41421356f;
    const int32 Columns = static_cast<int32>(LMathLibrary::Ceil(Size.X / CellSize));
    const int32 Rows = static_cast<int32>(LMathLibrary::Ceil(Size.Y / CellSize));
    if (static_cast<int64>(Columns) * Rows > MostCells)
    {
        LLogLibrary::Warning(LogScatter, "Poisson disk over {} by {} cm with a spacing of {} cm needs too many points. Scatter a smaller area or use a larger spacing.", Size.X, Size.Y, Spacing);
        return Points;
    }
    TArray<int32> Grid;
    Grid.SetNum(Columns * Rows, IndexNone);
    TArray<FVector2> Placed;
    TArray<int32> Active;
    FRandomStream Random(Seed);

    const auto GetCell = [&](FVector2 Location, int32& OutColumn, int32& OutRow)
    {
        OutColumn = LMathLibrary::Clamp(static_cast<int32>((Location.X - Min.X) / CellSize), 0, Columns - 1);
        OutRow = LMathLibrary::Clamp(static_cast<int32>((Location.Y - Min.Y) / CellSize), 0, Rows - 1);
    };
    const auto Add = [&](FVector2 Location)
    {
        int32 Column = 0;
        int32 Row = 0;
        GetCell(Location, Column, Row);
        Grid[Row * Columns + Column] = Placed.Num();
        Active.Add(Placed.Num());
        Placed.Add(Location);
    };
    const auto IsFree = [&](FVector2 Location)
    {
        int32 Column = 0;
        int32 Row = 0;
        GetCell(Location, Column, Row);
        for (int32 Y = LMathLibrary::Max(Row - 2, 0); Y <= LMathLibrary::Min(Row + 2, Rows - 1); ++Y)
        {
            for (int32 X = LMathLibrary::Max(Column - 2, 0); X <= LMathLibrary::Min(Column + 2, Columns - 1); ++X)
            {
                const int32 Other = Grid[Y * Columns + X];
                if (Other != IndexNone && FVector2::DistanceSquared(Placed[Other], Location) < Spacing * Spacing)
                {
                    return false;
                }
            }
        }
        return true;
    };

    Add(Min + FVector2(Random.Fraction() * Size.X, Random.Fraction() * Size.Y));
    while (!Active.IsEmpty())
    {
        const int32 Pick = Random.IntInRange(0, Active.Num() - 1);
        const FVector2 From = Placed[Active[Pick]];
        bool bFound = false;
        for (int32 Try = 0; Try < PoissonTries && !bFound; ++Try)
        {
            // Uniform over the ring from Spacing to twice Spacing
            const float Angle = Random.Fraction() * 6.28318531f;
            const float Distance = Spacing * LMathLibrary::Sqrt(1.0f + 3.0f * Random.Fraction());
            const FVector2 Candidate = From + FVector2::FromAngle(Angle) * Distance;
            if (Candidate.X >= Min.X && Candidate.Y >= Min.Y && Candidate.X < Max.X && Candidate.Y < Max.Y && IsFree(Candidate))
            {
                Add(Candidate);
                bFound = true;
            }
        }
        if (!bFound)
        {
            Active.RemoveAtSwap(Pick);
        }
    }

    Points.Reserve(Placed.Num());
    for (const FVector2& Location : Placed)
    {
        FProceduralPoint Point = MakePoint(Location,
            LSeedLibrary::Hash(Seed, LMathLibrary::RoundToInt(Location.X), LMathLibrary::RoundToInt(Location.Y)));
        if (ApplyDensity(Point, Density))
        {
            Points.Add(Point);
        }
    }
    return Points;
}

TArray<FProceduralPoint> LScatterLibrary::JitteredGrid(
    FVector2 Min, FVector2 Max, float CellSize, float Jitter, uint64 Seed, const FPointDensity& Density)
{
    TArray<FProceduralPoint> Points;
    if (Max.X <= Min.X || Max.Y <= Min.Y || CellSize <= 0.0f)
    {
        return Points;
    }
    const int32 FirstColumn = static_cast<int32>(LMathLibrary::Floor(Min.X / CellSize));
    const int32 FirstRow = static_cast<int32>(LMathLibrary::Floor(Min.Y / CellSize));
    const int32 LastColumn = static_cast<int32>(LMathLibrary::Floor(Max.X / CellSize));
    const int32 LastRow = static_cast<int32>(LMathLibrary::Floor(Max.Y / CellSize));
    if (static_cast<int64>(LastColumn - FirstColumn + 1) * (LastRow - FirstRow + 1) > MostCells)
    {
        LLogLibrary::Warning(LogScatter, "A jittered grid over {} by {} cm with squares of {} cm needs too many points. Scatter a smaller area or use larger squares.", Max.X - Min.X, Max.Y - Min.Y, CellSize);
        return Points;
    }
    const float Spread = LMathLibrary::Clamp(Jitter, 0.0f, 1.0f) * CellSize;
    for (int32 Row = FirstRow; Row <= LastRow; ++Row)
    {
        for (int32 Column = FirstColumn; Column <= LastColumn; ++Column)
        {
            const uint64 Hash = LSeedLibrary::Hash(Seed, Column, Row);
            const FVector2 Middle = FVector2(static_cast<float>(Column) + 0.5f, static_cast<float>(Row) + 0.5f) * CellSize;
            const FVector2 Offset = FVector2(LSeedLibrary::ToFraction(LSeedLibrary::Combine(Hash, 1)) - 0.5f, LSeedLibrary::ToFraction(LSeedLibrary::Combine(Hash, 2)) - 0.5f);
            const FVector2 Location = Middle + Offset * Spread;
            if (Location.X < Min.X || Location.Y < Min.Y || Location.X >= Max.X || Location.Y >= Max.Y)
            {
                continue;
            }
            FProceduralPoint Point = MakePoint(Location, Hash);
            if (ApplyDensity(Point, Density))
            {
                Points.Add(Point);
            }
        }
    }
    return Points;
}

bool LScatterLibrary::ApplyDensity(FProceduralPoint& Point, const FPointDensity& Density)
{
    if (!Density)
    {
        return true;
    }
    Point.Density = LMathLibrary::Clamp(Density(FVector2(Point.Location.X, Point.Location.Y)), 0.0f, 1.0f);
    return LPointSeedsLibrary::GetStayFraction(Point) < Point.Density;
}
