#pragma once

#include "Containers/TArray.h"
#include "CoreTypes.h"
#include "Templates/TypeHash.h"
#include "Templates/Utility.h"

#include <cstddef>
#include <initializer_list>
#include <unordered_set>

// An unordered collection of unique values with fast membership tests. Element types
// need equality and a hash: built-in types work, as does any type with a GetTypeHash()
// member
//
//     TSet<FString> Visited;
//     Visited.Add("Start");
//     if (Visited.Contains("Start")) { ... }
//
// Iteration order is unspecified and changes when elements are added
template <typename ElementType>
class TSet final
{
    using StorageType = std::unordered_set<ElementType, FTypeHasher>;

public:
    /** Iterator over the elements, for range-based for loops */
    using ConstIterator = typename StorageType::const_iterator;

public: // Functions
    /** Constructor */
    TSet() = default;

    /** Constructor */
    TSet(std::initializer_list<ElementType> Items)
        : Elements(Items)
    {
    }

    /** Number of elements */
    [[nodiscard]] int32 Num() const { return static_cast<int32>(Elements.size()); }

    /** True when the set has no elements */
    [[nodiscard]] bool IsEmpty() const { return Elements.empty(); }

    /** Removes every element */
    void Clear() { Elements.clear(); }

    /** Makes room for Count elements */
    void Reserve(int32 Count) { Elements.reserve(static_cast<std::size_t>(Count)); }

    /** Adds Item. Returns false when an equal element was already present */
    bool Add(const ElementType& Item) { return Elements.insert(Item).second; }

    /** Adds Item. Returns false when an equal element was already present */
    bool Add(ElementType&& Item) { return Elements.insert(MoveTemp(Item)).second; }

    /** True when an element equals Item */
    [[nodiscard]] bool Contains(const ElementType& Item) const { return Elements.contains(Item); }

    /** Removes Item. Returns false when it was not present */
    bool Remove(const ElementType& Item) { return Elements.erase(Item) > 0; }

    /** Every element, in iteration order */
    [[nodiscard]] TArray<ElementType> ToArray() const
    {
        TArray<ElementType> Result;
        Result.Reserve(Num());
        for (const ElementType& Item : Elements)
        {
            Result.Add(Item);
        }
        return Result;
    }

    /** True when both sets hold the same elements */
    [[nodiscard]] bool operator==(const TSet& Other) const = default;

    /** The first element, for range-based for loops. Elements cannot change while iterating */
    [[nodiscard]] ConstIterator begin() const { return Elements.begin(); }

    /** One past the last element, for range-based for loops */
    [[nodiscard]] ConstIterator end() const { return Elements.end(); }

private: // Variables
    /** The elements */
    StorageType Elements;
};
