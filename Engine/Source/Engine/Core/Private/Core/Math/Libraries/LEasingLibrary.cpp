#include "Core/Math/Libraries/LEasingLibrary.h"

#include "Core/Math/Libraries/LMathLibrary.h"

float LEasingLibrary::BounceOut(float Alpha)
{
    static constexpr float Strength = 7.5625f;
    static constexpr float Width = 2.75f;
    if (Alpha < 1.0f / Width)
    {
        return Strength * Alpha * Alpha;
    }
    if (Alpha < 2.0f / Width)
    {
        Alpha -= 1.5f / Width;
        return Strength * Alpha * Alpha + 0.75f;
    }
    if (Alpha < 2.5f / Width)
    {
        Alpha -= 2.25f / Width;
        return Strength * Alpha * Alpha + 0.9375f;
    }
    Alpha -= 2.625f / Width;
    return Strength * Alpha * Alpha + 0.984375f;
}

float LEasingLibrary::Apply(EEase Ease, float Alpha)
{
    static constexpr float Back = 1.70158f;
    static constexpr float BackInOut = Back * 1.525f;
    static constexpr float ElasticPeriod = 2.0f * LMathLibrary::Pi / 3.0f;
    const float T = LMathLibrary::Clamp(Alpha, 0.0f, 1.0f);
    switch (Ease)
    {
    case EEase::Linear:     return T;
    case EEase::InQuad:     return T * T;
    case EEase::OutQuad:    return 1.0f - (1.0f - T) * (1.0f - T);
    case EEase::InOutQuad:  return T < 0.5f ? 2.0f * T * T : 1.0f - LMathLibrary::Pow(-2.0f * T + 2.0f, 2.0f) * 0.5f;
    case EEase::InCubic:    return T * T * T;
    case EEase::OutCubic:   return 1.0f - LMathLibrary::Pow(1.0f - T, 3.0f);
    case EEase::InOutCubic: return T < 0.5f ? 4.0f * T * T * T : 1.0f - LMathLibrary::Pow(-2.0f * T + 2.0f, 3.0f) * 0.5f;
    case EEase::InSine:     return 1.0f - LMathLibrary::Cos(T * LMathLibrary::Pi * 0.5f);
    case EEase::OutSine:    return LMathLibrary::Sin(T * LMathLibrary::Pi * 0.5f);
    case EEase::InOutSine:  return -(LMathLibrary::Cos(LMathLibrary::Pi * T) - 1.0f) * 0.5f;
    case EEase::InExpo:     return T <= 0.0f ? 0.0f : LMathLibrary::Pow(2.0f, 10.0f * T - 10.0f);
    case EEase::OutExpo:    return T >= 1.0f ? 1.0f : 1.0f - LMathLibrary::Pow(2.0f, -10.0f * T);
    case EEase::InOutExpo:
        if (T <= 0.0f || T >= 1.0f)
        {
            return T;
        }
        return T < 0.5f ? LMathLibrary::Pow(2.0f, 20.0f * T - 10.0f) * 0.5f : (2.0f - LMathLibrary::Pow(2.0f, -20.0f * T + 10.0f)) * 0.5f;
    case EEase::InBack:  return (Back + 1.0f) * T * T * T - Back * T * T;
    case EEase::OutBack: return 1.0f + (Back + 1.0f) * LMathLibrary::Pow(T - 1.0f, 3.0f) + Back * LMathLibrary::Pow(T - 1.0f, 2.0f);
    case EEase::InOutBack:
        return T < 0.5f ? (LMathLibrary::Pow(2.0f * T, 2.0f) * ((BackInOut + 1.0f) * 2.0f * T - BackInOut)) * 0.5f
                        : (LMathLibrary::Pow(2.0f * T - 2.0f, 2.0f) * ((BackInOut + 1.0f) * (T * 2.0f - 2.0f) + BackInOut) + 2.0f) * 0.5f;
    case EEase::InElastic:
        if (T <= 0.0f || T >= 1.0f)
        {
            return T;
        }
        return -LMathLibrary::Pow(2.0f, 10.0f * T - 10.0f) * LMathLibrary::Sin((T * 10.0f - 10.75f) * ElasticPeriod);
    case EEase::OutElastic:
        if (T <= 0.0f || T >= 1.0f)
        {
            return T;
        }
        return LMathLibrary::Pow(2.0f, -10.0f * T) * LMathLibrary::Sin((T * 10.0f - 0.75f) * ElasticPeriod) + 1.0f;
    case EEase::InBounce:  return 1.0f - BounceOut(1.0f - T);
    case EEase::OutBounce: return BounceOut(T);
    }
    return T;
}
