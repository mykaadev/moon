#include "Math/Color.h"

#include <algorithm>
#include <cmath>

// Converts one sRGB channel to linear light, by the WCAG definition
class FColorChannels final
{
public: // Functions
    FColorChannels() = delete;

    /** The linear value of Channel, from 0 to 1 */
    [[nodiscard]] static float ToLinear(uint8 Channel)
    {
        const float Value = static_cast<float>(Channel) / 255.0f;
        return Value <= 0.03928f ? Value / 12.92f : std::pow((Value + 0.055f) / 1.055f, 2.4f);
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
    return (std::max(FirstLuminance, SecondLuminance) + 0.05f) / (std::min(FirstLuminance, SecondLuminance) + 0.05f);
}
