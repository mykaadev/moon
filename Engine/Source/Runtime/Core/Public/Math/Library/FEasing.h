#pragma once

#include "CoreTypes.h"
#include "Math/Library/FMath.h"

// The shape of a change from start to end: how a tween or an animation moves through time.
// In starts slow, Out ends slow, InOut does both; Back overshoots, Elastic springs, Bounce
// bounces at the end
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

// The easing functions: each takes the time's progress from 0 to 1 and gives the change's
// progress, 0 at the start and 1 at the end, beyond them for Back and Elastic
//
//     const float Size = FMath::Lerp(From, To, FEasing::Apply(EEase::OutBack, Alpha));
class FEasing final
{
public: // Functions
    FEasing() = delete;

    /** The progress of Ease at Alpha, the time's progress from 0 to 1 */
    [[nodiscard]] static float Apply(EEase Ease, float Alpha);

private:
    /** The bounce at the end of a change, which the other bounce shapes are made from */
    [[nodiscard]] static float BounceOut(float Alpha);
};
