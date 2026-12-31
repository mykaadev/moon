#include "Terrain/Objects/MTerrainRefiner.h"

#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Profiling/Objects/MTraceScope.h"
#include "Terrain/Libraries/LTerrainPaintsLibrary.h"
#include "Terrain/Libraries/LTerrainSculptsLibrary.h"
#include "Terrain/Libraries/LTerrainSurfaceLibrary.h"

/** How many samples a tile has along a side, and in all */
static constexpr int32 Side = FTerrainTile::Side;
static constexpr int32 TileSamples = Side * Side;

int32 MTerrainRefiner::GetParts(const FTerrainGround& Ground, float Detail)
{
    if (Detail <= 0.0f || !LTerrainSurfaceLibrary::IsValid(Ground))
    {
        return 1;
    }
    const FVector2 Cell = LTerrainSurfaceLibrary::GetCellSize(Ground);
    const int32 Squares = LMathLibrary::Max(Ground.Columns, Ground.Rows) - 1;
    int32 Parts = 1;
    while (Parts < 8 && LMathLibrary::Max(Cell.X, Cell.Y) > Detail * 1.01f * static_cast<float>(Parts)
        && Squares * Parts * 2 < MostSamples)
    {
        Parts *= 2;
    }
    return Parts;
}

void MTerrainRefiner::Refine(FTerrainGround& Ground, float Detail, MJobSystem* Jobs)
{
    const int32 NewParts = GetParts(Ground, Detail);
    if (NewParts == 1)
    {
        Parts = 1;
        Result.Reset();
        Last = FTerrainGround();
        return;
    }
    const FTerrainGround Coarse = Ground;
    const bool bSame = Result.IsValid() && NewParts == Parts && Last.Heights == Ground.Heights
        && Last.HeightRange == Ground.HeightRange && Last.Size == Ground.Size && Last.Columns == Ground.Columns
        && Last.Rows == Ground.Rows;
    if (!bSame || Last.Sculpt != Ground.Sculpt)
    {
        ENGINE_TRACE_SCOPE("Terrain.Refine");
        Parts = NewParts;
        FTerrainSculpt Made =
            bSame ? *Result : FTerrainSculpt((Ground.Columns - 1) * Parts + 1, (Ground.Rows - 1) * Parts + 1);
        TArray<uint8> Stale;
        Stale.SetNum(Made.Tiles.Num(), bSame ? 0 : 1);
        const FTerrainSculpt Empty(Ground.Columns, Ground.Rows);
        const FTerrainSculpt& Old = Last.Sculpt.IsValid() ? *Last.Sculpt : Empty;
        const FTerrainSculpt& New = Ground.Sculpt.IsValid() ? *Ground.Sculpt : Empty;
        for (int32 Tile = 0; bSame && Tile < New.Tiles.Num(); ++Tile)
        {
            if (Old.Tiles[Tile] == New.Tiles[Tile] && Old.PaintTiles[Tile] == New.PaintTiles[Tile])
            {
                continue;
            }

            // A curve looks two samples far
            const int32 Column = Tile % New.GetTilesAcross() * Side;
            const int32 Row = Tile / New.GetTilesAcross() * Side;
            const int32 FirstX = LMathLibrary::Max((Column - 2) * Parts, 0) / Side;
            const int32 FirstY = LMathLibrary::Max((Row - 2) * Parts, 0) / Side;
            const int32 LastX = LMathLibrary::Min((Column + Side + 1) * Parts, Made.Columns - 1) / Side;
            const int32 LastY = LMathLibrary::Min((Row + Side + 1) * Parts, Made.Rows - 1) / Side;
            for (int32 Y = FirstY; Y <= LastY; ++Y)
            {
                for (int32 X = FirstX; X <= LastX; ++X)
                {
                    Stale[Y * Made.GetTilesAcross() + X] = 1;
                }
            }
        }
        TArray<int32> Work;
        for (int32 Tile = 0; Tile < Stale.Num(); ++Tile)
        {
            if (Stale[Tile] != 0)
            {
                Work.Add(Tile);
            }
        }
        MJobSystem::RunEach(Jobs, Work.Num(), 16, [&](int32 Index) { MakeTile(Coarse, Work[Index], Made); });
        TileCount += Work.Num();
        Last = Coarse;
        Result = MakeShared<const FTerrainSculpt>(MoveTemp(Made));
    }

    // The heights of the image are in what is moved now
    Ground.Columns = Result->Columns;
    Ground.Rows = Result->Rows;
    Ground.Heights.Reset();
    Ground.Sculpt = Result;
    Ground.bModified = true;
}

