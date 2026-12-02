#pragma once

#include "Misc/Library/FCheck.h"
#include "Templates/Utility.h"

#include <optional>

// A value that may or may not be present
//
//     TOptional<int32> FindScore(FStringView Name);
//
//     TOptional<int32> Score = FindScore("Player");
//     if (Score.IsSet())
//     {
//         Use(Score.GetValue());
//     }
//     int32 ScoreOrZero = Score.Get(0);
//
// Return `{}` from a function to mean "no value"
template <typename ValueType>
class TOptional final
{
public: // Functions
    /** Constructor */
    constexpr TOptional() = default;

    /** Constructor */
    constexpr TOptional(const ValueType& InValue)
        : Storage(InValue)
    {
    }

    /** Constructor */
    constexpr TOptional(ValueType&& InValue)
        : Storage(MoveTemp(InValue))
    {
    }

    /** True when a value is present */
    [[nodiscard]] constexpr bool IsSet() const { return Storage.has_value(); }

    /** True when a value is present */
    constexpr explicit operator bool() const { return IsSet(); }

    /** The value. Checks that one is present */
    [[nodiscard]] constexpr ValueType& GetValue()
    {
        ENGINE_CHECKF(IsSet(), "TOptional::GetValue was called on an empty optional.");
        return *Storage;
    }

    /** The value. Checks that one is present */
    [[nodiscard]] constexpr const ValueType& GetValue() const
    {
        ENGINE_CHECKF(IsSet(), "TOptional::GetValue was called on an empty optional.");
        return *Storage;
    }

    /** The value, or DefaultValue when none is present */
    [[nodiscard]] constexpr ValueType Get(const ValueType& DefaultValue) const
    {
        return IsSet() ? *Storage : DefaultValue;
    }

    /** Replaces the contents with a value built from Arguments, and returns it */
    template <typename... ArgTypes>
    ValueType& Emplace(ArgTypes&&... Arguments)
    {
        return Storage.emplace(Forward<ArgTypes>(Arguments)...);
    }

    /** Removes the value */
    void Reset() { Storage.reset(); }

    /** The value. Checks that one is present */
    [[nodiscard]] constexpr ValueType& operator*() { return GetValue(); }

    /** The value. Checks that one is present */
    [[nodiscard]] constexpr const ValueType& operator*() const { return GetValue(); }

    /** The value. Checks that one is present */
    [[nodiscard]] constexpr ValueType* operator->() { return &GetValue(); }

    /** The value. Checks that one is present */
    [[nodiscard]] constexpr const ValueType* operator->() const { return &GetValue(); }

    /** True when both are empty, or both hold equal values */
    [[nodiscard]] constexpr bool operator==(const TOptional& Other) const { return Storage == Other.Storage; }

    /** True when this holds a value equal to Other */
    [[nodiscard]] constexpr bool operator==(const ValueType& Other) const { return IsSet() && *Storage == Other; }

private: // Variables
    /** The value, when present */
    std::optional<ValueType> Storage;
};
