#pragma once

#include "Math/FVector.h"

// A rotation as three angles in degrees, the way people author and read rotations: Roll
// about X (forward), Pitch about Y (right), Yaw about Z (up), applied roll, then pitch,
// then yaw. Runtime code turns it into an FQuat
struct FRotator final
{
public: // Functions
    /** No rotation */
    [[nodiscard]] static constexpr FRotator Zero() { return FRotator(0.0f, 0.0f, 0.0f); }

    /** The rotation as a quaternion */
    [[nodiscard]] struct FQuat ToQuat() const;

    /** The direction that the rotation turns +X to */
    [[nodiscard]] FVector GetForward() const;

    /** A copy with each angle in the range -180 to 180 */
    [[nodiscard]] FRotator GetNormalized() const;

    /** True when each angle, normalized, differs from Other's by at most Tolerance degrees */
    [[nodiscard]] bool Equals(const FRotator& Other, float Tolerance = FMath::Tolerance) const;

    /** Exact comparison. Use Equals to allow for floating-point error */
    [[nodiscard]] constexpr bool operator==(const FRotator& Other) const = default;

    /** Angle in the range -180 to 180 degrees */
    [[nodiscard]] static float NormalizeAxis(float Degrees);

public: // Variables
    /** Rotation about Y (right): positive looks up, in degrees */
    float Pitch = 0.0f;

    /** Rotation about Z (up): positive turns right, in degrees */
    float Yaw = 0.0f;

    /** Rotation about X (forward): positive tilts the right side down, in degrees */
    float Roll = 0.0f;
};

template <>
struct std::formatter<FRotator> : std::formatter<float>
{
    /** Writes "(Pitch=P, Yaw=Y, Roll=R)" */
    template <typename FormatContextType>
    typename FormatContextType::iterator format(const FRotator& Value, FormatContextType& Context) const
    {
        return std::format_to(Context.out(), "(Pitch={}, Yaw={}, Roll={})", Value.Pitch, Value.Yaw, Value.Roll);
    }
};
