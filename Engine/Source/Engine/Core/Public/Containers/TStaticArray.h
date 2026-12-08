#pragma once

#include "CoreTypes.h"
#include "Misc/Library/FCheck.h"

#include <array>
#include <concepts>
#include <cstddef>
#include <initializer_list>

// A fixed-size array stored inline, without heap allocation. Elements start
// value-initialized, zero for numbers and false for bools, or take one value each from braces
//
//     TStaticArray<float, 4> Weights;
//     Weights.Fill(0.25f);
//     const TStaticArray<int32, 2> Steps = {3, 7};
template <typename ElementType, int32 Count>
class TStaticArray final
{
    static_assert(Count > 0, "TStaticArray needs at least one element.");

public: // Functions
    /** Every element value-initialized */
    constexpr TStaticArray() = default;

    /** One value per element, in order: TStaticArray<int32, 2> Steps = {3, 7}. Checks that Values has Count values */
    constexpr TStaticArray(std::initializer_list<ElementType> Values)
    {
        ENGINE_CHECKF(static_cast<int32>(Values.size()) == Count, "Static array of {} given {} values.", Count,
            static_cast<int32>(Values.size()));
        const ElementType* Value = Values.begin();
        for (int32 Index = 0; Index < Count && Value != Values.end(); ++Index, ++Value)
        {
            Elements[static_cast<std::size_t>(Index)] = *Value;
        }
    }

    /** Number of elements */
    [[nodiscard]] static constexpr int32 Num() { return Count; }

    /** True when Index refers to an element */
    [[nodiscard]] static constexpr bool IsValidIndex(int32 Index) { return Index >= 0 && Index < Count; }

    /** The element at Index. Checks that Index is valid */
    [[nodiscard]] constexpr ElementType& operator[](int32 Index)
    {
        ENGINE_CHECKF(IsValidIndex(Index), "Static array index {} is out of range (Num {}).", Index, Count);
        return Elements[static_cast<std::size_t>(Index)];
    }

    /** The element at Index. Checks that Index is valid */
    [[nodiscard]] constexpr const ElementType& operator[](int32 Index) const
    {
        ENGINE_CHECKF(IsValidIndex(Index), "Static array index {} is out of range (Num {}).", Index, Count);
        return Elements[static_cast<std::size_t>(Index)];
    }

    /** Sets every element to Value */
    constexpr void Fill(const ElementType& Value) { Elements.fill(Value); }

    /** Pointer to the first element */
    [[nodiscard]] constexpr ElementType* GetData() { return Elements.data(); }

    /** Pointer to the first element */
    [[nodiscard]] constexpr const ElementType* GetData() const { return Elements.data(); }

    /** True when both arrays hold equal elements. Exists only for elements that can be compared */
    [[nodiscard]] constexpr bool operator==(const TStaticArray& Other) const
        requires std::equality_comparable<ElementType>
    {
        return Elements == Other.Elements;
    }

    /** The first element, for range-based for loops */
    [[nodiscard]] constexpr ElementType* begin() { return Elements.data(); }

    /** One past the last element, for range-based for loops */
    [[nodiscard]] constexpr ElementType* end() { return Elements.data() + Count; }

    /** The first element, for range-based for loops */
    [[nodiscard]] constexpr const ElementType* begin() const { return Elements.data(); }

    /** One past the last element, for range-based for loops */
    [[nodiscard]] constexpr const ElementType* end() const { return Elements.data() + Count; }

private: // Variables
    /** The elements, value-initialized */
    std::array<ElementType, static_cast<std::size_t>(Count)> Elements{};
};
