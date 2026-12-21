#include "Terrain/Library/FTerrainFill.h"

#include "Carving/Library/FTubes.h"
#include "Jobs/MJobSystem.h"
#include "Terrain/Library/FTerrainSculpts.h"
#include "Terrain/Library/FTerrainSurface.h"

void FTerrainFill::Shape(FTerrainGround& Ground, const FTerrainMove& Move, MJobSystem* Jobs)
{
    FTerrainRect Whole;
    Whole.Columns = Ground.Columns;
    Whole.Rows = Ground.Rows;
    ShapeRect(Ground, Whole, Move, Jobs);
}

void FTerrainFill::ShapeRect(FTerrainGround& Ground, const FTerrainRect& Rect, const FTerrainMove& Move, MJobSystem* Jobs)
{
    if (!FTerrainSurface::IsValid(Ground) || Rect.IsEmpty())
    {
        return;
    }
    FTerrainSculpt Sculpt = Ground.Sculpt.IsValid() ? *Ground.Sculpt : FTerrainSculpt(Ground.Columns, Ground.Rows);
    TArray<FVector> Offsets = FTerrainSculpts::Read(Sculpt, Rect);
    const FJobWork Work = [&Ground, &Rect, &Move, &Offsets](int32 Begin, int32 End, int32)
    {
        for (int32 Row = Begin; Row < End; ++Row)
        {
            for (int32 Column = 0; Column < Rect.Columns; ++Column)
            {
                const int32 GridColumn = Rect.Column + Column;
                const int32 GridRow = Rect.Row + Row;
                const FVector Point = FTerrainSurface::GetPoint(Ground, GridColumn, GridRow);
                Offsets[Row * Rect.Columns + Column] += Move(Point) - Point;
            }
        }
    };
    if (Jobs != nullptr)
    {
        Jobs->ParallelFor(Rect.Rows, 4, Work);
    }
    else
    {
        Work(0, Rect.Rows, 0);
    }
    FTerrainSculpts::Write(Sculpt, Rect, Offsets);
    Ground.Sculpt = MakeShared<const FTerrainSculpt>(MoveTemp(Sculpt));
}

void FTerrainFill::SetHeights(FTerrainGround& Ground, const TGrid2D<float>& Heights, MJobSystem* Jobs)
{
    if (Heights.IsEmpty())
    {
        return;
    }
    const FTerrainMove Move = [&Heights](const FVector& Point)
    {
        return FVector(Point.X, Point.Y, Heights.Sample(FVector2(Point.X, Point.Y)));
    };
    Shape(Ground, Move, Jobs);
}

void FTerrainFill::Carve(
    FTerrainGround& Ground, const TArray<FTubePoint>& Tube, const FTerrainCarve& Carve, MJobSystem* Jobs)
{
    if (Tube.IsEmpty() || !FTerrainSurface::IsValid(Ground))
    {
        return;
    }
    const float Bank = FMath::Max(Carve.Bank, 0.0f);
    const FTerrainMove Move = [&Tube, &Carve, Bank](const FVector& Point)
    {
        const FTubeNearest Nearest = FTubes::FindNearestFlat(Tube, FVector2(Point.X, Point.Y));
        if (Nearest.Radius <= 0.0f || Nearest.Distance >= Bank)
        {
            return Point;
        }
        const float Away = FMath::Min(Nearest.Distance + Nearest.Radius, Nearest.Radius);
        const float Below =
            Carve.bFlat ? 0.0f : FMath::Sqrt(FMath::Max(Nearest.Radius * Nearest.Radius - Away * Away, 0.0f));
        const float Bed = Nearest.Middle.Z - Below;
        if (Nearest.Distance <= 0.0f)
        {
            // A river only cuts down, a road also fills up
            return FVector(Point.X, Point.Y, Carve.bFlat ? Bed : FMath::Min(Point.Z, Bed));
        }
        const float Along = Nearest.Distance / Bank;
        const float Kept = Along * Along * (3.0f - 2.0f * Along);
        const float Edge = Carve.bFlat ? Bed : FMath::Min(Point.Z, Bed);
        return FVector(Point.X, Point.Y, FMath::Lerp(Edge, Point.Z, Kept));
    };

    // Only the samples near the tube
    FVector Low;
    FVector High;
    FTubes::GetBounds(Tube, Low, High);
    const FVector Middle = (Low + High) * 0.5f;
    const float Radius = FMath::Max(High.X - Low.X, High.Y - Low.Y) * 0.5f + Bank;
    ShapeRect(Ground, FTerrainSurface::FindRect(Ground, Middle, Radius), Move, Jobs);
}
