#pragma once

#include "Core/CoreMinimal.h"

// The pixels of an icon
struct FUIIconPicture final
{
    /** Its size in pixels */
    int32 Width = 0;
    int32 Height = 0;

    /** Red, green, blue and alpha of each pixel, row by row */
    TArray<uint8> Pixels;

    /** True for a picture with colors, which it keeps; the others are drawn in the color of the text beside them */
    bool bColored = false;
};
