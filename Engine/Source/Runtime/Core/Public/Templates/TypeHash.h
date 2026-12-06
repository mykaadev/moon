#pragma once

#include "CoreTypes.h"

#include <concepts>
#include <cstddef>
#include <functional>

/**
 * A type usable as a key in hashed containers. It defines
 *
 *     uint64 GetTypeHash() const;
 *
 * and equal values return equal hashes
 */
template <typename ValueType>
concept CHasTypeHash = requires(const ValueType& Value) {
    { Value.GetTypeHash() } -> std::convertible_to<uint64>;
};

// Hashes keys for hashed containers. Uses GetTypeHash() when the type defines it, and
// the standard library hash for built-in types such as integers, floats and pointers
struct FTypeHasher final
{
    /** The hash of Value */
    template <typename ValueType>
    [[nodiscard]] std::size_t operator()(const ValueType& Value) const
    {
        if constexpr (CHasTypeHash<ValueType>)
        {
            return static_cast<std::size_t>(Value.GetTypeHash());
        }
        else
        {
            return std::hash<ValueType>{}(Value);
        }
    }
};

/** Combines two hashes into one, for types whose hash depends on several members */
[[nodiscard]] constexpr uint64 HashCombine(uint64 Seed, uint64 Hash)
{
    return Seed ^ (Hash + 0x9e3779b97f4a7c15ull + (Seed << 6) + (Seed >> 2));
}
