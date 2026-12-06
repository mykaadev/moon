#pragma once

#include "CoreMinimal.h"

// How an image's pixels are stored
enum class EImageFormat : uint8
{
    Rgba8, // Red, green, blue and alpha, 8 bits each, 4 bytes a pixel
    Bc7,   // Blocks of 4x4 pixels, 16 bytes a block, that the GPU reads as they are: a quarter of Rgba8, with a small loss of quality
};
