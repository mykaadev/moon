#pragma once

#include "CoreMinimal.h"

// A grayscale image in memory with 16 bits a pixel, such as a height map: rows of pixels, top
// row first, from 0 for black to 65535 for white. A height map may also mark cells, the squares
// between four neighboring pixels, as holes with no ground
struct FGrayImage final
{
    /** The size, in pixels */
    int32 Width = 0;
    int32 Height = 0;

    /** Width * Height pixels, row after row */
    TArray<uint16> Pixels{};

    /** One byte per cell, (Width - 1) * (Height - 1), row after row, not 0 for a hole; empty when there is none */
    TArray<uint8> Holes{};
};
