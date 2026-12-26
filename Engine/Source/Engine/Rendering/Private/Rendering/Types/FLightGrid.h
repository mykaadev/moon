#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FMatrix44.h"

// The lights that reach one cell of a light grid: a run of the grid's Lights, as shaders read it
struct FLightGridCell final
{
    /** Where its run starts, and how many lights it has */
    uint32 First = 0;
    uint32 Count = 0;
};
static_assert(sizeof(FLightGridCell) == 8, "The shaders read 8 bytes per cell");

// A 3D grid over what a view sees, whose cells name the lights that reach them.
// Rows and columns divide the picture. Slices divide the depth from the nearest light to the farthest
struct FLightGrid final
{
    /** How many cells there are across and down the picture, and into its depth */
    static constexpr int32 Columns = 16;
    static constexpr int32 Rows = 9;
    static constexpr int32 Slices = 24;
    static constexpr int32 CellCount = Columns * Rows * Slices;

    /** The most lights one cell names; it keeps those nearest the eye */
    static constexpr int32 MaxCellLights = 256;

    /** World to clip space, relative to the eye */
    FMatrix44 ViewProjection;

    /** Which way the eye looks; depth counts along it */
    FVector Forward = FVector(1.0f, 0.0f, 0.0f);

    /** The slice of a depth is SliceOffset plus SliceScale times the depth, or times its log2 with perspective */
    float SliceScale = 0.0f;
    float SliceOffset = 0.0f;
    bool bPerspective = true;

    /** Nothing before this slice is lit: 0, or below any depth when lights reach nearer than the first slice starts */
    float LowestSlice = 0.0f;

    /** The cells, by column, then row, then slice; empty for a view without lights */
    TArray<FLightGridCell> Cells;

    /** The lights of every cell, one run after another, each an index into the view's lights in rising order */
    TArray<uint32> Lights;

    /** The most lights that one cell names, and how many cells left some out */
    int32 MostInCell = 0;
    int32 FullCells = 0;
};
