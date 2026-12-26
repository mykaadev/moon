#include "Rendering/Libraries/LAntiAliasingLibrary.h"

FVector2 LAntiAliasingLibrary::GetShift(uint32 Frame)
{
    const uint32 Index = Frame % ShiftCount + 1;
    return FVector2(TurnDigits(Index, 2) - 0.5f, TurnDigits(Index, 3) - 0.5f);
}

FMatrix44 LAntiAliasingLibrary::Shift(const FMatrix44& ViewProjection, FVector2 Pixels, FVector2 Size)
{
    // Clip space is two units wide before the division by w
    const FVector2 Clip = FVector2(2.0f * Pixels.X / Size.X, 2.0f * Pixels.Y / Size.Y);
    FMatrix44 Shifted = ViewProjection;
    for (int32 Column = 0; Column < 4; ++Column)
    {
        Shifted.M[Column][0] += Clip.X * ViewProjection.M[Column][3];
        Shifted.M[Column][1] += Clip.Y * ViewProjection.M[Column][3];
    }
    return Shifted;
}

float LAntiAliasingLibrary::GetShare(uint32 Kept)
{
    return LMathLibrary::Max(1.0f / static_cast<float>(LMathLibrary::Min(Kept, 1000u) + 1), LeastShare);
}

float LAntiAliasingLibrary::TurnDigits(uint32 Index, uint32 Base)
{
    float Result = 0.0f;
    float Digit = 1.0f;
    while (Index > 0)
    {
        Digit /= static_cast<float>(Base);
        Result += Digit * static_cast<float>(Index % Base);
        Index /= Base;
    }
    return Result;
}
