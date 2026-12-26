#include "Core/Math/Types/FRotator.h"

#include "Core/Math/Types/FQuat.h"

#include <cmath>

FQuat FRotator::ToQuat() const
{
    // Roll about X, then pitch about Y, then yaw about Z, as half angles
    const float HalfPitch = LMathLibrary::DegreesToRadians(Pitch) * 0.5f;
    const float HalfYaw = LMathLibrary::DegreesToRadians(Yaw) * 0.5f;
    const float HalfRoll = LMathLibrary::DegreesToRadians(Roll) * 0.5f;
    const float SinPitch = LMathLibrary::Sin(HalfPitch);
    const float CosPitch = LMathLibrary::Cos(HalfPitch);
    const float SinYaw = LMathLibrary::Sin(HalfYaw);
    const float CosYaw = LMathLibrary::Cos(HalfYaw);
    const float SinRoll = LMathLibrary::Sin(HalfRoll);
    const float CosRoll = LMathLibrary::Cos(HalfRoll);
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
    return LMathLibrary::Abs(NormalizeAxis(Pitch - Other.Pitch)) <= Tolerance
        && LMathLibrary::Abs(NormalizeAxis(Yaw - Other.Yaw)) <= Tolerance
        && LMathLibrary::Abs(NormalizeAxis(Roll - Other.Roll)) <= Tolerance;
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
