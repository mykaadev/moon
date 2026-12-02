#pragma once

#include "CoreMinimal.h"

// An image in memory: rows of RGBA pixels, 8 bits a channel, top row first. Decoding makes one
// on any thread; the renderer turns one into a texture on the main thread
struct FImage final
{
    /** The size, in pixels */
    int32 Width = 0;
    int32 Height = 0;

    /** Width * Height * 4 bytes: red, green, blue and alpha of each pixel */
    TArray<uint8> Pixels;
};
