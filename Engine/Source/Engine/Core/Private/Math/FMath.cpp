#include "Math/Library/FMath.h"

#include <limits>

// Everything here is worked out in double precision with sums, products, quotients and square roots, which
// every processor rounds the same way, and rounded to a float once at the end. No call into the C library but fmod, floor and the square root, whose results are exact

// Half of pi as two numbers: the first has few enough digits that its products with whole numbers are exact
static constexpr double HalfPiHigh = 1.57079632673412561417;
static constexpr double HalfPiLow = 6.07710050650619224932e-11;
static constexpr double HalfPi = 1.57079632679489661923;

static constexpr double LogOfTwo = 0.69314718055994530942;
static constexpr double SquareRootOfHalf = 0.70710678118654752440;

// 1.5 times 2^52: a double this large holds whole numbers only
static constexpr double RoundingPlace = 6755399441055744.0;

// How a double keeps its exponent: above this many bits of digits, with this much added
static constexpr uint64 DigitBits = 52;
static constexpr uint64 ExponentOfOne = 1023;

// The angles whose tangents are 0, 1/4, 1/2, 3/4 and 1
static constexpr double QuarterAngles[] = {
    0.0, 0.24497866312686415417, 0.46364760900080611621, 0.64350110879328438680, 0.78539816339744830962};

// The sine of Angle, from -Pi / 4 to Pi / 4: the first terms of its series
static double SineNearZero(double Angle)
{
    const double Square = Angle * Angle;
    return Angle * (1.0 + Square * (-1.0 / 6.0 + Square * (1.0 / 120.0 + Square * (-1.0 / 5040.0 + Square * (1.0 / 362880.0
        + Square * (-1.0 / 39916800.0 + Square * (1.0 / 6227020800.0)))))));
}

// The cosine of Angle, from -Pi / 4 to Pi / 4
static double CosineNearZero(double Angle)
{
    const double Square = Angle * Angle;
    return 1.0 + Square * (-1.0 / 2.0 + Square * (1.0 / 24.0 + Square * (-1.0 / 720.0 + Square * (1.0 / 40320.0
        + Square * (-1.0 / 3628800.0 + Square * (1.0 / 479001600.0))))));
}

// The whole number nearest to Value, which is far below 2^51, as a double; its lowest bits are those of OutBits. The sum
// with RoundingPlace has no room for digits behind the point, which is many times faster than a call to round
static double RoundToWhole(double Value, uint64& OutBits)
{
    const double Moved = Value + RoundingPlace;
    OutBits = FMath::BitCast<uint64>(Moved);
    return Moved - RoundingPlace;
}

// The sine of Radians, turned ahead by Quarters quarter turns
static double SineOf(double Radians, uint64 Quarters)
{
    // Past this, a float has few digits left for the angle, and the parts of half a pi no longer take it away exactly
    if (!(std::fabs(Radians) < 1.0e9))
    {
        Radians = std::fmod(Radians, 4.0 * HalfPi);
    }
    uint64 Bits = 0;
    const double Turns = RoundToWhole(Radians * (1.0 / HalfPi), Bits);
    const double Angle = (Radians - Turns * HalfPiHigh) - Turns * HalfPiLow;
    const uint64 Quarter = Bits + Quarters;
    const double Value = (Quarter & 1) != 0 ? CosineNearZero(Angle) : SineNearZero(Angle);
    return (Quarter & 2) != 0 ? -Value : Value;
}
// The angle of the point (X, Y), from -Pi to Pi
static double AngleOf(double Y, double X)
{
    const double Width = std::fabs(X);
    const double Height = std::fabs(Y);
    const double Long = Width > Height ? Width : Height;
    const double Tangent = Long > 0.0 ? (Width > Height ? Height : Width) / Long : 0.0;

    // The nearest of the known angles, then the first terms of the series for the little that is left
    const int32 Nearest = Tangent >= 0.0 && Tangent <= 1.0 ? static_cast<int32>(Tangent * 4.0 + 0.5) : 0;
    const double Known = Nearest * 0.25;
    const double Left = (Tangent - Known) / (1.0 + Tangent * Known);
    const double Square = Left * Left;
    double Angle = QuarterAngles[Nearest] + Left * (1.0 + Square * (-1.0 / 3.0 + Square * (1.0 / 5.0 + Square * (-1.0 / 7.0
        + Square * (1.0 / 9.0 + Square * (-1.0 / 11.0 + Square * (1.0 / 13.0 + Square * (-1.0 / 15.0))))))));
    Angle = Height > Width ? HalfPi - Angle : Angle;
    Angle = std::signbit(X) ? 2.0 * HalfPi - Angle : Angle;
    return std::copysign(Angle, Y);
}

