#include "Math/FColor.h"

#include "Math/Library/FMath.h"
#include "Strings/Library/FChar.h"

// Converts one sRGB channel to linear light, by the WCAG definition
class FColorChannels final
{
public: // Functions
    FColorChannels() = delete;

    /** The linear value of Channel, from 0 to 1 */
    [[nodiscard]] static float ToLinear(uint8 Channel)
    {
        const float Value = static_cast<float>(Channel) / 255.0f;
        return Value <= 0.03928f ? Value / 12.92f : FMath::Pow((Value + 0.055f) / 1.055f, 2.4f);
    }
};

float FColor::GetRelativeLuminance() const
{
    return 0.2126f * FColorChannels::ToLinear(R) + 0.7152f * FColorChannels::ToLinear(G) + 0.0722f * FColorChannels::ToLinear(B);
}

float FColor::GetContrastRatio(FColor First, FColor Second)
{
    const float FirstLuminance = First.GetRelativeLuminance();
    const float SecondLuminance = Second.GetRelativeLuminance();
    return (FMath::Max(FirstLuminance, SecondLuminance) + 0.05f) / (FMath::Min(FirstLuminance, SecondLuminance) + 0.05f);
}

TOptional<FColor> FColor::FromText(FStringView Text)
{
    if (!Text.StartsWith("#") || (Text.Len() != 7 && Text.Len() != 9))
    {
        return {};
    }
    uint8 Channels[4] = {0, 0, 0, 255};
    for (int32 Channel = 0; Channel * 2 + 1 < Text.Len(); ++Channel)
    {
        const int32 High = FChar::GetHexValue(Text[1 + Channel * 2]);
        const int32 Low = FChar::GetHexValue(Text[2 + Channel * 2]);
        if (High < 0 || Low < 0)
        {
            return {};
        }
        Channels[Channel] = static_cast<uint8>(High * 16 + Low);
    }
    return FColor(Channels[0], Channels[1], Channels[2], Channels[3]);
}

FString FColor::ToText() const
{
    return FString::Format("#{:02X}{:02X}{:02X}{:02X}", R, G, B, A);
}

FColor FColor::FromHsv(float HueDegrees, float Saturation, float Value, uint8 Alpha)
{
    const float Hue = FMath::Clamp(HueDegrees - FMath::Floor(HueDegrees / 360.0f) * 360.0f, 0.0f, 359.999f) / 60.0f;
    const float Chroma = Value * Saturation;
    const float Second = Chroma * (1.0f - FMath::Abs(Hue - FMath::Floor(Hue / 2.0f) * 2.0f - 1.0f));
    const float Base = Value - Chroma;
    float Red = 0.0f, Green = 0.0f, Blue = 0.0f;
    switch (static_cast<int32>(Hue))
    {
    case 0:
        Red = Chroma;
        Green = Second;
        break;
    case 1:
        Red = Second;
        Green = Chroma;
        break;
    case 2:
        Green = Chroma;
        Blue = Second;
        break;
    case 3:
        Green = Second;
        Blue = Chroma;
        break;
    case 4:
        Red = Second;
        Blue = Chroma;
        break;
    default:
        Red = Chroma;
        Blue = Second;
        break;
    }
    const auto ToChannel = [Base](float Channel)
    {
        return static_cast<uint8>(FMath::Clamp(FMath::Round((Channel + Base) * 255.0f), 0.0f, 255.0f));
    };
    return FColor(ToChannel(Red), ToChannel(Green), ToChannel(Blue), Alpha);
}
