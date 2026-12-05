#pragma once

#include "CoreMinimal.h"

// An image in memory: rows of RGBA pixels, 8 bits a channel, top row first. It may hold smaller
// sizes of itself after the full size, each half as large as the one before, down to 1x1. Any
// thread can make one, such as a loading worker
struct FImage final
{
    /** The width of the full image, in pixels */
    int32 Width = 0;

    /** The height of the full image, in pixels */
    int32 Height = 0;

    /** How many sizes Pixels holds: 1 for the full size only */
    int32 MipCount = 1;

    /** True when the colors are display-encoded (sRGB), as photos and painted colors are; false for data and for colors read as stored */
    bool bSrgb = false;

    /** Red, green, blue and alpha of each pixel, 4 bytes, for each size in turn, largest first */
    TArray<uint8> Pixels{};
};
