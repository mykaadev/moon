#pragma once

#include "Containers/TArray.h"
#include "Math/Library/FMath.h"
#include "Reflection/ReflectionTypes.h"
#include "Strings/FString.h"
#include "Templates/TOptional.h"

// How a curve goes from one key to the next
enum class ECurveMode : uint8
{
    Constant, // Keeps the key's value until the next key
    Linear,   // A straight line to the next key
    Cubic,    // A smooth curve shaped by the two keys' tangents
};

// One key of a curve: a value at a time, with the slopes it arrives and leaves with
struct FCurveKey final
{
    /** Where the key is along the curve, such as seconds or a speed */
    float Time = 0.0f;

    /** The value at Time */
    float Value = 0.0f;

    /** The slope, value per time, that the curve arrives at the key with */
    float ArriveTangent = 0.0f;

    /** The slope that the curve leaves the key with */
    float LeaveTangent = 0.0f;

    /** How the curve goes from this key to the next */
    ECurveMode Mode = ECurveMode::Cubic;

    [[nodiscard]] bool operator==(const FCurveKey& Other) const = default;
};

// A value that changes over a range, set by people rather than code: keys sorted by time,
// joined by constant, linear or cubic segments. Before the first key the curve holds the
// first value, after the last key the last value; a curve without keys is 0. It saves as one
// line of text, a key after another: "0 1 0 0 cubic; 800 0.25 0 0 linear"
//
//     FCurve Thrust = FCurve::MakeLine(0.0f, 1.0f, 800.0f, 0.25f);
//     const float Strength = Thrust.Evaluate(Speed);
struct FCurve final
{
public: // Functions
    /** A line from (FromTime, FromValue) to (ToTime, ToValue), flat beyond its ends */
    [[nodiscard]] static FCurve MakeLine(float FromTime, float FromValue, float ToTime, float ToValue);

    /** The curve's value at Time */
    [[nodiscard]] float Evaluate(float Time) const;

    /** Adds a key at Time with Value, in order, with smooth tangents; returns its index */
    int32 AddKey(float Time, float Value, ECurveMode Mode = ECurveMode::Cubic);

    /** Moves the key at Index to Time and Value, keeping the keys in order; returns its new index */
    int32 MoveKey(int32 Index, float Time, float Value);

    /** Removes the key at Index */
    void RemoveKey(int32 Index);

    /** Gives the key at Index the slope of its neighbours, flat at the ends, the same on both sides */
    void SmoothKey(int32 Index);

    /** The smallest and largest time and value of the keys; (0, 0) to (1, 1) without keys */
    void GetRange(float& OutMinTime, float& OutMaxTime, float& OutMinValue, float& OutMaxValue) const;

    /** The curve as one line of text */
    [[nodiscard]] FString ToText() const;

    /** The curve that ToText wrote, or nothing when the text is not one */
    [[nodiscard]] static TOptional<FCurve> FromText(FStringView Text);

    /** The name of Mode in the text, such as "cubic" */
    [[nodiscard]] static FStringView GetModeName(ECurveMode Mode);

    [[nodiscard]] bool operator==(const FCurve& Other) const = default;

public: // Variables
    /** The keys, sorted by time */
    TArray<FCurveKey> Keys;
};

template <>
struct TPropertyType<FCurve>
{
    static constexpr EPropertyType Type = EPropertyType::Curve;

    /** The curve's text */
    [[nodiscard]] static FString ToText(const FCurve& Value) { return Value.ToText(); }

    /** The curve from its text, or nothing */
    [[nodiscard]] static TOptional<FCurve> FromText(FStringView Text) { return FCurve::FromText(Text); }
};
