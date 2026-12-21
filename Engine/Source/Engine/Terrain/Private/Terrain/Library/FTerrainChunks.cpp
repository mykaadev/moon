#include "Terrain/Library/FTerrainChunks.h"

#include "Meshes/Library/FMeshes.h"
#include "Terrain/Library/FTerrainSculpts.h"
#include "Terrain/Library/FTerrainSurface.h"

// The fewest squares a side that a coarser level of detail keeps
static constexpr int32 MinLodQuads = 4;

// How far a skirt reaches below the deepest hidden gap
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

int32 FTerrainChunks::GetLevelCount(int32 ChunkQuads)
{
    int32 Levels = 1;
    for (int32 Quads = ChunkQuads; Quads % 2 == 0 && Quads / 2 >= MinLodQuads; Quads /= 2)
    {
        ++Levels;
    }
    return Levels;
}

FTerrainRect FTerrainChunks::GetChunkRect(const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
{
    FTerrainRect Rect;
    Rect.Column = FMath::Max(ChunkX * ChunkQuads - 1, 0);
    Rect.Row = FMath::Max(ChunkY * ChunkQuads - 1, 0);
    Rect.Columns = FMath::Min((ChunkX + 1) * ChunkQuads + 2, Ground.Columns) - Rect.Column;
    Rect.Rows = FMath::Min((ChunkY + 1) * ChunkQuads + 2, Ground.Rows) - Rect.Row;
    return Rect;
}

FVector FTerrainChunks::GetChunkOrigin(const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
{
    FVector Origin = FTerrainSurface::GetBasePoint(Ground, ChunkX * ChunkQuads, ChunkY * ChunkQuads);
    Origin.Z = 0.0f;
    return Origin;
}

FMeshData FTerrainChunks::Build(
    const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads, int32 FirstLevel)
{
    FMeshData Data;
    if (!FTerrainSurface::IsValid(Ground))
    {
        return Data;
    }
    const int32 Quads = FMath::Max(ChunkQuads, 1);

    // A chunk with a hole keeps only its full level
    const bool bHole = !GetChunkHoles(Ground, ChunkX, ChunkY, Quads).IsEmpty();
    const int32 Levels = bHole ? 1 : GetLevelCount(Quads);
    const int32 First = FMath::Clamp(FirstLevel, 0, Levels - 1);
    const FChunk Chunk = MakeChunk(Ground, ChunkX, ChunkY, Quads, 1 << First);
    TArray<int32> Steps;
    for (int32 Level = First; Level < Levels; ++Level)
    {
        Steps.Add(1 << Level);
    }

    // One set of corners: the grid of the chunk's samples, then a lowered copy of each edge
    AddGrid(Data, Chunk);
    const FVector2 Cell = FTerrainSurface::GetCellSize(Ground);
    const float SkirtDepth = 2.0f * AddLodErrors(Data, Chunk, Steps) + SkirtMargin * FMath::Min(Cell.X, Cell.Y);
    const uint32 FirstSkirt = static_cast<uint32>(Data.Vertices.Num());
    AddSkirt(Data, Chunk, SkirtDepth);
    for (int32 Level = 0; Level < Steps.Num(); ++Level)
    {
        AddLevel(Data, Chunk, Steps[Level] / Chunk.Stride, Level, FirstSkirt);
    }
    Data.Materials.Add({});
    FMeshes::Finish(Data);

    // One grid for the whole terrain, counted from its middle
    Data.GridOffset = -Chunk.Origin - Data.BoundsMin;
    return Data;
}

FMeshData FTerrainChunks::BuildCollision(const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
{
    FMeshData Data;
    if (!FTerrainSurface::IsValid(Ground))
    {
        return Data;
    }
    const FChunk Chunk = MakeChunk(Ground, ChunkX, ChunkY, FMath::Max(ChunkQuads, 1), 1);
    AddGrid(Data, Chunk);
    AddLevel(Data, Chunk, 1, 0, {});

    // The physics takes a triangle's front the other way around than the renderer does
    for (int32 Corner = 0; Corner < Data.Indices.Num(); Corner += 3)
    {
        Swap(Data.Indices[Corner + 1], Data.Indices[Corner + 2]);
    }
    Data.LodErrors.Add(0.0f);
    Data.Materials.Add({});
    FMeshes::Finish(Data);
    return Data;
}

FTerrainChunks::FChunk FTerrainChunks::MakeChunk(
    const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 Quads, int32 Stride)
{
    FChunk Chunk;
    Chunk.Ground = &Ground;
    Chunk.FirstColumn = ChunkX * Quads;
    Chunk.FirstRow = ChunkY * Quads;
    Chunk.Quads = Quads;
    Chunk.Stride = Stride;
    Chunk.Side = Quads / Stride;
    Chunk.Origin = GetChunkOrigin(Ground, ChunkX, ChunkY, Quads);
    Chunk.bSideways = Ground.Sculpt.IsValid()
        && FTerrainSculpts::GetReach(*Ground.Sculpt, GetChunkRect(Ground, ChunkX, ChunkY, Quads)) > 0.0f;
    Chunk.Points.Reserve((Quads + 1) * (Quads + 1));
    for (int32 J = 0; J <= Quads; ++J)
    {
        for (int32 I = 0; I <= Quads; ++I)
        {
            Chunk.Points.Add(
                FTerrainSurface::GetPoint(Ground, Chunk.FirstColumn + I, Chunk.FirstRow + J) - Chunk.Origin);
        }
    }
    return Chunk;
}

void FTerrainChunks::AddGrid(FMeshData& Data, const FChunk& Chunk)
{
    const FTerrainGround& Ground = *Chunk.Ground;
    Data.Vertices.Reserve((Chunk.Side + 1) * (Chunk.Side + 5));
    for (int32 J = 0; J <= Chunk.Quads; J += Chunk.Stride)
    {
        for (int32 I = 0; I <= Chunk.Quads; I += Chunk.Stride)
        {
            const int32 Column = FMath::Min(Chunk.FirstColumn + I, Ground.Columns - 1);
            const int32 Row = FMath::Min(Chunk.FirstRow + J, Ground.Rows - 1);
            FMeshVertex Vertex;
            Vertex.Position = Chunk.At(I, J);
            Vertex.Normal = FTerrainSurface::GetNormal(Ground, Column, Row);
            Vertex.TextureCoordinate = FVector2(static_cast<float>(Column) / static_cast<float>(Ground.Columns - 1),
                static_cast<float>(Row) / static_cast<float>(Ground.Rows - 1));
            Data.Vertices.Add(Vertex);
        }
    }
}

float FTerrainChunks::AddLodErrors(FMeshData& Data, const FChunk& Chunk, TArrayView<const int32> Steps)
{
    // How far each level's surface strays from the samples
    const int32 Quads = Chunk.Quads;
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
                const FVector2 Fraction = FVector2(static_cast<float>(I - CellI) / static_cast<float>(Step),
                    static_cast<float>(J - CellJ) / static_cast<float>(Step));
                const FVector Surface =
                    FTerrainSurface::Interpolate(Chunk.At(CellI, CellJ), Chunk.At(CellI + Step, CellJ),
                        Chunk.At(CellI, CellJ + Step), Chunk.At(CellI + Step, CellJ + Step), Fraction);
                const FVector Away = Surface - Chunk.At(I, J);
                const float Stray = Chunk.bSideways ? Away.Length() : FMath::Abs(Away.Z);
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

void FTerrainChunks::AddSkirt(FMeshData& Data, const FChunk& Chunk, float Depth)
{
    // Along the top edge, the bottom edge, the left edge and the right edge
    const int32 Side = Chunk.Side;
    for (int32 Edge = 0; Edge < 4; ++Edge)
    {
        for (int32 K = 0; K <= Side; ++K)
        {
            const uint32 Above = GetGridIndex(GetEdgeColumn(Edge, K, Side), GetEdgeRow(Edge, K, Side), Side);
            FMeshVertex Lowered = Data.Vertices[static_cast<int32>(Above)];

            // Ground that leans hides a skirt behind it, not below it
            Lowered.Position -= (Chunk.bSideways ? Lowered.Normal : FVector::Up()) * Depth;
            Data.Vertices.Add(Lowered);
        }
    }
}

void FTerrainChunks::AddLevel(
    FMeshData& Data, const FChunk& Chunk, int32 Step, int32 Level, TOptional<uint32> FirstSkirt)
{
    // The level's triangles, then its skirt, facing up and outward
    const FTerrainGround& Ground = *Chunk.Ground;
    const int32 Side = Chunk.Side;
    const bool bFull = Step * Chunk.Stride == 1;
    const uint32 FirstIndex = static_cast<uint32>(Data.Indices.Num());
    for (int32 J = 0; J < Side; J += Step)
    {
        for (int32 I = 0; I < Side; I += Step)
        {
            if (bFull && FTerrainSurface::IsHole(Ground, Chunk.FirstColumn + I, Chunk.FirstRow + J))
            {
                continue;
            }
            const uint32 TopLeft = GetGridIndex(I, J, Side);
            const uint32 TopRight = GetGridIndex(I + Step, J, Side);
            const uint32 BottomLeft = GetGridIndex(I, J + Step, Side);
            const uint32 BottomRight = GetGridIndex(I + Step, J + Step, Side);
            // Seen from above, a front face turns clockwise in X and Y
            Data.Indices.Append({TopLeft, BottomLeft, TopRight, BottomRight, TopRight, BottomLeft});
        }
    }

    // At the border of the terrain there is no other chunk to close a gap to
    const TStaticArray<bool, 4> Borders = {Chunk.FirstRow == 0, Chunk.FirstRow + Chunk.Quads >= Ground.Rows - 1,
        Chunk.FirstColumn == 0, Chunk.FirstColumn + Chunk.Quads >= Ground.Columns - 1};
    for (int32 Edge = 0; Edge < 4 && FirstSkirt.IsSet(); ++Edge)
    {
        if (Borders[Edge])
        {
            continue;
        }
        for (int32 K = 0; K < Side; K += Step)
        {
            const int32 Column = GetEdgeColumn(Edge, K, Side);
            const int32 Row = GetEdgeRow(Edge, K, Side);
            const int32 SquareColumn = Chunk.FirstColumn + FMath::Min(Column, Side - 1);
            const int32 SquareRow = Chunk.FirstRow + FMath::Min(Row, Side - 1);
            if (bFull && FTerrainSurface::IsHole(Ground, SquareColumn, SquareRow))
            {
                continue;
            }
            const uint32 A = GetGridIndex(Column, Row, Side);
            const uint32 B = GetGridIndex(GetEdgeColumn(Edge, K + Step, Side), GetEdgeRow(Edge, K + Step, Side), Side);
            const uint32 LowA = FirstSkirt.GetValue() + static_cast<uint32>(Edge * (Side + 1) + K);
            const uint32 LowB = LowA + static_cast<uint32>(Step);
            const bool bFlip = Edge == 0 || Edge == 3;
            Data.Indices.Append(
                bFlip ? TArray<uint32>{A, B, LowA, B, LowB, LowA} : TArray<uint32>{A, LowA, B, B, LowA, LowB});
        }
    }
    FMeshSection Section;
    Section.FirstIndex = FirstIndex;
    Section.IndexCount = static_cast<uint32>(Data.Indices.Num()) - FirstIndex;
    Section.Lod = Level;
    Data.Sections.Add(Section);
}

uint32 FTerrainChunks::GetGridIndex(int32 I, int32 J, int32 Side)
{
    return static_cast<uint32>(J * (Side + 1) + I);
}

int32 FTerrainChunks::GetEdgeColumn(int32 Edge, int32 K, int32 Side)
{
    return Edge == 2 ? 0 : (Edge == 3 ? Side : K);
}

int32 FTerrainChunks::GetEdgeRow(int32 Edge, int32 K, int32 Side)
{
    return Edge == 0 ? 0 : (Edge == 1 ? Side : K);
}

TArray<uint8> FTerrainChunks::GetChunkHoles(
    const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
{
    TArray<uint8> Holes;
    if (!Ground.Holes.IsValid())
    {
        return Holes;
    }
    bool bAny = false;
    const int32 FirstColumn = ChunkX * ChunkQuads;
    const int32 FirstRow = ChunkY * ChunkQuads;
    for (int32 Row = FirstRow; Row < FMath::Min(FirstRow + ChunkQuads, Ground.Rows - 1); ++Row)
    {
        for (int32 Column = FirstColumn; Column < FMath::Min(FirstColumn + ChunkQuads, Ground.Columns - 1); ++Column)
        {
            const bool bHole = FTerrainSurface::IsHole(Ground, Column, Row);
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
