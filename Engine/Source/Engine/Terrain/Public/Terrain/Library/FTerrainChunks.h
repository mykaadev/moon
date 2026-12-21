#pragma once

#include "CoreMinimal.h"
#include "Meshes/Data/FMeshData.h"
#include "Terrain/Data/FTerrainGround.h"
#include "Terrain/TerrainTypes.h"

// Cuts a terrain into square chunks, the pieces of its partition, and builds the mesh of each
class FTerrainChunks final
{
public: // Functions
    FTerrainChunks() = delete;

    /** How many chunks of ChunkQuads squares cover Samples samples along one side */
    [[nodiscard]] static int32 GetChunkCount(int32 Samples, int32 ChunkQuads);

    /** The squares a chunk has along a side for Wanted: the power of two from 4 to 256 at or below it */
    [[nodiscard]] static int32 GetChunkQuads(int32 Wanted);

    /** How many levels of detail a chunk of ChunkQuads squares has */
    [[nodiscard]] static int32 GetLevelCount(int32 ChunkQuads);

    /** The samples that the chunk (ChunkX, ChunkY) is made from, with those around it that its normals need */
    [[nodiscard]] static FTerrainRect GetChunkRect(
        const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

    /** Where the mesh of chunk (ChunkX, ChunkY) starts in the terrain's space */
    [[nodiscard]] static FVector GetChunkOrigin(
        const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

    /** The mesh of one chunk to draw, without its FirstLevel finest levels; a chunk with a hole keeps every one */
    [[nodiscard]] static FMeshData Build(
        const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads, int32 FirstLevel = 0);

    /** The mesh of one chunk to collide with: the full surface alone */
    [[nodiscard]] static FMeshData BuildCollision(
        const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

    /** One byte per square of chunk (ChunkX, ChunkY) of Ground, 1 for a hole; empty without one */
    [[nodiscard]] static TArray<uint8> GetChunkHoles(
        const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

private: // Types
    /** The chunk being built */
    struct FChunk final
    {
        /** The ground it is part of */
        const FTerrainGround* Ground = nullptr;

        /** Its first sample, and its squares along a side */
        int32 FirstColumn = 0;
        int32 FirstRow = 0;
        int32 Quads = 0;

        /** Where it starts in the terrain's space */
        FVector Origin;

        /** The place of each of its samples from Origin, row after row */
        TArray<FVector> Points;

        /** True when the sculpt moves some of them sideways */
        bool bSideways = false;

        /** How many samples apart the vertices are, and how many squares they make along a side */
        int32 Stride = 1;
        int32 Side = 0;

        /** The place of the sample in column I and row J of the chunk */
        [[nodiscard]] const FVector& At(int32 I, int32 J) const { return Points[J * (Quads + 1) + I]; }
    };

private: // Functions
    /** The chunk (ChunkX, ChunkY) with its points, its vertices Stride samples apart */
    [[nodiscard]] static FChunk MakeChunk(
        const FTerrainGround& Ground, int32 ChunkX, int32 ChunkY, int32 Quads, int32 Stride);

    /** Adds the vertices of Chunk to Data, row by row */
    static void AddGrid(FMeshData& Data, const FChunk& Chunk);

    /** Adds how far each level strays from the samples to Data's LodErrors, and returns the most along the border */
    [[nodiscard]] static float AddLodErrors(FMeshData& Data, const FChunk& Chunk, TArrayView<const int32> Steps);

    /** Adds a copy of each edge's vertices, Depth centimeters lower */
    static void AddSkirt(FMeshData& Data, const FChunk& Chunk, float Depth);

    /** Adds triangles over Step squares of the vertices as section Level of Data, and their skirt when it has one */
    static void AddLevel(FMeshData& Data, const FChunk& Chunk, int32 Step, int32 Level, TOptional<uint32> FirstSkirt);

    /** The index of the vertex in column I and row J of a grid of Side squares a side */
    [[nodiscard]] static uint32 GetGridIndex(int32 I, int32 J, int32 Side);

    /** The grid column of the K-th vertex along Edge: 0 top, 1 bottom, 2 left, 3 right */
    [[nodiscard]] static int32 GetEdgeColumn(int32 Edge, int32 K, int32 Side);

    /** The grid row of the K-th vertex along Edge: 0 top, 1 bottom, 2 left, 3 right */
    [[nodiscard]] static int32 GetEdgeRow(int32 Edge, int32 K, int32 Side);
};
