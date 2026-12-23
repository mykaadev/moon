#include "Terrain/Library/FTerrainChunks.h"

#include "Meshes/Library/FMeshes.h"
#include "Terrain/Library/FTerrainSculpts.h"
#include "Terrain/Library/FTerrainSurface.h"
#include "Terrain/MTerrainVolumeMesher.h"

int32 FTerrainChunks::GetChunkCount(int32 Samples, int32 ChunkQuads)
{
    const int32 Quads = FMath::Max(ChunkQuads, 1);
    return Samples < 2 ? 0 : (Samples - 2) / Quads + 1;
}

int32 FTerrainChunks::GetChunkQuads(int32 Wanted)
{
    return static_cast<int32>(FMath::FloorToPowerOfTwo(static_cast<float>(FMath::Clamp(Wanted, 4, 256))));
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

FMeshData FTerrainChunks::Build(const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
{
    FMeshData Data = MakeSurface(Ground, ChunkX, ChunkY, FMath::Max(ChunkQuads, 1));

    // One grid for the whole terrain, counted from its middle
    Data.GridOffset = -GetChunkOrigin(Ground, ChunkX, ChunkY, FMath::Max(ChunkQuads, 1)) - Data.BoundsMin;
    return Data;
}

FMeshData FTerrainChunks::BuildCollision(const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
{
    // The physics takes a triangle's front the other way around than the renderer does
    FMeshData Data = MakeSurface(Ground, ChunkX, ChunkY, FMath::Max(ChunkQuads, 1));
    for (int32 Corner = 0; Corner < Data.Indices.Num(); Corner += 3)
    {
        Swap(Data.Indices[Corner + 1], Data.Indices[Corner + 2]);
    }
    return Data;
}

FMeshData FTerrainChunks::MakeSurface(const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 Quads)
{
    FMeshData Data;
    if (!FTerrainSurface::IsValid(Ground))
    {
        return Data;
    }
    const int32 FirstColumn = ChunkX * Quads;
    const int32 FirstRow = ChunkY * Quads;
    const int32 Side = Quads + 1;
    const FVector Origin = GetChunkOrigin(Ground, ChunkX, ChunkY, Quads);
    if (Ground.Volumes.IsValid())
    {
        if (MTerrainVolumeMesher Mesher(Ground, ChunkX, ChunkY, Quads); Mesher.HasVolumes())
        {
            Mesher.Build(Data, Origin);
            FMeshes::Finish(Data);
            return Data;
        }
    }
    Data.Vertices.Reserve(Side * Side);
    for (int32 Index = 0; Index < Side * Side; ++Index)
    {
        const int32 Column = FMath::Min(FirstColumn + Index % Side, Ground.Columns - 1);
        const int32 Row = FMath::Min(FirstRow + Index / Side, Ground.Rows - 1);
        FMeshVertex Vertex;
        Vertex.Position =
            FTerrainSurface::GetPoint(Ground, FirstColumn + Index % Side, FirstRow + Index / Side) - Origin;
        Vertex.Normal = FTerrainSurface::GetNormal(Ground, Column, Row);
        Vertex.TextureCoordinate = FVector2(static_cast<float>(Column) / static_cast<float>(Ground.Columns - 1),
            static_cast<float>(Row) / static_cast<float>(Ground.Rows - 1));
        Data.Vertices.Add(Vertex);
    }
    Data.Indices.Reserve(Quads * Quads * 6);
    for (int32 J = 0; J < Quads; ++J)
    {
        for (int32 I = 0; I < Quads; ++I)
        {
            if (FTerrainSurface::IsHole(Ground, FirstColumn + I, FirstRow + J))
            {
                continue;
            }
            const uint32 TopLeft = static_cast<uint32>(J * Side + I);
            const uint32 TopRight = TopLeft + 1;
            const uint32 BottomLeft = TopLeft + static_cast<uint32>(Side);
            const uint32 BottomRight = BottomLeft + 1;
            // Seen from above, a front face turns clockwise in X and Y
            Data.Indices.Append({TopLeft, BottomLeft, TopRight, BottomRight, TopRight, BottomLeft});
        }
    }
    FMeshSection Section;
    Section.IndexCount = static_cast<uint32>(Data.Indices.Num());
    Data.Sections.Add(Section);
    Data.Materials.Add({});
    FMeshes::Finish(Data);
    return Data;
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
