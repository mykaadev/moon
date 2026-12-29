#include "Animation/Poses/Libraries/LPoseRatesLibrary.h"

// How fast the limbs of quick moves gain speed, in lengths of the body per second squared
static constexpr float LimbAcceleration = 17.0f;

int32 LPoseRatesLibrary::GetStepsBetween(float Pixels, float StepSeconds)
{
    // A straight line between two points of a path that bends by an acceleration A is off by at most A * Time * Time / 8
    const float Seconds = LMathLibrary::Sqrt(8.0f * MostPixelsOff / LMathLibrary::Max(Pixels * LimbAcceleration, 1.0e-3f));
    return LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Min(Seconds / LMathLibrary::Max(StepSeconds, 1.0e-4f), 100.0f)), 1, MostSteps);
}
