#pragma once

#include "Core/Math/Libraries/LMathLibrary.h"
#include "Core/Types/CoreTypes.h"

// The shape of a change over time, such as In, Out and Bounce
enum class EEase : uint8
{
    Linear,
    InQuad,
    OutQuad,
    InOutQuad,
    InCubic,
    OutCubic,
    InOutCubic,
    InSine,
    OutSine,
    InOutSine,
    InExpo,
    OutExpo,
    InOutExpo,
    InBack,
    OutBack,
    InOutBack,
    InElastic,
    OutElastic,
    InBounce,
    OutBounce,
};

// Easing functions that map progress 0 to 1 to change progress; Back and Elastic go beyond
class LEasingLibrary final
{
public: // Functions
    LEasingLibrary() = delete;

    /** The progress of Ease at Alpha, the time's progress from 0 to 1 */
    [[nodiscard]] static float Apply(EEase Ease, float Alpha);

private:
    /** The bounce at the end of a change, which the other bounce shapes are made from */
    [[nodiscard]] static float BounceOut(float Alpha);
};
