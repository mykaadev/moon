#pragma once

#include "Animation/Poses/Types/FPoseEye.h"
#include "Core/CoreMinimal.h"

// How often a character needs a new pose. The poses between two are blended, and from far away nobody can tell
class LPoseRatesLibrary final
{
public: // Functions
    LPoseRatesLibrary() = delete;

    /** How large something of Size centimeters at Place is in the one of Eyes that shows it largest, in pixels. Without eyes, as large as it can be */
    [[nodiscard]] static float GetPixels(TArrayView<const FPoseEye> Eyes, const FVector& Place, float Size);

    /** How many steps of StepSeconds may lie between two poses of a character that is Pixels large, so that no limb is off by more than MostPixelsOff */
    [[nodiscard]] static int32 GetStepsBetween(float Pixels, float StepSeconds);

    /** The most steps between two poses */
    static constexpr int32 MostSteps = 4;

    /** How far a limb may be off, in pixels, on a screen of ScreenLines lines */
    static constexpr float MostPixelsOff = 0.25f;
    static constexpr float ScreenLines = 2160.0f;
};
