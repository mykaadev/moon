#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FGrayImage.h"
#include "Meshes/Data/FMeshData.h"
#include "Terrain/TerrainTypes.h"

// Builds terrain meshes chunk by chunk from a height image
class FTerrainChunks final
{
public: // Functions
    FTerrainChunks() = delete;

    /** How many chunks of ChunkQuads cells cover Samples samples along one side */
    [[nodiscard]] static int32 GetChunkCount(int32 Samples, int32 ChunkQuads);

    /** The cells a chunk has along a side for Wanted: the power of two from 4 to 256 at or below it */
    [[nodiscard]] static int32 GetChunkQuads(int32 Wanted);

    /** Where the mesh of chunk (ChunkX, ChunkY) starts in the terrain's space */
    [[nodiscard]] static FVector GetChunkOrigin(
        const FGrayImage& Heights, FVector2 Size, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

    /** Builds the mesh of one chunk in centimeters, with LOD levels and skirts */
    [[nodiscard]] static FMeshData Build(
        const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

    /** The full mesh's height above Point in centimeters */
    [[nodiscard]] static float SampleHeight(
        const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, FVector2 Point);

    /** One byte per cell, 1 when the cell center lies inside an area; empty when none does */
    [[nodiscard]] static TArray<uint8> MakeHoles(
        const FGrayImage& Heights, FVector2 Size, TArrayView<const FAreaCapsule> Areas);

    /** One byte per cell of chunk (ChunkX, ChunkY) of Ground, 1 for a hole */
    [[nodiscard]] static TArray<uint8> GetChunkHoles(
        const FGrayImage& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

private:
    /** Adds the vertices of chunk (ChunkX, ChunkY) to Data, row by row */
    static bool AddGrid(FMeshData& Data, const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, int32 ChunkX,
        int32 ChunkY, int32 Quads);

    /** Adds each level's stray from its grid heights to Data's LodErrors */
    [[nodiscard]] static float AddLodErrors(FMeshData& Data, int32 Quads, TArrayView<const int32> Steps);

    /** Adds a copy of each edge's grid vertices, Depth centimeters lower */
    static void AddSkirt(FMeshData& Data, int32 Quads, float Depth);

    /** Adds the triangles of level Level, and of its skirt, as one section of Data */
    static void AddLevel(FMeshData& Data, const FGrayImage& Heights, int32 FirstColumn, int32 FirstRow, int32 Quads,
        int32 Step, int32 Level, uint32 FirstSkirt);

    /** The index of the grid vertex in column I and row J of a chunk of Quads cells a side */
    [[nodiscard]] static uint32 GetGridIndex(int32 I, int32 J, int32 Quads);

    /** The grid column of the K-th vertex along Edge: 0 top, 1 bottom, 2 left, 3 right */
    [[nodiscard]] static int32 GetEdgeColumn(int32 Edge, int32 K, int32 Quads);

    /** The grid row of the K-th vertex along Edge: 0 top, 1 bottom, 2 left, 3 right */
    [[nodiscard]] static int32 GetEdgeRow(int32 Edge, int32 K, int32 Quads);

    /** The place of the sample at Column and Row, in the terrain's space */
    [[nodiscard]] static FVector GetSamplePosition(
        const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, int32 Column, int32 Row);

    /** The height of the sample at Column and Row, each clamped to the image, in centimeters */
    [[nodiscard]] static float GetSampleHeight(
        const FGrayImage& Heights, FVector2 HeightRange, int32 Column, int32 Row);

    /** The direction the surface faces at the sample at Column and Row, from its neighbors' heights */
    [[nodiscard]] static FVector GetSampleNormal(
        const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, int32 Column, int32 Row);

    /** Point as a column and a row of the image, with fractions, clamped to the image */
    [[nodiscard]] static FVector2 ToGrid(const FGrayImage& Heights, FVector2 Size, FVector2 Point);

    /** The value at Fraction across a cell from its four corners */
    template <typename ValueType>
    [[nodiscard]] static ValueType Interpolate(const ValueType& TopLeft, const ValueType& TopRight,
        const ValueType& BottomLeft, const ValueType& BottomRight, FVector2 Fraction)
    {
        if (Fraction.X + Fraction.Y <= 1.0f)
        {
            return TopLeft + (TopRight - TopLeft) * Fraction.X + (BottomLeft - TopLeft) * Fraction.Y;
        }
        return BottomRight + (BottomLeft - BottomRight) * (1.0f - Fraction.X)
            + (TopRight - BottomRight) * (1.0f - Fraction.Y);
    }

    /** How far apart neighboring columns (X) and neighboring rows (Y) of samples lie, in centimeters */
    [[nodiscard]] static FVector2 GetCellSize(const FGrayImage& Heights, FVector2 Size);
};
