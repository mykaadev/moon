#include "Core/Math/Types/FLinearColor.h"

#include "Core/Containers/Types/TArray.h"
#include "Core/Math/Libraries/LMathLibrary.h"

FLinearColor FLinearColor::FromColor(FColor Color)
{
    // Each value once, as every mesh that moves asks for three of them in each frame
    static const TArray<float> Decoded = []()
    {
        TArray<float> Values;
        for (int32 Value = 0; Value < 256; ++Value)
        {
            const float Encoded = static_cast<float>(Value) / 255.0f;
            Values.Add(Encoded <= 0.04045f ? Encoded / 12.92f : LMathLibrary::Pow((Encoded + 0.055f) / 1.055f, 2.4f));
        }
        return Values;
    }();
    return FLinearColor(Decoded[Color.R], Decoded[Color.G], Decoded[Color.B], static_cast<float>(Color.A) / 255.0f);
}
