#include "Math/FLinearColor.h"

#include "Math/Library/FMath.h"

FLinearColor FLinearColor::FromColor(FColor Color)
{
    const auto Decode = [](uint8 Value)
    {
        const float Encoded = static_cast<float>(Value) / 255.0f;
        return Encoded <= 0.04045f ? Encoded / 12.92f : FMath::Pow((Encoded + 0.055f) / 1.055f, 2.4f);
    };
    return FLinearColor(Decode(Color.R), Decode(Color.G), Decode(Color.B), static_cast<float>(Color.A) / 255.0f);
}
