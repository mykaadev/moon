#pragma once

#include "Assets/Images/Types/ImagesTypes.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// An image in memory: RGBA pixels or GPU blocks, with optional smaller sizes
struct FImage final
{
    /** The width of the full image, in pixels */
    int32 Width = 0;

    /** The height of the full image, in pixels */
    int32 Height = 0;

    /** How many sizes Pixels holds: 1 for the full size only */
    int32 MipCount = 1;

    /** True when the colors are display-encoded (sRGB); false for data and colors read as stored */
    bool bSrgb = false;

    /** True when its pixels stay sharp squares where it draws larger than it is, as pixel art does */
    bool bSharpPixels = false;

    /** The texture that holds the bumps of what it shows, for the lights of a 2D scene; none for a flat picture */
    FAssetId NormalMap;

    /** How Pixels stores them; work on pixels, such as making smaller sizes, takes only Rgba8 */
    EImageFormat Format = EImageFormat::Rgba8;

    /** The pixels, or blocks of pixels, as Format stores them, for each size in turn, largest first */
    TArray<uint8> Pixels;
};
