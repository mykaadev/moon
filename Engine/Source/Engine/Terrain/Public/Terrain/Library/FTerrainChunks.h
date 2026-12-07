#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FGrayImage.h"
#include "Meshes/Data/FMeshData.h"
#include "Terrain/TerrainTypes.h"

// Builds a terrain's meshes from its height image, one square chunk of cells at a time, and
// answers questions about the same surface: its height and normal under a point, and whether
// the point lies over a hole. The terrain is Size across, centered on its entity: the image's
// top row lies along the back edge (-X), its left column along the right edge (+Y), and black
// and white stand for the heights HeightRange.X and HeightRange.Y. The image's hole cells have
// no ground
//
//     const int32 Chunks = FTerrainChunks::GetChunkCount(Heights.Width, 64);
//     const FMeshData Chunk = FTerrainChunks::Build(Heights, Size, HeightRange, 2, 3, 64);
//     const float Ground = FTerrainChunks::SampleHeight(Heights, Size, HeightRange, {120.0f, -40.0f});
class FTerrainChunks final
{
public: // Functions
    FTerrainChunks() = delete;

    /** How many chunks of ChunkQuads cells cover Samples samples along one side; the last one may reach past the image */
    [[nodiscard]] static int32 GetChunkCount(int32 Samples, int32 ChunkQuads);

    /** The cells a chunk has along a side for Wanted: the power of two from 4 to 256 at or below it */
    [[nodiscard]] static int32 GetChunkQuads(int32 Wanted);

    /** Where the mesh of chunk (ChunkX, ChunkY) starts in the terrain's space: its first sample's place, at height 0 */
    [[nodiscard]] static FVector GetChunkOrigin(
        const FGrayImage& Heights, FVector2 Size, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

    /**
     * The mesh of the chunk ChunkX columns and ChunkY rows of chunks from the image's top left, in centimeters from its origin.
     * Its levels of detail have ChunkQuads, half, a quarter... down to 4 cells a side, share one set of corners, and each hangs
     * a skirt from its edges deep enough to hide the gap to a neighbor at any level. LodErrors holds each level's error. A chunk
     * with a hole keeps only its full level. A chunk that reaches past the image repeats its last row and column, and warns
     */
    [[nodiscard]] static FMeshData Build(
        const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

    /** The height of the full mesh's surface above Point, on the terrain's X and Y axes, in centimeters; a point off the terrain takes its nearest edge */
    [[nodiscard]] static float SampleHeight(
        const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, FVector2 Point);

    /** The direction the full mesh's surface faces above Point, blended across its triangle as drawn */
    [[nodiscard]] static FVector SampleNormal(
        const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, FVector2 Point);

    /** True when Point, on the terrain's X and Y axes, lies on the terrain Size across, its edges included */
    [[nodiscard]] static bool IsOnTerrain(FVector2 Size, FVector2 Point);

    /** True when Point lies over one of the image's hole cells; false off the terrain */
    [[nodiscard]] static bool IsHole(const FGrayImage& Heights, FVector2 Size, FVector2 Point);

    /** One byte per cell, 1 for each cell whose center lies inside one of Areas, given in the terrain's space; empty when none does */
    [[nodiscard]] static TArray<uint8> MakeHoles(
        const FGrayImage& Heights, FVector2 Size, TArrayView<const FAreaCapsule> Areas);

    /** One byte per cell of chunk (ChunkX, ChunkY) of Ground, 1 for a hole, row after row; empty when the chunk has none */
    [[nodiscard]] static TArray<uint8> GetChunkHoles(
        const FGrayImage& Ground, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

private:
    /** Adds the vertices of chunk (ChunkX, ChunkY)'s samples to Data, row after row; true when the chunk has a hole cell */
    static bool AddGrid(FMeshData& Data, const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, int32 ChunkX,
        int32 ChunkY, int32 Quads);

    /** Adds to Data's LodErrors how far each level of Steps strays from its grid's heights; returns the most any strays along an edge */
    [[nodiscard]] static float AddLodErrors(FMeshData& Data, int32 Quads, TArrayView<const int32> Steps);

    /** Adds a copy of each edge's grid vertices, Depth centimeters lower: the top, bottom, left and right edges */
    static void AddSkirt(FMeshData& Data, int32 Quads, float Depth);

    /** Adds the triangles of level Level, which keeps every Step-th sample, and of its skirt, as one section of Data */
    static void AddLevel(FMeshData& Data, const FGrayImage& Heights, int32 FirstColumn, int32 FirstRow, int32 Quads,
        int32 Step, int32 Level, uint32 FirstSkirt);

    /** The index of the grid vertex in column I and row J of a chunk of Quads cells a side */
    [[nodiscard]] static uint32 GetGridIndex(int32 I, int32 J, int32 Quads);

    /** The grid column of the K-th vertex along Edge: 0 top, 1 bottom, 2 left, 3 right */
    [[nodiscard]] static int32 GetEdgeColumn(int32 Edge, int32 K, int32 Quads);

    /** The grid row of the K-th vertex along Edge: 0 top, 1 bottom, 2 left, 3 right */
    [[nodiscard]] static int32 GetEdgeRow(int32 Edge, int32 K, int32 Quads);

    /** The place of the sample at Column and Row, in the terrain's space; the one mapping from the image to space */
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

    /** The value at Fraction across a cell, from the values at its top left, top right, bottom left and bottom right corners, on the cell's two triangles, split from top right to bottom left */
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
