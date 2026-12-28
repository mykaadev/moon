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

// How containers are asked for a KeyType. A type that owns memory names a view of it here, with the same hash, so that asking
// copies nothing; FString does
template <typename KeyType>
struct TKeyView
{
    using Type = const KeyType&;
};

/** What to ask a container of KeyType with, such as FStringView for FString */
template <typename KeyType>
using TKeyViewOf = typename TKeyView<KeyType>::Type;

// Hashes keys for hashed containers, using GetTypeHash() or the standard hash
struct FTypeHasher final
{
    /** Tells the standard containers that a view of a key finds the key */
    using is_transparent = void;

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
