#include "Terrain/Libraries/LTerrainChunksLibrary.h"

#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Terrain/Libraries/LTerrainSculptsLibrary.h"
#include "Terrain/Libraries/LTerrainSurfaceLibrary.h"
#include "Terrain/Objects/MTerrainVolumeMesher.h"

int32 LTerrainChunksLibrary::GetChunkCount(int32 Samples, int32 ChunkQuads)
{
    const int32 Quads = LMathLibrary::Max(ChunkQuads, 1);
    return Samples < 2 ? 0 : (Samples - 2) / Quads + 1;
}

int32 LTerrainChunksLibrary::GetChunkQuads(int32 Wanted)
{
    return static_cast<int32>(LMathLibrary::FloorToPowerOfTwo(static_cast<float>(LMathLibrary::Clamp(Wanted, 4, 256))));
}

FTerrainRect LTerrainChunksLibrary::GetChunkRect(const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
{
    FTerrainRect Rect;
    Rect.Column = LMathLibrary::Max(ChunkX * ChunkQuads - 1, 0);
    Rect.Row = LMathLibrary::Max(ChunkY * ChunkQuads - 1, 0);
    Rect.Columns = LMathLibrary::Min((ChunkX + 1) * ChunkQuads + 2, Ground.Columns) - Rect.Column;
    Rect.Rows = LMathLibrary::Min((ChunkY + 1) * ChunkQuads + 2, Ground.Rows) - Rect.Row;
    return Rect;
}

FVector LTerrainChunksLibrary::GetChunkOrigin(const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
{
    FVector Origin = LTerrainSurfaceLibrary::GetBasePoint(Ground, ChunkX * ChunkQuads, ChunkY * ChunkQuads);
    Origin.Z = 0.0f;
    return Origin;
}

FMeshData LTerrainChunksLibrary::Build(const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
{
    FMeshData Data = MakeSurface(Ground, ChunkX, ChunkY, LMathLibrary::Max(ChunkQuads, 1));

    // One grid for the whole terrain, counted from its middle
    Data.GridOffset = -GetChunkOrigin(Ground, ChunkX, ChunkY, LMathLibrary::Max(ChunkQuads, 1)) - Data.BoundsMin;
    return Data;
}

FMeshData LTerrainChunksLibrary::BuildCollision(const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
{
    return MakeSurface(Ground, ChunkX, ChunkY, LMathLibrary::Max(ChunkQuads, 1));
}

FMeshData LTerrainChunksLibrary::MakeSurface(const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 Quads)
{
    FMeshData Data;
    if (!LTerrainSurfaceLibrary::IsValid(Ground))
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
            LMeshesLibrary::Finish(Data);
            return Data;
        }
    }
    Data.Vertices.Reserve(Side * Side);
    for (int32 Index = 0; Index < Side * Side; ++Index)
    {
        const int32 Column = LMathLibrary::Min(FirstColumn + Index % Side, Ground.Columns - 1);
        const int32 Row = LMathLibrary::Min(FirstRow + Index / Side, Ground.Rows - 1);
        FMeshVertex Vertex;
        Vertex.Position =
            LTerrainSurfaceLibrary::GetPoint(Ground, FirstColumn + Index % Side, FirstRow + Index / Side) - Origin;
        Vertex.Normal = LTerrainSurfaceLibrary::GetNormal(Ground, Column, Row);
        Vertex.TextureCoordinate = FVector2(static_cast<float>(Column) / static_cast<float>(Ground.Columns - 1),
            static_cast<float>(Row) / static_cast<float>(Ground.Rows - 1));
        Data.Vertices.Add(Vertex);
    }
    Data.Indices.Reserve(Quads * Quads * 6);
    for (int32 J = 0; J < Quads; ++J)
    {
        for (int32 I = 0; I < Quads; ++I)
        {
            if (LTerrainSurfaceLibrary::IsHole(Ground, FirstColumn + I, FirstRow + J))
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
    LMeshesLibrary::Finish(Data);
    return Data;
}

TArray<uint8> LTerrainChunksLibrary::GetChunkHoles(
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
    for (int32 Row = FirstRow; Row < LMathLibrary::Min(FirstRow + ChunkQuads, Ground.Rows - 1); ++Row)
    {
        for (int32 Column = FirstColumn; Column < LMathLibrary::Min(FirstColumn + ChunkQuads, Ground.Columns - 1); ++Column)
        {
            const bool bHole = LTerrainSurfaceLibrary::IsHole(Ground, Column, Row);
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
