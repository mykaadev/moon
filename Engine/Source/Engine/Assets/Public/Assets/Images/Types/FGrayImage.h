#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Misc/Libraries/LHashLibrary.h"

// A 16-bit grayscale image, such as a height map; may mark cells as holes with no ground
struct FGrayImage final
{
    /** An empty image */
    FGrayImage() = default;

    /** An image of InWidth by InHeight with InPixels, row after row, and no holes */
    FGrayImage(int32 InWidth, int32 InHeight, TArray<uint16> InPixels)
        : Width(InWidth)
        , Height(InHeight)
        , Pixels(MoveTemp(InPixels))
    {
    }

    /** The size, in pixels */
    int32 Width = 0;
    int32 Height = 0;

    /** Width * Height pixels, row after row */
    TArray<uint16> Pixels;

    /** One byte per cell, not 0 for a hole; empty when there is none */
    TArray<uint8> Holes;

    /** The height of the pixel at Column and Row, from Range.X for black to Range.Y for white */
    [[nodiscard]] float GetHeight(int32 Column, int32 Row, FVector2 Range) const
    {
        return Range.X + (Range.Y - Range.X) * static_cast<float>(Pixels[Row * Width + Column]) / 65535.0f;
    }

    /** A hash of the pixels continuing Seed: equal pixels give equal hashes */
    [[nodiscard]] uint64 GetPixelHash(uint64 Seed) const
    {
        const int32 ByteCount = Pixels.Num() * static_cast<int32>(sizeof(uint16));
        return LHashLibrary::Bytes(Seed, TArrayView<const uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()), ByteCount));
    }

    /** True when the image marks its holes, one byte for each cell */
    [[nodiscard]] bool HasHoles() const
    {
        return Width >= 2 && Height >= 2 && Holes.Num() == (Width - 1) * (Height - 1);
    }

    /** True when the cell at Column and Row is a hole */
    [[nodiscard]] bool IsHole(int32 Column, int32 Row) const
    {
        return HasHoles() && Column >= 0 && Row >= 0 && Column < Width - 1 && Row < Height - 1
            && Holes[Row * (Width - 1) + Column] != 0;
    }
};
