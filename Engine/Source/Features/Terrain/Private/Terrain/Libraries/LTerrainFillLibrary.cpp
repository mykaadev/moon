#include "Terrain/Libraries/LTerrainFillLibrary.h"

#include "Core/Jobs/Objects/MJobSystem.h"
#include "ProceduralContent/Carving/Libraries/LTubesLibrary.h"
#include "Terrain/Libraries/LTerrainSculptsLibrary.h"
#include "Terrain/Libraries/LTerrainSurfaceLibrary.h"

void LTerrainFillLibrary::Shape(FTerrainGround& Ground, const FTerrainMove& Move, MJobSystem* Jobs)
{
    FTerrainRect Whole;
    Whole.Columns = Ground.Columns;
    Whole.Rows = Ground.Rows;
    ShapeRect(Ground, Whole, Move, Jobs);
}

void LTerrainFillLibrary::ShapeRect(FTerrainGround& Ground, const FTerrainRect& Rect, const FTerrainMove& Move, MJobSystem* Jobs)
{
    if (!LTerrainSurfaceLibrary::IsValid(Ground) || Rect.IsEmpty())
    {
        return;
    }
    FTerrainSculpt Sculpt = Ground.Sculpt.IsValid() ? *Ground.Sculpt : FTerrainSculpt(Ground.Columns, Ground.Rows);
    TArray<FVector> Offsets = LTerrainSculptsLibrary::Read(Sculpt, Rect);
    const FJobWork Work = [&Ground, &Rect, &Move, &Offsets](int32 Begin, int32 End, int32)
    {
        for (int32 Row = Begin; Row < End; ++Row)
        {
            for (int32 Column = 0; Column < Rect.Columns; ++Column)
            {
                const int32 GridColumn = Rect.Column + Column;
                const int32 GridRow = Rect.Row + Row;
                const FVector Point = LTerrainSurfaceLibrary::GetPoint(Ground, GridColumn, GridRow);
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
    LTerrainSculptsLibrary::Write(Sculpt, Rect, Offsets);
    Ground.Sculpt = MakeShared<const FTerrainSculpt>(MoveTemp(Sculpt));
}

void LTerrainFillLibrary::SetHeights(FTerrainGround& Ground, const TGrid2D<float>& Heights, MJobSystem* Jobs)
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

void LTerrainFillLibrary::Carve(
    FTerrainGround& Ground, const TArray<FTubePoint>& Tube, const FTerrainCarve& Carve, MJobSystem* Jobs)
{
    if (Tube.IsEmpty() || !LTerrainSurfaceLibrary::IsValid(Ground))
    {
        return;
    }
    const float Bank = LMathLibrary::Max(Carve.Bank, 0.0f);
    const FTerrainMove Move = [&Tube, &Carve, Bank](const FVector& Point)
    {
        const FTubeNearest Nearest = LTubesLibrary::FindNearestFlat(Tube, FVector2(Point.X, Point.Y));
        if (Nearest.Radius <= 0.0f || Nearest.Distance >= Bank)
        {
            return Point;
        }
        const float Away = LMathLibrary::Min(Nearest.Distance + Nearest.Radius, Nearest.Radius);
        const float Below =
            Carve.bFlat ? 0.0f : LMathLibrary::Sqrt(LMathLibrary::Max(Nearest.Radius * Nearest.Radius - Away * Away, 0.0f));
        const float Bed = Nearest.Middle.Z - Below;
        if (Nearest.Distance <= 0.0f)
        {
            // A river only cuts down, a road also fills up
            return FVector(Point.X, Point.Y, Carve.bFlat ? Bed : LMathLibrary::Min(Point.Z, Bed));
        }
        const float Along = Nearest.Distance / Bank;
        const float Kept = Along * Along * (3.0f - 2.0f * Along);
        const float Edge = Carve.bFlat ? Bed : LMathLibrary::Min(Point.Z, Bed);
        return FVector(Point.X, Point.Y, LMathLibrary::Lerp(Edge, Point.Z, Kept));
    };

    // Only the samples near the tube
    FVector Low;
    FVector High;
    LTubesLibrary::GetBounds(Tube, Low, High);
    const FVector Middle = (Low + High) * 0.5f;
    const float Radius = LMathLibrary::Max(High.X - Low.X, High.Y - Low.Y) * 0.5f + Bank;
    ShapeRect(Ground, LTerrainSurfaceLibrary::FindRect(Ground, Middle, Radius), Move, Jobs);
}
