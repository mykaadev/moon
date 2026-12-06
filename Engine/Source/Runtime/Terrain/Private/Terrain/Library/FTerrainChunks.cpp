#include "Terrain/Library/FTerrainChunks.h"

#include "Meshes/Library/FMeshes.h"
#include "Terrain/Library/FAreas.h"

// The fewest cells a side that a coarser level of detail keeps
static constexpr int32 MinLodQuads = 4;

// The part of a cell's size that a skirt reaches below the deepest gap it hides, so even
// neighbors that meet exactly leave no sparkle between them
static constexpr float SkirtMargin = 0.05f;

int32 FTerrainChunks::GetChunkCount(int32 Samples, int32 ChunkQuads)
{
    const int32 Quads = FMath::Max(ChunkQuads, 1);
    return Samples < 2 ? 0 : (Samples - 2) / Quads + 1;
}

FVector FTerrainChunks::GetChunkOrigin(const FGrayImage& Heights, FVector2 Size, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
{
    const int32 Quads = FMath::Max(ChunkQuads, 1);
    FVector Origin = GetSamplePosition(Heights, Size, {0.0f, 0.0f}, FMath::Min(ChunkX * Quads, Heights.Width - 1), FMath::Min(ChunkY * Quads, Heights.Height - 1));
    Origin.Z = 0.0f;
    return Origin;
}

FMeshData FTerrainChunks::Build(const FGrayImage& Heights, TArrayView<const uint8> Holes, FVector2 Size, FVector2 HeightRange, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
{
    FMeshData Data;
    const int32 Width = Heights.Width;
    const int32 Height = Heights.Height;
    if (Width < 2 || Height < 2 || Heights.Pixels.Num() != Width * Height)
    {
        Data.Warnings.Add("A terrain needs a height image of at least 2 by 2 pixels.");
        return Data;
    }
    const int32 Quads = FMath::Max(ChunkQuads, 1);
    const int32 FirstColumn = ChunkX * Quads;
    const int32 FirstRow = ChunkY * Quads;
    if ((Width - 1) % Quads != 0 || (Height - 1) % Quads != 0)
    {
        Data.Warnings.Add(FString::Format("The height image's {} by {} cells do not divide into chunks of {}, so the last chunks repeat its last row and column.", Width - 1, Height - 1, Quads));
    }
    const bool bHasHoles = Holes.Num() == (Width - 1) * (Height - 1);
    const auto IsHoleCell = [&Holes, bHasHoles, FirstColumn, FirstRow, Width, Height](int32 I, int32 J)
    {
        const int32 Column = FirstColumn + I;
        const int32 Row = FirstRow + J;
        return bHasHoles && Column < Width - 1 && Row < Height - 1 && Holes[Row * (Width - 1) + Column] != 0;
    };

    // One set of corners: the grid of the chunk's samples, then a lowered copy of each edge
    const FVector Origin = GetChunkOrigin(Heights, Size, ChunkX, ChunkY, Quads);
    const int32 Side = Quads + 1;
    const auto GridIndex = [Side](int32 I, int32 J)
    {
        return static_cast<uint32>(J * Side + I);
    };
    Data.Vertices.Reserve(Side * Side + 4 * Side);
    bool bChunkHasHole = false;
    for (int32 J = 0; J < Side; ++J)
    {
        for (int32 I = 0; I < Side; ++I)
        {
            const int32 Column = FMath::Min(FirstColumn + I, Width - 1);
            const int32 Row = FMath::Min(FirstRow + J, Height - 1);
            Data.Vertices.Add({
                .Position = GetSamplePosition(Heights, Size, HeightRange, Column, Row) - Origin,
                .Normal = GetSampleNormal(Heights, Size, HeightRange, Column, Row),
                .TextureCoordinate = {static_cast<float>(Column) / static_cast<float>(Width - 1), static_cast<float>(Row) / static_cast<float>(Height - 1)},
            });
            bChunkHasHole = bChunkHasHole || (I < Quads && J < Quads && IsHoleCell(I, J));
        }
    }

    // The steps between the samples each level keeps; a chunk with a hole keeps only its full level
    TArray<int32> Steps{1};
    while (!bChunkHasHole && Quads % (Steps.Last() * 2) == 0 && Quads / (Steps.Last() * 2) >= MinLodQuads)
    {
        Steps.Add(Steps.Last() * 2);
    }

    // How far each level's surface strays from the samples, everywhere and along the edges, where
    // two neighbors at any levels can differ by at most the sum of their strays
    const auto HeightAt = [&Data, &GridIndex](int32 I, int32 J)
    {
        return Data.Vertices[GridIndex(I, J)].Position.Z;
    };
    float EdgeError = 0.0f;
    for (const int32 Step : Steps)
    {
        float Error = 0.0f;
        for (int32 J = 0; J < Side; ++J)
        {
            for (int32 I = 0; I < Side; ++I)
            {
                const int32 CellI = FMath::Min(I / Step, Quads / Step - 1) * Step;
                const int32 CellJ = FMath::Min(J / Step, Quads / Step - 1) * Step;
                const FVector2 Fraction{static_cast<float>(I - CellI) / static_cast<float>(Step), static_cast<float>(J - CellJ) / static_cast<float>(Step)};
                const float Surface = Interpolate(HeightAt(CellI, CellJ), HeightAt(CellI + Step, CellJ), HeightAt(CellI, CellJ + Step), HeightAt(CellI + Step, CellJ + Step), Fraction);
                const float Stray = FMath::Abs(Surface - HeightAt(I, J));
                Error = FMath::Max(Error, Stray);
                if (I == 0 || J == 0 || I == Quads || J == Quads)
                {
                    EdgeError = FMath::Max(EdgeError, Stray);
                }
            }
        }
        Data.LodErrors.Add(Error);
    }
    const FVector2 Cell = GetCellSize(Heights, Size);
    const float SkirtDepth = 2.0f * EdgeError + SkirtMargin * FMath::Min(Cell.X, Cell.Y);

    // The skirt's corners: along the top edge, the bottom edge, the left edge and the right edge
    const auto EdgeColumn = [Quads](int32 Edge, int32 K)
    {
        return Edge == 2 ? 0 : (Edge == 3 ? Quads : K);
    };
    const auto EdgeRow = [Quads](int32 Edge, int32 K)
    {
        return Edge == 0 ? 0 : (Edge == 1 ? Quads : K);
    };
    const uint32 FirstSkirt = static_cast<uint32>(Data.Vertices.Num());
    for (int32 Edge = 0; Edge < 4; ++Edge)
    {
        for (int32 K = 0; K < Side; ++K)
        {
            FMeshVertex Lowered = Data.Vertices[GridIndex(EdgeColumn(Edge, K), EdgeRow(Edge, K))];
            Lowered.Position.Z -= SkirtDepth;
            Data.Vertices.Add(Lowered);
        }
    }

    // Each level's triangles, then its skirt, facing up and outward
    for (int32 Level = 0; Level < Steps.Num(); ++Level)
    {
        const int32 Step = Steps[Level];
        const uint32 FirstIndex = static_cast<uint32>(Data.Indices.Num());
        for (int32 J = 0; J < Quads; J += Step)
        {
            for (int32 I = 0; I < Quads; I += Step)
            {
                if (Step == 1 && IsHoleCell(I, J))
                {
                    continue;
                }
                const uint32 TopLeft = GridIndex(I, J);
                const uint32 TopRight = GridIndex(I + Step, J);
                const uint32 BottomLeft = GridIndex(I, J + Step);
                const uint32 BottomRight = GridIndex(I + Step, J + Step);
                // Seen from above, a front face turns clockwise in X and Y, since the engine's axes are left-handed
                Data.Indices.Append({TopLeft, BottomLeft, TopRight, BottomRight, TopRight, BottomLeft});
            }
        }
        for (int32 Edge = 0; Edge < 4; ++Edge)
        {
            for (int32 K = 0; K < Quads; K += Step)
            {
                if (Step == 1 && IsHoleCell(FMath::Min(EdgeColumn(Edge, K), Quads - 1), FMath::Min(EdgeRow(Edge, K), Quads - 1)))
                {
                    continue;
                }
                const uint32 A = GridIndex(EdgeColumn(Edge, K), EdgeRow(Edge, K));
                const uint32 B = GridIndex(EdgeColumn(Edge, K + Step), EdgeRow(Edge, K + Step));
                const uint32 LowA = FirstSkirt + static_cast<uint32>(Edge * Side + K);
                const uint32 LowB = FirstSkirt + static_cast<uint32>(Edge * Side + K + Step);
                const bool bFlip = Edge == 1 || Edge == 2;
                Data.Indices.Append(bFlip ? TArray<uint32>{A, B, LowA, B, LowB, LowA} : TArray<uint32>{A, LowA, B, B, LowA, LowB});
            }
        }
        Data.Sections.Add({.FirstIndex = FirstIndex, .IndexCount = static_cast<uint32>(Data.Indices.Num()) - FirstIndex, .Material = 0, .Lod = Level});
    }
    Data.Materials.Add({});
    FMeshes::Finish(Data);
    return Data;
}

float FTerrainChunks::SampleHeight(const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, FVector2 Point)
{
    if (Heights.Width < 2 || Heights.Height < 2)
    {
        return HeightRange.X;
    }
    const FVector2 Grid = ToGrid(Heights, Size, Point);
    const int32 Column = FMath::Min(static_cast<int32>(Grid.X), Heights.Width - 2);
    const int32 Row = FMath::Min(static_cast<int32>(Grid.Y), Heights.Height - 2);
    return Interpolate(GetSampleHeight(Heights, HeightRange, Column, Row), GetSampleHeight(Heights, HeightRange, Column + 1, Row), GetSampleHeight(Heights, HeightRange, Column, Row + 1),
        GetSampleHeight(Heights, HeightRange, Column + 1, Row + 1), Grid - FVector2{static_cast<float>(Column), static_cast<float>(Row)});
}

FVector FTerrainChunks::SampleNormal(const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, FVector2 Point)
{
    if (Heights.Width < 2 || Heights.Height < 2)
    {
        return FVector::Up();
    }
    const FVector2 Grid = ToGrid(Heights, Size, Point);
    const int32 Column = FMath::Min(static_cast<int32>(Grid.X), Heights.Width - 2);
    const int32 Row = FMath::Min(static_cast<int32>(Grid.Y), Heights.Height - 2);
    return Interpolate(GetSampleNormal(Heights, Size, HeightRange, Column, Row), GetSampleNormal(Heights, Size, HeightRange, Column + 1, Row), GetSampleNormal(Heights, Size, HeightRange, Column, Row + 1),
        GetSampleNormal(Heights, Size, HeightRange, Column + 1, Row + 1), Grid - FVector2{static_cast<float>(Column), static_cast<float>(Row)})
        .GetSafeNormal();
}

bool FTerrainChunks::IsHole(const FGrayImage& Heights, TArrayView<const uint8> Holes, FVector2 Size, FVector2 Point)
{
    const int32 Cells = (Heights.Width - 1) * (Heights.Height - 1);
    if (Heights.Width < 2 || Heights.Height < 2 || Holes.Num() != Cells)
    {
        return false;
    }
    const FVector2 Cell = GetCellSize(Heights, Size);
    const FVector2 Grid{(Size.Y * 0.5f - Point.Y) / Cell.X, (Point.X + Size.X * 0.5f) / Cell.Y};
    if (Grid.X < 0.0f || Grid.Y < 0.0f || Grid.X > static_cast<float>(Heights.Width - 1) || Grid.Y > static_cast<float>(Heights.Height - 1))
    {
        return false;
    }
    const int32 Column = FMath::Min(static_cast<int32>(Grid.X), Heights.Width - 2);
    const int32 Row = FMath::Min(static_cast<int32>(Grid.Y), Heights.Height - 2);
    return Holes[Row * (Heights.Width - 1) + Column] != 0;
}

TArray<uint8> FTerrainChunks::MakeHoles(const FGrayImage& Heights, FVector2 Size, TArrayView<const FAreaCapsule> Areas)
{
    TArray<uint8> Holes;
    if (Areas.IsEmpty() || Heights.Width < 2 || Heights.Height < 2)
    {
        return Holes;
    }
    const FVector2 Cell = GetCellSize(Heights, Size);
    Holes.SetNum((Heights.Width - 1) * (Heights.Height - 1));
    bool bAny = false;
    for (int32 Row = 0; Row < Heights.Height - 1; ++Row)
    {
        for (int32 Column = 0; Column < Heights.Width - 1; ++Column)
        {
            const FVector2 Center{-Size.X * 0.5f + (static_cast<float>(Row) + 0.5f) * Cell.Y, Size.Y * 0.5f - (static_cast<float>(Column) + 0.5f) * Cell.X};
            for (const FAreaCapsule& Area : Areas)
            {
                if (FAreas::SignedDistance(Area, Center) < 0.0f)
                {
                    Holes[Row * (Heights.Width - 1) + Column] = 1;
                    bAny = true;
                    break;
                }
            }
        }
    }
    if (!bAny)
    {
        Holes.Clear();
    }
    return Holes;
}

FVector FTerrainChunks::GetSamplePosition(const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, int32 Column, int32 Row)
{
    const FVector2 Cell = GetCellSize(Heights, Size);
    return {-Size.X * 0.5f + static_cast<float>(Row) * Cell.Y, Size.Y * 0.5f - static_cast<float>(Column) * Cell.X, GetSampleHeight(Heights, HeightRange, Column, Row)};
}

float FTerrainChunks::GetSampleHeight(const FGrayImage& Heights, FVector2 HeightRange, int32 Column, int32 Row)
{
    const int32 X = FMath::Clamp(Column, 0, Heights.Width - 1);
    const int32 Y = FMath::Clamp(Row, 0, Heights.Height - 1);
    return HeightRange.X + (HeightRange.Y - HeightRange.X) * static_cast<float>(Heights.Pixels[Y * Heights.Width + X]) / 65535.0f;
}

FVector FTerrainChunks::GetSampleNormal(const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, int32 Column, int32 Row)
{
    // Central differences, one-sided at the image's edges; X grows with the row, Y shrinks with the column
    const FVector2 Cell = GetCellSize(Heights, Size);
    const int32 Left = FMath::Max(Column - 1, 0);
    const int32 Right = FMath::Min(Column + 1, Heights.Width - 1);
    const int32 Top = FMath::Max(Row - 1, 0);
    const int32 Bottom = FMath::Min(Row + 1, Heights.Height - 1);
    const float SlopeX = (GetSampleHeight(Heights, HeightRange, Column, Bottom) - GetSampleHeight(Heights, HeightRange, Column, Top)) / (static_cast<float>(Bottom - Top) * Cell.Y);
    const float SlopeY = -(GetSampleHeight(Heights, HeightRange, Right, Row) - GetSampleHeight(Heights, HeightRange, Left, Row)) / (static_cast<float>(Right - Left) * Cell.X);
    return FVector{-SlopeX, -SlopeY, 1.0f}.GetSafeNormal();
}

FVector2 FTerrainChunks::ToGrid(const FGrayImage& Heights, FVector2 Size, FVector2 Point)
{
    const FVector2 Cell = GetCellSize(Heights, Size);
    return {FMath::Clamp((Size.Y * 0.5f - Point.Y) / Cell.X, 0.0f, static_cast<float>(Heights.Width - 1)), FMath::Clamp((Point.X + Size.X * 0.5f) / Cell.Y, 0.0f, static_cast<float>(Heights.Height - 1))};
}

float FTerrainChunks::Interpolate(float TopLeft, float TopRight, float BottomLeft, float BottomRight, FVector2 Fraction)
{
    if (Fraction.X + Fraction.Y <= 1.0f)
    {
        return TopLeft + (TopRight - TopLeft) * Fraction.X + (BottomLeft - TopLeft) * Fraction.Y;
    }
    return BottomRight + (BottomLeft - BottomRight) * (1.0f - Fraction.X) + (TopRight - BottomRight) * (1.0f - Fraction.Y);
}

FVector FTerrainChunks::Interpolate(const FVector& TopLeft, const FVector& TopRight, const FVector& BottomLeft, const FVector& BottomRight, FVector2 Fraction)
{
    if (Fraction.X + Fraction.Y <= 1.0f)
    {
        return TopLeft + (TopRight - TopLeft) * Fraction.X + (BottomLeft - TopLeft) * Fraction.Y;
    }
    return BottomRight + (BottomLeft - BottomRight) * (1.0f - Fraction.X) + (TopRight - BottomRight) * (1.0f - Fraction.Y);
}

FVector2 FTerrainChunks::GetCellSize(const FGrayImage& Heights, FVector2 Size)
{
    return {Size.Y / static_cast<float>(FMath::Max(Heights.Width - 1, 1)), Size.X / static_cast<float>(FMath::Max(Heights.Height - 1, 1))};
}
