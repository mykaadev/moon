#pragma once

#include "Core/CoreMinimal.h"

// The picture of a splash: its pixels, and the part of it that never moves
struct FSplashPictureData final
{
    /** Width of the design, in points */
    static constexpr int32 DesignWidth = 600;

    /** Height of the design, in points */
    static constexpr int32 DesignHeight = 250;

    /** Pixels for each point: 1 on a screen at 100 % */
    float Scale = 1.0f;

    /** Width, in pixels */
    int32 Width = 0;

    /** Height, in pixels */
    int32 Height = 0;

    /** The sky, the hills and the border, drawn once, as 0x00RRGGBB from the top row down */
    TArray<uint32> Still;
};
