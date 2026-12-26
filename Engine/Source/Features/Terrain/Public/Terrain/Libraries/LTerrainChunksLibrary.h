#pragma once

#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"
#include "Terrain/Types/FTerrainGround.h"
#include "Terrain/Types/TerrainTypes.h"

// Cuts a terrain into square chunks, the pieces of its partition, and builds the mesh of each
class LTerrainChunksLibrary final
{
public: // Functions
    LTerrainChunksLibrary() = delete;

    /** How many chunks of ChunkQuads squares cover Samples samples along one side */
    [[nodiscard]] static int32 GetChunkCount(int32 Samples, int32 ChunkQuads);

    /** The squares a chunk has along a side for Wanted: the power of two from 4 to 256 at or below it */
    [[nodiscard]] static int32 GetChunkQuads(int32 Wanted);

    /** The samples that the chunk (ChunkX, ChunkY) is made from, with those around it that its normals need */
    [[nodiscard]] static FTerrainRect GetChunkRect(
        const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

    /** Where the mesh of chunk (ChunkX, ChunkY) starts in the terrain's space */
    [[nodiscard]] static FVector GetChunkOrigin(
        const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

    /** The mesh of one chunk to draw. Its border is the same as that of the chunks beside it, so no gap shows */
    [[nodiscard]] static FMeshData Build(
        const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

    /** The mesh of one chunk to collide with */
    [[nodiscard]] static FMeshData BuildCollision(
        const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

    /** One byte per square of chunk (ChunkX, ChunkY) of Ground, 1 for a hole; empty without one */
    [[nodiscard]] static TArray<uint8> GetChunkHoles(
        const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

private: // Functions
    /** The surface of the chunk (ChunkX, ChunkY) of Quads squares a side, without its holes */
    [[nodiscard]] static FMeshData MakeSurface(const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 Quads);
};
