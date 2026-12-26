#include "Core/Math/Types/FColor.h"

#include "Core/Math/Libraries/LMathLibrary.h"
#include "Core/Strings/Libraries/LCharLibrary.h"

// Converts one sRGB channel to linear light, by the WCAG definition
class LColorChannelsLibrary final
{
public: // Functions
    LColorChannelsLibrary() = delete;

    /** The linear value of Channel, from 0 to 1 */
    [[nodiscard]] static float ToLinear(uint8 Channel)
    {
        const float Value = static_cast<float>(Channel) / 255.0f;
        return Value <= 0.03928f ? Value / 12.92f : LMathLibrary::Pow((Value + 0.055f) / 1.055f, 2.4f);
    }
};

float FColor::GetRelativeLuminance() const
{
    return 0.2126f * LColorChannelsLibrary::ToLinear(R) + 0.7152f * LColorChannelsLibrary::ToLinear(G) + 0.0722f * LColorChannelsLibrary::ToLinear(B);
}

float FColor::GetContrastRatio(FColor First, FColor Second)
{
    const float FirstLuminance = First.GetRelativeLuminance();
    const float SecondLuminance = Second.GetRelativeLuminance();
    return (LMathLibrary::Max(FirstLuminance, SecondLuminance) + 0.05f) / (LMathLibrary::Min(FirstLuminance, SecondLuminance) + 0.05f);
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
        const int32 High = LCharLibrary::GetHexValue(Text[1 + Channel * 2]);
        const int32 Low = LCharLibrary::GetHexValue(Text[2 + Channel * 2]);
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
    const float Hue = LMathLibrary::Clamp(HueDegrees - LMathLibrary::Floor(HueDegrees / 360.0f) * 360.0f, 0.0f, 359.999f) / 60.0f;
    const float Chroma = Value * Saturation;
    const float Second = Chroma * (1.0f - LMathLibrary::Abs(Hue - LMathLibrary::Floor(Hue / 2.0f) * 2.0f - 1.0f));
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
        return static_cast<uint8>(LMathLibrary::Clamp(LMathLibrary::Round((Channel + Base) * 255.0f), 0.0f, 255.0f));
    };
    return FColor(ToChannel(Red), ToChannel(Green), ToChannel(Blue), Alpha);
}
