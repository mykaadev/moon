#include "Poses/Library/FPoseRates.h"

// How fast the limbs of quick moves gain speed, in lengths of the body per second squared
static constexpr float LimbAcceleration = 17.0f;

float FPoseRates::GetPixels(TArrayView<const FPoseEye> Eyes, const FVector& Place, float Size)
{
    float Pixels = Eyes.IsEmpty() ? ScreenLines : 0.0f;
    for (const FPoseEye& Eye : Eyes)
    {
        // From the closest that a part of it can be
        const float Distance = Eye.bPerspective ? FMath::Max((Eye.Place - Place).Length() - Size, 1.0f) : 1.0f;
        Pixels = FMath::Max(Pixels, Size * Eye.PixelsPerCentimeter / Distance);
    }
    return Pixels;
}

int32 FPoseRates::GetStepsBetween(float Pixels, float StepSeconds)
{
    // A straight line between two points of a path that bends by an acceleration A is off by at most A * Time * Time / 8
    const float Seconds = FMath::Sqrt(8.0f * MostPixelsOff / FMath::Max(Pixels * LimbAcceleration, 1.0e-3f));
    return FMath::Clamp(static_cast<int32>(FMath::Min(Seconds / FMath::Max(StepSeconds, 1.0e-4f), 100.0f)), 1, MostSteps);
}
