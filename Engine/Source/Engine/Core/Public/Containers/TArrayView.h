#pragma once

#include "CoreTypes.h"
#include "Misc/Library/FCheck.h"

#include <concepts>
#include <cstddef>
#include <span>

// A view of contiguous elements that someone else owns: any container with GetData()
// and Num(), or a pointer and a count. Cheap to copy and to pass by value. The elements
// must outlive the view
//
//     float Sum(TArrayView<const float> Values);
//     Sum(MyArray);
template <typename ElementType>
class TArrayView final
{
public: // Functions
    /** Constructor */
    constexpr TArrayView() = default;

    /** Constructor */
    constexpr TArrayView(ElementType* Data, int32 Count)
        : Elements(Data, static_cast<std::size_t>(Count))
    {
    }

    /** Constructor. Views every element of a built-in array */
    template <std::size_t Count>
    constexpr TArrayView(ElementType (&Array)[Count])
        : Elements(Array, Count)
    {
    }

    /** Constructor, from any engine container that stores its elements contiguously */
    template <typename ContainerType>
        requires requires(ContainerType& Container) {
            { Container.GetData() } -> std::convertible_to<ElementType*>;
            { Container.Num() } -> std::convertible_to<int32>;
        }
    constexpr TArrayView(ContainerType& Container)
        : Elements(Container.GetData(), static_cast<std::size_t>(Container.Num()))
    {
    }

    /** Number of elements */
    [[nodiscard]] constexpr int32 Num() const { return static_cast<int32>(Elements.size()); }

    /** True when the view has no elements */
    [[nodiscard]] constexpr bool IsEmpty() const { return Elements.empty(); }

    /** True when Index refers to an element */
    [[nodiscard]] constexpr bool IsValidIndex(int32 Index) const { return Index >= 0 && Index < Num(); }

    /** Pointer to the first element */
    [[nodiscard]] constexpr ElementType* GetData() const { return Elements.data(); }

    /** The element at Index. Checks that Index is valid */
    [[nodiscard]] constexpr ElementType& operator[](int32 Index) const
    {
        ENGINE_CHECKF(IsValidIndex(Index), "Array view index {} is out of range (Num {}).", Index, Num());
        return Elements[static_cast<std::size_t>(Index)];
    }

    /** Count elements from Start. Checks that the range is inside the view */
    [[nodiscard]] constexpr TArrayView Slice(int32 Start, int32 Count) const
    {
        ENGINE_CHECKF(Start >= 0 && Count >= 0 && Start + Count <= Num(),
            "Slice [{}, {}) is out of range (Num {}).", Start, Start + Count, Num());
        return TArrayView(Elements.data() + Start, Count);
    }

    /** True when an element equals Item */
    [[nodiscard]] constexpr bool Contains(const ElementType& Item) const
    {
        for (const ElementType& Element : Elements)
        {
            if (Element == Item)
            {
                return true;
            }
        }
        return false;
    }

    /** The first element, for range-based for loops */
    [[nodiscard]] constexpr ElementType* begin() const { return Elements.data(); }

    /** One past the last element, for range-based for loops */
    [[nodiscard]] constexpr ElementType* end() const { return Elements.data() + Elements.size(); }

private: // Variables
    /** The viewed elements */
    std::span<ElementType> Elements;
};
