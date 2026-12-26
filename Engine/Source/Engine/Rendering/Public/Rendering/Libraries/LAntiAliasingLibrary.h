#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FMatrix44.h"

// Smooth edges over time: where in its pixels each frame draws the scene, and how much of it the picture takes
class LAntiAliasingLibrary final
{
public: // Functions
    LAntiAliasingLibrary() = delete;

    /** How far frame Frame is drawn aside, in pixels: up to half a pixel each way, even over ShiftCount frames */
    [[nodiscard]] static FVector2 GetShift(uint32 Frame);

    /** ViewProjection with its picture, Size pixels large, moved Pixels to the right and down */
    [[nodiscard]] static FMatrix44 Shift(const FMatrix44& ViewProjection, FVector2 Pixels, FVector2 Size);

    /** The share of a frame in the picture when Kept frames came before it: an average at first */
    [[nodiscard]] static float GetShare(uint32 Kept);

public: // Variables
    /** After how many frames the places in a pixel come round again */
    static constexpr uint32 ShiftCount = 8;

    /** The least share of a new frame */
    static constexpr float LeastShare = 0.05f;

private: // Functions
    /** Index with its digits in Base turned around behind the point, from 0 to 1: spread evenly however many */
    [[nodiscard]] static float TurnDigits(uint32 Index, uint32 Base);
};
