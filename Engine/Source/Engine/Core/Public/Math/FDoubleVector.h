#pragma once

#include "Math/FVector.h"

#include <format>

// A location in double precision, in centimeters, for places too far apart for floats: a float
// keeps about a millimeter at 100 km, a double keeps that at the size of the solar system
struct FDoubleVector final
{
    /** Forward component, in centimeters */
    double X = 0.0;

    /** Right component, in centimeters */
    double Y = 0.0;

    /** Up component, in centimeters */
    double Z = 0.0;

    /** The same location as Vector */
    [[nodiscard]] static constexpr FDoubleVector From(const FVector& Vector) { return FDoubleVector(Vector.X, Vector.Y, Vector.Z); }

    /** The location in floats; precise only near the origin */
    [[nodiscard]] constexpr FVector ToVector() const { return FVector(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(Z)); }

    /** Component-wise sum */
    [[nodiscard]] constexpr FDoubleVector operator+(const FDoubleVector& Other) const { return FDoubleVector(X + Other.X, Y + Other.Y, Z + Other.Z); }

    /** Component-wise difference */
    [[nodiscard]] constexpr FDoubleVector operator-(const FDoubleVector& Other) const { return FDoubleVector(X - Other.X, Y - Other.Y, Z - Other.Z); }

    /** Every component multiplied by Scale */
    [[nodiscard]] constexpr FDoubleVector operator*(double Scale) const { return FDoubleVector(X * Scale, Y * Scale, Z * Scale); }

    /** Adds Other */
    constexpr FDoubleVector& operator+=(const FDoubleVector& Other)
    {
        X += Other.X;
        Y += Other.Y;
        Z += Other.Z;
        return *this;
    }

    /** True when every component is the same */
    [[nodiscard]] constexpr bool operator==(const FDoubleVector& Other) const = default;

    /** The length */
    [[nodiscard]] double Length() const { return FMath::Sqrt(X * X + Y * Y + Z * Z); }
};

// Lets FDoubleVector values appear in format strings, as "(X, Y, Z)"
template <>
struct std::formatter<FDoubleVector>
{
    /** Accepts no format options */
    constexpr std::format_parse_context::iterator parse(std::format_parse_context& Context) { return Context.begin(); }

    /** Writes "(X, Y, Z)" */
    template <typename FormatContextType>
    typename FormatContextType::iterator format(const FDoubleVector& Value, FormatContextType& Context) const
    {
        return std::format_to(Context.out(), "({}, {}, {})", Value.X, Value.Y, Value.Z);
    }
};
