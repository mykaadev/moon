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

int32 FTerrainChunks::GetChunkQuads(int32 Wanted)
{
    return static_cast<int32>(FMath::FloorToPowerOfTwo(static_cast<float>(FMath::Clamp(Wanted, 4, 256))));
}

FVector FTerrainChunks::GetChunkOrigin(
    const FGrayImage& Heights, FVector2 Size, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
{
    const int32 Quads = FMath::Max(ChunkQuads, 1);
    FVector Origin = GetSamplePosition(Heights, Size, {0.0f, 0.0f}, FMath::Min(ChunkX * Quads, Heights.Width - 1),
        FMath::Min(ChunkY * Quads, Heights.Height - 1));
    Origin.Z = 0.0f;
    return Origin;
}

FMeshData FTerrainChunks::Build(
    const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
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
    if ((Width - 1) % Quads != 0 || (Height - 1) % Quads != 0)
    {
        Data.Warnings.Add(FString::Format("The height image's {} by {} cells do not divide into chunks of {}, so the "
                                          "last chunks repeat its last row and column.",
            Width - 1, Height - 1, Quads));
    }

    // One set of corners: the grid of the chunk's samples, then a lowered copy of each edge
    const bool bChunkHasHole = AddGrid(Data, Heights, Size, HeightRange, ChunkX, ChunkY, Quads);

    // The steps between the samples each level keeps; a chunk with a hole keeps only its full level
    TArray<int32> Steps{1};
    while (!bChunkHasHole && Quads % (Steps.Last() * 2) == 0 && Quads / (Steps.Last() * 2) >= MinLodQuads)
    {
        Steps.Add(Steps.Last() * 2);
    }
    const FVector2 Cell = GetCellSize(Heights, Size);
    const float SkirtDepth = 2.0f * AddLodErrors(Data, Quads, Steps) + SkirtMargin * FMath::Min(Cell.X, Cell.Y);
    const uint32 FirstSkirt = static_cast<uint32>(Data.Vertices.Num());
    AddSkirt(Data, Quads, SkirtDepth);
    for (int32 Level = 0; Level < Steps.Num(); ++Level)
    {
        AddLevel(Data, Heights, ChunkX * Quads, ChunkY * Quads, Quads, Steps[Level], Level, FirstSkirt);
    }
    Data.Materials.Add({});
    FMeshes::Finish(Data);
    return Data;
}

bool FTerrainChunks::AddGrid(FMeshData& Data, const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange,
    int32 ChunkX, int32 ChunkY, int32 Quads)
{
    const FVector Origin = GetChunkOrigin(Heights, Size, ChunkX, ChunkY, Quads);
    const int32 FirstColumn = ChunkX * Quads;
    const int32 FirstRow = ChunkY * Quads;
    const int32 Side = Quads + 1;
    Data.Vertices.Reserve(Side * Side + 4 * Side);
    bool bHasHole = false;
    for (int32 J = 0; J < Side; ++J)
    {
        for (int32 I = 0; I < Side; ++I)
        {
            const int32 Column = FMath::Min(FirstColumn + I, Heights.Width - 1);
            const int32 Row = FMath::Min(FirstRow + J, Heights.Height - 1);
            Data.Vertices.Add({
                .Position = GetSamplePosition(Heights, Size, HeightRange, Column, Row) - Origin,
                .Normal = GetSampleNormal(Heights, Size, HeightRange, Column, Row),
                .TextureCoordinate = {static_cast<float>(Column) / static_cast<float>(Heights.Width - 1),
                    static_cast<float>(Row) / static_cast<float>(Heights.Height - 1)},
            });
            bHasHole = bHasHole || (I < Quads && J < Quads && Heights.IsHole(FirstColumn + I, FirstRow + J));
        }
    }
    return bHasHole;
}

float FTerrainChunks::AddLodErrors(FMeshData& Data, int32 Quads, TArrayView<const int32> Steps)
{
    // How far each level's surface strays from the samples, everywhere and along the edges, where
    // two neighbors at any levels can differ by at most the sum of their strays
    const auto HeightAt = [&Data, Quads](int32 I, int32 J)
    {
        return Data.Vertices[GetGridIndex(I, J, Quads)].Position.Z;
    };
    float EdgeError = 0.0f;
    for (const int32 Step : Steps)
    {
        float Error = 0.0f;
        for (int32 J = 0; J <= Quads; ++J)
        {
            for (int32 I = 0; I <= Quads; ++I)
            {
                const int32 CellI = FMath::Min(I / Step, Quads / Step - 1) * Step;
                const int32 CellJ = FMath::Min(J / Step, Quads / Step - 1) * Step;
                const FVector2 Fraction{static_cast<float>(I - CellI) / static_cast<float>(Step),
                    static_cast<float>(J - CellJ) / static_cast<float>(Step)};
                const float Surface = Interpolate(HeightAt(CellI, CellJ), HeightAt(CellI + Step, CellJ),
                    HeightAt(CellI, CellJ + Step), HeightAt(CellI + Step, CellJ + Step), Fraction);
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
    return EdgeError;
}

void FTerrainChunks::AddSkirt(FMeshData& Data, int32 Quads, float Depth)
{
    // Along the top edge, the bottom edge, the left edge and the right edge
    for (int32 Edge = 0; Edge < 4; ++Edge)
    {
        for (int32 K = 0; K <= Quads; ++K)
        {
            FMeshVertex Lowered =
                Data.Vertices[GetGridIndex(GetEdgeColumn(Edge, K, Quads), GetEdgeRow(Edge, K, Quads), Quads)];
            Lowered.Position.Z -= Depth;
            Data.Vertices.Add(Lowered);
        }
    }
}

void FTerrainChunks::AddLevel(FMeshData& Data, const FGrayImage& Heights, int32 FirstColumn, int32 FirstRow,
    int32 Quads, int32 Step, int32 Level, uint32 FirstSkirt)
{
    // The level's triangles, then its skirt, facing up and outward; the full level leaves out the holes
    const uint32 FirstIndex = static_cast<uint32>(Data.Indices.Num());
    for (int32 J = 0; J < Quads; J += Step)
    {
        for (int32 I = 0; I < Quads; I += Step)
        {
            if (Step == 1 && Heights.IsHole(FirstColumn + I, FirstRow + J))
            {
                continue;
            }
            const uint32 TopLeft = GetGridIndex(I, J, Quads);
            const uint32 TopRight = GetGridIndex(I + Step, J, Quads);
            const uint32 BottomLeft = GetGridIndex(I, J + Step, Quads);
            const uint32 BottomRight = GetGridIndex(I + Step, J + Step, Quads);
            // Seen from above, a front face turns clockwise in X and Y, since the engine's axes are left-handed
            Data.Indices.Append({TopLeft, BottomLeft, TopRight, BottomRight, TopRight, BottomLeft});
        }
    }
    const int32 Side = Quads + 1;
    for (int32 Edge = 0; Edge < 4; ++Edge)
    {
        for (int32 K = 0; K < Quads; K += Step)
        {
            const int32 Column = GetEdgeColumn(Edge, K, Quads);
            const int32 Row = GetEdgeRow(Edge, K, Quads);
            if (Step == 1
                && Heights.IsHole(FirstColumn + FMath::Min(Column, Quads - 1), FirstRow + FMath::Min(Row, Quads - 1)))
            {
                continue;
            }
            const uint32 A = GetGridIndex(Column, Row, Quads);
            const uint32 B =
                GetGridIndex(GetEdgeColumn(Edge, K + Step, Quads), GetEdgeRow(Edge, K + Step, Quads), Quads);
            const uint32 LowA = FirstSkirt + static_cast<uint32>(Edge * Side + K);
            const uint32 LowB = FirstSkirt + static_cast<uint32>(Edge * Side + K + Step);
            const bool bFlip = Edge == 1 || Edge == 2;
            Data.Indices.Append(
                bFlip ? TArray<uint32>{A, B, LowA, B, LowB, LowA} : TArray<uint32>{A, LowA, B, B, LowA, LowB});
        }
    }
    Data.Sections.Add({.FirstIndex = FirstIndex,
        .IndexCount = static_cast<uint32>(Data.Indices.Num()) - FirstIndex,
        .Material = 0,
        .Lod = Level});
}

uint32 FTerrainChunks::GetGridIndex(int32 I, int32 J, int32 Quads)
{
    return static_cast<uint32>(J * (Quads + 1) + I);
}

int32 FTerrainChunks::GetEdgeColumn(int32 Edge, int32 K, int32 Quads)
{
    return Edge == 2 ? 0 : (Edge == 3 ? Quads : K);
}

int32 FTerrainChunks::GetEdgeRow(int32 Edge, int32 K, int32 Quads)
{
    return Edge == 0 ? 0 : (Edge == 1 ? Quads : K);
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
    return Interpolate(GetSampleHeight(Heights, HeightRange, Column, Row),
        GetSampleHeight(Heights, HeightRange, Column + 1, Row), GetSampleHeight(Heights, HeightRange, Column, Row + 1),
        GetSampleHeight(Heights, HeightRange, Column + 1, Row + 1),
        Grid - FVector2{static_cast<float>(Column), static_cast<float>(Row)});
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
    return Interpolate(GetSampleNormal(Heights, Size, HeightRange, Column, Row),
        GetSampleNormal(Heights, Size, HeightRange, Column + 1, Row),
        GetSampleNormal(Heights, Size, HeightRange, Column, Row + 1),
        GetSampleNormal(Heights, Size, HeightRange, Column + 1, Row + 1),
        Grid - FVector2{static_cast<float>(Column), static_cast<float>(Row)})
        .GetSafeNormal();
}

bool FTerrainChunks::IsOnTerrain(FVector2 Size, FVector2 Point)
{
    return FMath::Abs(Point.X) <= Size.X * 0.5f && FMath::Abs(Point.Y) <= Size.Y * 0.5f;
}

bool FTerrainChunks::IsHole(const FGrayImage& Heights, FVector2 Size, FVector2 Point)
{
    if (!Heights.HasHoles() || !IsOnTerrain(Size, Point))
    {
        return false;
    }
    const FVector2 Grid = ToGrid(Heights, Size, Point);
    return Heights.IsHole(FMath::Min(static_cast<int32>(Grid.X), Heights.Width - 2),
        FMath::Min(static_cast<int32>(Grid.Y), Heights.Height - 2));
}

TArray<uint8> FTerrainChunks::MakeHoles(const FGrayImage& Heights, FVector2 Size, TArrayView<const FAreaCapsule> Areas)
{
    TArray<uint8> Holes;
    if (Areas.IsEmpty() || Heights.Width < 2 || Heights.Height < 2)
    {
        return Holes;
    }
    Holes.SetNum((Heights.Width - 1) * (Heights.Height - 1));
    bool bAny = false;
    for (int32 Row = 0; Row < Heights.Height - 1; ++Row)
    {
        for (int32 Column = 0; Column < Heights.Width - 1; ++Column)
        {
            // Halfway between the cell's first and last corners
            const FVector Middle = (GetSamplePosition(Heights, Size, {}, Column, Row)
                                       + GetSamplePosition(Heights, Size, {}, Column + 1, Row + 1))
                * 0.5f;
            const FVector2 Center{Middle.X, Middle.Y};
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

TArray<uint8> FTerrainChunks::GetChunkHoles(const FGrayImage& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
{
    TArray<uint8> Holes;
    if (!Ground.HasHoles())
    {
        return Holes;
    }
    bool bAny = false;
    const int32 FirstColumn = ChunkX * ChunkQuads;
    const int32 FirstRow = ChunkY * ChunkQuads;
    for (int32 Row = FirstRow; Row < FMath::Min(FirstRow + ChunkQuads, Ground.Height - 1); ++Row)
    {
        for (int32 Column = FirstColumn; Column < FMath::Min(FirstColumn + ChunkQuads, Ground.Width - 1); ++Column)
        {
            const bool bHole = Ground.IsHole(Column, Row);
            Holes.Add(bHole ? 1 : 0);
            bAny = bAny || bHole;
        }
    }
    if (!bAny)
    {
        Holes.Clear();
    }
    return Holes;
}

FVector FTerrainChunks::GetSamplePosition(
    const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, int32 Column, int32 Row)
{
    const FVector2 Cell = GetCellSize(Heights, Size);
    return {-Size.X * 0.5f + static_cast<float>(Row) * Cell.Y, Size.Y * 0.5f - static_cast<float>(Column) * Cell.X,
        GetSampleHeight(Heights, HeightRange, Column, Row)};
}

float FTerrainChunks::GetSampleHeight(const FGrayImage& Heights, FVector2 HeightRange, int32 Column, int32 Row)
{
    const int32 X = FMath::Clamp(Column, 0, Heights.Width - 1);
    const int32 Y = FMath::Clamp(Row, 0, Heights.Height - 1);
    return Heights.GetHeight(X, Y, HeightRange);
}

FVector FTerrainChunks::GetSampleNormal(
    const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, int32 Column, int32 Row)
{
    // Central differences, one-sided at the image's edges; X grows with the row, Y shrinks with the column
    const FVector2 Cell = GetCellSize(Heights, Size);
    const int32 Left = FMath::Max(Column - 1, 0);
    const int32 Right = FMath::Min(Column + 1, Heights.Width - 1);
    const int32 Top = FMath::Max(Row - 1, 0);
    const int32 Bottom = FMath::Min(Row + 1, Heights.Height - 1);
    const float SlopeX =
        (GetSampleHeight(Heights, HeightRange, Column, Bottom) - GetSampleHeight(Heights, HeightRange, Column, Top))
        / (static_cast<float>(Bottom - Top) * Cell.Y);
    const float SlopeY =
        -(GetSampleHeight(Heights, HeightRange, Right, Row) - GetSampleHeight(Heights, HeightRange, Left, Row))
        / (static_cast<float>(Right - Left) * Cell.X);
    return FVector{-SlopeX, -SlopeY, 1.0f}.GetSafeNormal();
}

FVector2 FTerrainChunks::ToGrid(const FGrayImage& Heights, FVector2 Size, FVector2 Point)
{
    const FVector2 Cell = GetCellSize(Heights, Size);
    return {FMath::Clamp((Size.Y * 0.5f - Point.Y) / Cell.X, 0.0f, static_cast<float>(Heights.Width - 1)),
        FMath::Clamp((Point.X + Size.X * 0.5f) / Cell.Y, 0.0f, static_cast<float>(Heights.Height - 1))};
}

FVector2 FTerrainChunks::GetCellSize(const FGrayImage& Heights, FVector2 Size)
{
    return {Size.Y / static_cast<float>(FMath::Max(Heights.Width - 1, 1)),
        Size.X / static_cast<float>(FMath::Max(Heights.Height - 1, 1))};
}