void MTerrainRefiner::MakeTile(const FTerrainGround& Ground, int32 Index, FTerrainSculpt& Out) const
{
    const int32 FirstColumn = Index % Out.GetTilesAcross() * Side;
    const int32 FirstRow = Index / Out.GetTilesAcross() * Side;

    // The samples of Ground around the tile, one more on each side than the squares under it have
    static constexpr int32 MostAround = Side + 4;
    const int32 Around = (Side - 1) / Parts + 4;
    const int32 Left = FirstColumn / Parts - 1;
    const int32 Top = FirstRow / Parts - 1;
    const auto Read = [&Ground](int32 X, int32 Y)
    {
        FVector Base = LTerrainSurfaceLibrary::GetBasePoint(Ground, X, Y);
        Base.Z = 0.0f;
        return LTerrainSurfaceLibrary::GetPoint(Ground, X, Y) - Base;
    };

    // Beyond the edge the ground goes on as steep as it is there
    const auto ReadRow = [&Ground, &Read](int32 X, int32 Y)
    {
        const int32 Edge = LMathLibrary::Clamp(X, 0, Ground.Columns - 1);
        const int32 Inner = X < 0 ? 1 : Ground.Columns - 2;
        return X == Edge ? Read(X, Y) : Read(Edge, Y) + (Read(Edge, Y) - Read(Inner, Y)) * static_cast<float>(LMathLibrary::Abs(X - Edge));
    };
    FVector Moved[MostAround][MostAround];
    bool bMoved = false;
    for (int32 Row = 0; Row < Around; ++Row)
    {
        const int32 Y = Top + Row;
        const int32 Edge = LMathLibrary::Clamp(Y, 0, Ground.Rows - 1);
        const int32 Inner = Y < 0 ? 1 : Ground.Rows - 2;
        for (int32 Column = 0; Column < Around; ++Column)
        {
            const FVector Here = ReadRow(Left + Column, Edge);
            Moved[Row][Column] = Y == Edge ? Here : Here + (Here - ReadRow(Left + Column, Inner)) * static_cast<float>(LMathLibrary::Abs(Y - Edge));
            bMoved = bMoved || !(Moved[Row][Column] == FVector::Zero());
        }
    }
    TArray<FVector> Offsets;
    if (bMoved)
    {
        Offsets.SetNum(TileSamples);
        for (int32 Sample = 0; Sample < TileSamples; ++Sample)
        {
            const int32 Column = LMathLibrary::Min(FirstColumn + Sample % Side, Out.Columns - 1);
            const int32 Row = LMathLibrary::Min(FirstRow + Sample / Side, Out.Rows - 1);
            const int32 X = Column / Parts - Left;
            const int32 Y = Row / Parts - Top;
            const float Across = static_cast<float>(Column % Parts) / static_cast<float>(Parts);
            const float Down = static_cast<float>(Row % Parts) / static_cast<float>(Parts);

            // On a sample's own row or column the others play no part, so its height stays to the bit
            FVector Rows[4];
            for (int32 Each = 0; Each < 4; ++Each)
            {
                const FVector* const Line = Moved[Down == 0.0f ? Y : Y - 1 + Each];
                Rows[Each] = Across == 0.0f ? Line[X] : Bend(Line[X - 1], Line[X], Line[X + 1], Line[X + 2], Across);
            }
            Offsets[Sample] = Down == 0.0f ? Rows[1] : Bend(Rows[0], Rows[1], Rows[2], Rows[3], Down);
        }
    }
    LTerrainSculptsLibrary::SetTile(Out, Index, MoveTemp(Offsets));

    // Paint is mixed straight between the samples
    TArray<uint8> Weights;
    if (Ground.Sculpt.IsValid() && LTerrainPaintsLibrary::HasPaint(*Ground.Sculpt))
    {
        Weights.SetNum(LTerrainPaintsLibrary::MaxSurfaces * TileSamples);
        for (int32 Each = 0; Each < Weights.Num(); ++Each)
        {
            const int32 Surface = Each / TileSamples;
            const int32 Column = FirstColumn + Each % TileSamples % Side;
            const int32 Row = FirstRow + Each % TileSamples / Side;
            if (Column >= Out.Columns || Row >= Out.Rows)
            {
                continue;
            }
            const int32 X = LMathLibrary::Min(Column / Parts, Ground.Columns - 2);
            const int32 Y = LMathLibrary::Min(Row / Parts, Ground.Rows - 2);
            const int32 Right = Column - X * Parts;
            const int32 Below = Row - Y * Parts;
            const FTerrainSculpt& Paint = *Ground.Sculpt;
            const int32 Upper = Paint.GetPaint(Surface, X, Y) * (Parts - Right) + Paint.GetPaint(Surface, X + 1, Y) * Right;
            const int32 Lower =
                Paint.GetPaint(Surface, X, Y + 1) * (Parts - Right) + Paint.GetPaint(Surface, X + 1, Y + 1) * Right;
            Weights[Each] = static_cast<uint8>((Upper * (Parts - Below) + Lower * Below) / (Parts * Parts));
        }
    }
    LTerrainPaintsLibrary::SetTile(Out, Index, Weights);
}

float MTerrainRefiner::GetSlope(float Before, float After)
{
    const float Most = 3.0f * LMathLibrary::Min(LMathLibrary::Abs(Before), LMathLibrary::Abs(After));
    return LMathLibrary::Clamp((Before + After) * 0.5f, -Most, Most);
}

FVector MTerrainRefiner::Bend(const FVector& A, const FVector& B, const FVector& C, const FVector& D, float Share)
{
    const float Square = Share * Share;
    const float Cube = Square * Share;
    const float ToC = 3.0f * Square - 2.0f * Cube;
    const float FromB = Cube - 2.0f * Square + Share;
    const float FromC = Cube - Square;
    const auto Mix = [ToC, FromB, FromC](float Before, float First, float Second, float After)
    {
        const float Way = Second - First;
        return First + Way * ToC + GetSlope(First - Before, Way) * FromB + GetSlope(Way, After - Second) * FromC;
    };
    return FVector(Mix(A.X, B.X, C.X, D.X), Mix(A.Y, B.Y, C.Y, D.Y), Mix(A.Z, B.Z, C.Z, D.Z));
}
