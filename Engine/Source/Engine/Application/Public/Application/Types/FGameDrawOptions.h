#pragma once

#include "Core/CoreMinimal.h"

// How a game's world is drawn into a picture, beyond what the game itself says
struct FGameDrawOptions final
{
    /** How far moving bodies have gone from the last fixed step toward the next, from 0 to 1 */
    float Alpha = 1.0f;

    /** The picture's size in pixels */
    FVector2 PictureSize;

    /** True to start from an empty camera, for a picture that other views also draw into */
    bool bEmptyCamera = false;

    /** A pixel, from the picture's top-left corner, whose light is read back once the GPU has drawn it */
    TOptional<FVector2> ProbePixel;

    /** The passes modules add after the tonemap; none when null */
    const class MPostProcessRegistry* PostProcesses = nullptr;
};