// Two raised to the power Exponent; 0 below what a double holds with all its digits
static double PowerOfTwo(double Exponent)
{
    if (!(Exponent > -1022.0 && Exponent < 1023.0))
    {
        return Exponent >= 1023.0 ? std::numeric_limits<double>::infinity() : (Exponent <= -1022.0 ? 0.0 : Exponent);
    }
    uint64 Bits = 0;
    const double Whole = RoundToWhole(Exponent, Bits);
    const double Part = (Exponent - Whole) * LogOfTwo;
    const double Square = Part * Part;
    const double Even = 1.0 + Square * (1.0 / 2.0 + Square * (1.0 / 24.0 + Square * (1.0 / 720.0 + Square * (1.0 / 40320.0
        + Square * (1.0 / 3628800.0)))));
    const double Odd = 1.0 + Square * (1.0 / 6.0 + Square * (1.0 / 120.0 + Square * (1.0 / 5040.0 + Square * (1.0 / 362880.0
        + Square * (1.0 / 39916800.0)))));

    // The whole part is the double's own exponent
    return (Even + Part * Odd) * FMath::BitCast<double>((Bits + ExponentOfOne) << DigitBits);
}

// The base-2 logarithm of Value; exact for the powers of two
static double LogarithmOf(double Value)
{
    if (!(Value > 0.0) || Value == std::numeric_limits<double>::infinity())
    {
        return Value == 0.0 ? -std::numeric_limits<double>::infinity()
                            : (Value < 0.0 ? std::numeric_limits<double>::quiet_NaN() : Value);
    }

    // Value is Part, from the square root of a half to that of two, times a power of two: the double's own exponent
    const uint64 Moved = FMath::BitCast<uint64>(Value) - FMath::BitCast<uint64>(SquareRootOfHalf);
    const int64 Whole = static_cast<int64>(Moved) >> DigitBits;
    const double Part = FMath::BitCast<double>(FMath::BitCast<uint64>(Value) - (static_cast<uint64>(Whole) << DigitBits));
    const double Ratio = (Part - 1.0) / (Part + 1.0);
    const double Square = Ratio * Ratio;
    const double Sum = 1.0 + Square * (1.0 / 3.0 + Square * (1.0 / 5.0 + Square * (1.0 / 7.0 + Square * (1.0 / 9.0
        + Square * (1.0 / 11.0 + Square * (1.0 / 13.0 + Square * (1.0 / 15.0 + Square * (1.0 / 17.0))))))));
    return static_cast<double>(Whole) + Ratio * Sum * (2.0 / LogOfTwo);
}
// Base raised to the power Exponent
static double PowerOf(double Base, double Exponent)
{
    if (Exponent == 0.0 || Base == 1.0)
    {
        return 1.0;
    }
    const double Size = PowerOfTwo(Exponent * LogarithmOf(std::fabs(Base)));
    if (!std::signbit(Base))
    {
        return Size;
    }

    // A negative number has only whole powers; the odd ones are negative
    const bool bWhole = std::floor(Exponent) == Exponent;
    const bool bOdd = bWhole && std::floor(Exponent * 0.5) * 2.0 != Exponent;
    return bWhole || Base == 0.0 ? (bOdd ? -Size : Size) : std::numeric_limits<double>::quiet_NaN();
}

float FMath::Sin(float Radians)
{
    return static_cast<float>(SineOf(Radians, 0));
}

float FMath::Cos(float Radians)
{
    return static_cast<float>(SineOf(Radians, 1));
}

float FMath::Asin(float Value)
{
    return static_cast<float>(AngleOf(Value, std::sqrt((1.0 - Value) * (1.0 + Value))));
}

float FMath::Acos(float Value)
{
    return static_cast<float>(AngleOf(std::sqrt((1.0 - Value) * (1.0 + Value)), Value));
}

float FMath::Tan(float Radians)
{
    return static_cast<float>(SineOf(Radians, 0) / SineOf(Radians, 1));
}

float FMath::Atan2(float Y, float X)
{
    return static_cast<float>(AngleOf(Y, X));
}

float FMath::Exp(float Value)
{
    return static_cast<float>(PowerOfTwo(Value * (1.0 / LogOfTwo)));
}

float FMath::Pow(float Base, float Exponent)
{
    return static_cast<float>(PowerOf(Base, Exponent));
}

double FMath::Pow(double Base, double Exponent)
{
    return PowerOf(Base, Exponent);
}

double FMath::Cbrt(double Value)
{
    if (Value == 0.0 || !std::isfinite(Value))
    {
        return Value;
    }

    // Close by its logarithm, then one step of Newton's method for the last digits
    const double Near = std::copysign(PowerOfTwo(LogarithmOf(std::fabs(Value)) / 3.0), Value);
    return Near - (Near - Value / (Near * Near)) / 3.0;
}

float FMath::Exp2(float Value)
{
    return static_cast<float>(PowerOfTwo(Value));
}

float FMath::Log(float Value)
{
    return static_cast<float>(LogarithmOf(Value) * LogOfTwo);
}

float FMath::Log2(float Value)
{
    return static_cast<float>(LogarithmOf(Value));
}

double FMath::Log10(double Value)
{
    return LogarithmOf(Value) * 0.30102999566398119521;
}
