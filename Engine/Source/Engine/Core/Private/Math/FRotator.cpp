#include "Math/FRotator.h"

#include "Math/FQuat.h"

#include <cmath>

FQuat FRotator::ToQuat() const
{
    // Roll about X, then pitch about Y, then yaw about Z, as half angles
    const float HalfPitch = FMath::DegreesToRadians(Pitch) * 0.5f;
    const float HalfYaw = FMath::DegreesToRadians(Yaw) * 0.5f;
    const float HalfRoll = FMath::DegreesToRadians(Roll) * 0.5f;
    const float SinPitch = FMath::Sin(HalfPitch);
    const float CosPitch = FMath::Cos(HalfPitch);
    const float SinYaw = FMath::Sin(HalfYaw);
    const float CosYaw = FMath::Cos(HalfYaw);
    const float SinRoll = FMath::Sin(HalfRoll);
    const float CosRoll = FMath::Cos(HalfRoll);
    return FQuat(
        CosRoll * SinPitch * SinYaw - SinRoll * CosPitch * CosYaw,
        -CosRoll * SinPitch * CosYaw - SinRoll * CosPitch * SinYaw,
        CosRoll * CosPitch * SinYaw - SinRoll * SinPitch * CosYaw,
        CosRoll * CosPitch * CosYaw + SinRoll * SinPitch * SinYaw);
}

FVector FRotator::GetForward() const
{
    return ToQuat().RotateVector(FVector::Forward());
}

FRotator FRotator::GetNormalized() const
{
    return FRotator(NormalizeAxis(Pitch), NormalizeAxis(Yaw), NormalizeAxis(Roll));
}

bool FRotator::Equals(const FRotator& Other, float Tolerance) const
{
    return FMath::Abs(NormalizeAxis(Pitch - Other.Pitch)) <= Tolerance
        && FMath::Abs(NormalizeAxis(Yaw - Other.Yaw)) <= Tolerance
        && FMath::Abs(NormalizeAxis(Roll - Other.Roll)) <= Tolerance;
}

float FRotator::NormalizeAxis(float Degrees)
{
    float Angle = std::fmod(Degrees, 360.0f);
    if (Angle > 180.0f)
    {
        Angle -= 360.0f;
    }
    else if (Angle <= -180.0f)
    {
        Angle += 360.0f;
    }
    return Angle;
}
