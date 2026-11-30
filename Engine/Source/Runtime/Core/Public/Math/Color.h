#pragma once

#include "CoreTypes.h"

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
    [[nodiscard]] static constexpr FColor Black() { return {0, 0, 0, 255}; }

    /** Opaque white */
    [[nodiscard]] static constexpr FColor White() { return {255, 255, 255, 255}; }

    /** Opaque red */
    [[nodiscard]] static constexpr FColor Red() { return {255, 0, 0, 255}; }

    /** Opaque green */
    [[nodiscard]] static constexpr FColor Green() { return {0, 255, 0, 255}; }

    /** Opaque blue */
    [[nodiscard]] static constexpr FColor Blue() { return {0, 0, 255, 255}; }

    /** Fully transparent */
    [[nodiscard]] static constexpr FColor Transparent() { return {0, 0, 0, 0}; }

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
