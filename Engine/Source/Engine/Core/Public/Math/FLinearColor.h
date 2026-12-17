#pragma once

#include "Math/FColor.h"

// A color in linear light, as lighting adds and scales it: each channel in proportion to the
// light's energy, with no upper limit
struct FLinearColor final
{
public: // Functions
    /** Color, whose channels are display-encoded (sRGB), in linear light */
    [[nodiscard]] static FLinearColor FromColor(FColor Color);

    /** This color with every channel times Scale */
    [[nodiscard]] constexpr FLinearColor operator*(float Scale) const { return FLinearColor(R * Scale, G * Scale, B * Scale, A); }

    /** This color filtered by Other, channel by channel, as a surface of color Other reflects it */
    [[nodiscard]] constexpr FLinearColor operator*(const FLinearColor& Other) const
    {
        return FLinearColor(R * Other.R, G * Other.G, B * Other.B, A * Other.A);
    }

    /** The light of this color and Other together */
    [[nodiscard]] constexpr FLinearColor operator+(const FLinearColor& Other) const
    {
        return FLinearColor(R + Other.R, G + Other.G, B + Other.B, A);
    }

public: // Variables
    /** Red */
    float R = 0.0f;

    /** Green */
    float G = 0.0f;

    /** Blue */
    float B = 0.0f;

    /** Opacity, 0 to 1 */
    float A = 1.0f;
};
