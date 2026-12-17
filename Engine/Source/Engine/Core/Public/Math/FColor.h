#pragma once

#include "CoreTypes.h"
#include "Strings/FString.h"
#include "Strings/FStringView.h"
#include "Templates/TOptional.h"

#include <format>

// An 8-bit-per-channel sRGB color. A is opacity: 255 is opaque, 0 is invisible
struct FColor final
{
    /** Red, 0 to 255 */
    uint8 R = 0;

    /** Green, 0 to 255 */
    uint8 G = 0;

    /** Blue, 0 to 255 */
    uint8 B = 0;

    /** Opacity, 0 to 255 */
    uint8 A = 255;

    /** Opaque black */
    [[nodiscard]] static constexpr FColor Black() { return FColor(0, 0, 0, 255); }

    /** Opaque white */
    [[nodiscard]] static constexpr FColor White() { return FColor(255, 255, 255, 255); }

    /** Opaque red */
    [[nodiscard]] static constexpr FColor Red() { return FColor(255, 0, 0, 255); }

    /** Opaque green */
    [[nodiscard]] static constexpr FColor Green() { return FColor(0, 255, 0, 255); }

    /** Opaque blue */
    [[nodiscard]] static constexpr FColor Blue() { return FColor(0, 0, 255, 255); }

    /** Fully transparent */
    [[nodiscard]] static constexpr FColor Transparent() { return FColor(0, 0, 0, 0); }

    /** The color written as 0xRRGGBB, as in design documents: FromHex(0x86A9F4) */
    [[nodiscard]] static constexpr FColor FromHex(uint32 Rgb, uint8 Alpha = 255)
    {
        return FColor(static_cast<uint8>((Rgb >> 16) & 0xFF), static_cast<uint8>((Rgb >> 8) & 0xFF),
            static_cast<uint8>(Rgb & 0xFF), Alpha);
    }

    /** The color that "#RRGGBB" or "#RRGGBBAA" writes, or nothing for other text */
    [[nodiscard]] static TOptional<FColor> FromText(FStringView Text);

    /** The color as "#RRGGBBAA" */
    [[nodiscard]] FString ToText() const;

    /**
     * The color of a hue, in degrees around the color wheel (0 red, 120 green, 240 blue), with Saturation and Value
     * from 0 to 1
     */
    [[nodiscard]] static FColor FromHsv(float HueDegrees, float Saturation, float Value, uint8 Alpha = 255);

    /** The color Alpha of the way from From to To, channel by channel, Alpha from 0 to 1 */
    [[nodiscard]] static constexpr FColor Lerp(FColor From, FColor To, float Alpha)
    {
        return FColor(LerpChannel(From.R, To.R, Alpha), LerpChannel(From.G, To.G, Alpha), LerpChannel(From.B, To.B, Alpha),
            LerpChannel(From.A, To.A, Alpha));
    }

    /** The same color with the opacity Alpha */
    [[nodiscard]] constexpr FColor WithAlpha(uint8 Alpha) const { return FColor(R, G, B, Alpha); }

    /** The four channels in one number, red in the lowest byte and opacity in the highest, as shaders unpack it */
    [[nodiscard]] constexpr uint32 GetPacked() const
    {
        return static_cast<uint32>(R) | (static_cast<uint32>(G) << 8) | (static_cast<uint32>(B) << 16)
            | (static_cast<uint32>(A) << 24);
    }

    /** How bright the color looks, from 0 (black) to 1 (white), by the WCAG definition. Opacity is ignored */
    [[nodiscard]] float GetRelativeLuminance() const;

    /** The WCAG contrast ratio of two colors, from 1 (the same) to 21 (black and white). Text needs at least 4.5 */
    [[nodiscard]] static float GetContrastRatio(FColor First, FColor Second);

    /** One channel Alpha of the way from From to To, rounded */
    [[nodiscard]] static constexpr uint8 LerpChannel(uint8 From, uint8 To, float Alpha)
    {
        const float Value = static_cast<float>(From) + (static_cast<float>(To) - static_cast<float>(From)) * Alpha;
        return static_cast<uint8>(Value < 0.0f ? 0.0f : (Value > 255.0f ? 255.0f : Value + 0.5f));
    }

    /** True when all four channels are equal */
    [[nodiscard]] constexpr bool operator==(const FColor& Other) const = default;
};

// Lets FColor values appear in format strings, as "(R, G, B, A)"
template <>
struct std::formatter<FColor>
{
    /** Accepts no format options */
    constexpr std::format_parse_context::iterator parse(std::format_parse_context& Context) { return Context.begin(); }

    /** Writes "(R, G, B, A)" */
    template <typename FormatContextType>
    typename FormatContextType::iterator format(FColor Value, FormatContextType& Context) const
    {
        return std::format_to(Context.out(), "({}, {}, {}, {})", Value.R, Value.G, Value.B, Value.A);
    }
};
