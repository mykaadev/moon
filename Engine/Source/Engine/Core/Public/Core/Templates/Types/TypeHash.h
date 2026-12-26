#pragma once

#include "Core/Types/CoreTypes.h"

#include <concepts>
#include <cstddef>
#include <functional>

/** A type usable as a key in hashed containers, defining GetTypeHash() */
template <typename ValueType>
concept HasTypeHash = requires(const ValueType& Value) {
    { Value.GetTypeHash() } -> std::convertible_to<uint64>;
};

// Hashes keys for hashed containers, using GetTypeHash() or the standard hash
struct FTypeHasher final
{
    /** The hash of Value */
    template <typename ValueType>
    [[nodiscard]] std::size_t operator()(const ValueType& Value) const
    {
        if constexpr (HasTypeHash<ValueType>)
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
