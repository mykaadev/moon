#pragma once

#include "CoreMinimal.h"
#include "Images/ImagesTypes.h"

// An image in memory: rows of RGBA pixels, 8 bits a channel, top row first, or the GPU's blocks
// of 4x4 pixels. It may hold smaller sizes of itself after the full size, each half as large as
// the one before, down to 1x1. Any thread can make one, such as a loading worker
struct FImage final
{
    /** The width of the full image, in pixels */
    int32 Width = 0;

    /** The height of the full image, in pixels */
    int32 Height = 0;

    /** How many sizes Pixels holds: 1 for the full size only */
    int32 MipCount = 1;

    /** True when the colors are display-encoded (sRGB), as photos and painted colors are; false for data and for colors
     *  read as stored */
    bool bSrgb = false;

    /** True when its pixels stay sharp squares where it draws larger than it is, as pixel art does */
    bool bSharpPixels = false;

    /** How Pixels stores them; work on pixels, such as making smaller sizes, takes only Rgba8 */
    EImageFormat Format = EImageFormat::Rgba8;

    /** The pixels, or blocks of pixels, as Format stores them, for each size in turn, largest first */
    TArray<uint8> Pixels;
};
