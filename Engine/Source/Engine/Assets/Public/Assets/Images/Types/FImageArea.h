#pragma once

#include "Core/CoreMinimal.h"

// A rectangle of an image's pixels
struct FImageArea final
{
    /** Constructor */
    FImageArea() = default;

    /** Constructor */
    FImageArea(int32 InX, int32 InY, int32 InWidth, int32 InHeight)
        : X(InX)
        , Y(InY)
        , Width(InWidth)
        , Height(InHeight)
    {
    }

    /** The pixel at its top left */
    int32 X = 0;
    int32 Y = 0;

    /** How many pixels it is wide and high */
    int32 Width = 0;
    int32 Height = 0;

    /** How many pixels it holds */
    [[nodiscard]] int64 GetPixelCount() const { return static_cast<int64>(Width) * Height; }

    /** True when both are the same rectangle */
    [[nodiscard]] bool operator==(const FImageArea& Other) const = default;
};
