#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Misc/Libraries/LCheckLibrary.h"
#include "Core/Templates/Types/TypeHash.h"
#include "Core/Templates/Types/Utility.h"
#include "Core/Types/CoreTypes.h"

#include <cstddef>
#include <functional>
#include <type_traits>
#include <unordered_map>
#include <utility>

// An unordered key-value map with fast lookup and unique keys
template <typename KeyType, typename ValueType>
class TMap final
{
    using StorageType = std::unordered_map<KeyType, ValueType, FTypeHasher, std::equal_to<>>;

    /** What the map is asked with: the key, or a view of it such as FStringView for FString */
    using KeyViewType = TKeyViewOf<KeyType>;

public:
    /** Iterator over the pairs, for range-based for loops */
    using Iterator = typename StorageType::iterator;

    /** Iterator over the pairs of a const map, for range-based for loops */
    using ConstIterator = typename StorageType::const_iterator;

public: // Functions
    /** Constructor */
    TMap() = default;

    /** Number of pairs */
    [[nodiscard]] int32 Num() const { return static_cast<int32>(Pairs.size()); }

    /** True when the map has no pairs */
    [[nodiscard]] bool IsEmpty() const { return Pairs.empty(); }

    /** Removes every pair */
    void Clear() { Pairs.clear(); }

    /** Makes room for Count pairs */
    void Reserve(int32 Count) { Pairs.reserve(static_cast<std::size_t>(Count)); }

    /** Sets the value for Key and replaces any existing one. Returns the stored value */
    template <typename InKeyType, typename InValueType>
    ValueType& Add(InKeyType&& Key, InValueType&& Value)
    {
        return Pairs.insert_or_assign(KeyType(Forward<InKeyType>(Key)), Forward<InValueType>(Value)).first->second;
    }

    /** The value for Key. Adds a default-constructed value when Key is missing */
    ValueType& FindOrAdd(KeyViewType Key)
    {
        if constexpr (std::is_same_v<KeyViewType, const KeyType&>)
        {
            return Pairs[Key];
        }
        else
        {
            ValueType* const Value = Find(Key);
            return Value != nullptr ? *Value : Pairs[KeyType(Key)];
        }
    }

    /** The value for Key, or null when Key is missing */
    [[nodiscard]] ValueType* Find(KeyViewType Key)
    {
        const Iterator Found = Pairs.find(Key);
        return Found == Pairs.end() ? nullptr : &Found->second;
    }

    /** The value for Key, or null when Key is missing */
    [[nodiscard]] const ValueType* Find(KeyViewType Key) const
    {
        const ConstIterator Found = Pairs.find(Key);
        return Found == Pairs.end() ? nullptr : &Found->second;
    }

    /** The value for Key. Checks that Key exists */
    [[nodiscard]] ValueType& FindChecked(KeyViewType Key)
    {
        ValueType* const Value = Find(Key);
        ENGINE_CHECKF(Value != nullptr, "TMap::FindChecked was called with a key that is not in the map.");
        return *Value;
    }

    /** The value for Key. Checks that Key exists */
    [[nodiscard]] const ValueType& FindChecked(KeyViewType Key) const
    {
        const ValueType* const Value = Find(Key);
        ENGINE_CHECKF(Value != nullptr, "TMap::FindChecked was called with a key that is not in the map.");
        return *Value;
    }

    /** A copy of the value for Key, or a default-constructed value when Key is missing */
    [[nodiscard]] ValueType FindRef(KeyViewType Key) const
    {
        const ValueType* const Value = Find(Key);
        return Value != nullptr ? *Value : ValueType{};
    }

    /** True when Key is in the map */
    [[nodiscard]] bool Contains(KeyViewType Key) const { return Pairs.contains(Key); }

    /** Removes Key and its value. Returns false when Key was not in the map */
    bool Remove(KeyViewType Key)
    {
        const Iterator Found = Pairs.find(Key);
        if (Found == Pairs.end())
        {
            return false;
        }
        Pairs.erase(Found);
        return true;
    }

    /** Every key, in iteration order */
    [[nodiscard]] TArray<KeyType> GetKeys() const
    {
        TArray<KeyType> Keys;
        Keys.Reserve(Num());
        for (const auto& [Key, Value] : Pairs)
        {
            Keys.Add(Key);
        }
        return Keys;
    }

    /** True when both maps hold the same pairs */
    [[nodiscard]] bool operator==(const TMap& Other) const = default;

    /** The first pair, for range-based for loops: `for (auto& [Key, Value] : Map)` */
    [[nodiscard]] Iterator begin() { return Pairs.begin(); }

    /** One past the last pair, for range-based for loops */
    [[nodiscard]] Iterator end() { return Pairs.end(); }

    /** The first pair, for range-based for loops */
    [[nodiscard]] ConstIterator begin() const { return Pairs.begin(); }

    /** One past the last pair, for range-based for loops */
    [[nodiscard]] ConstIterator end() const { return Pairs.end(); }

private: // Variables
    /** The pairs */
    StorageType Pairs;
};
