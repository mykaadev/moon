#pragma once

#include "Core/Misc/Libraries/LCheckLibrary.h"
#include "Core/Templates/Types/TypeHash.h"
#include "Core/Templates/Types/Utility.h"
#include "Core/Types/CoreTypes.h"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <type_traits>
#include <vector>

// A resizable contiguous array with int32 indices, checked in Debug and Development builds
template <typename ElementType>
class TArray final
{
    static_assert(!std::is_same_v<ElementType, bool>,
        "TArray<bool> is not supported. Use TArray<uint8>, or a struct with a bool member.");

public:
    /** Iterator over the elements, for range-based for loops */
    using Iterator = typename std::vector<ElementType>::iterator;

    /** Iterator over the elements of a const array, for range-based for loops */
    using ConstIterator = typename std::vector<ElementType>::const_iterator;

public: // Functions
    /** Constructor */
    TArray() = default;

    /** Constructor */
    TArray(std::initializer_list<ElementType> Items)
        : Elements(Items)
    {
    }

    /** Number of elements */
    [[nodiscard]] int32 Num() const { return static_cast<int32>(Elements.size()); }

    /** True when the array has no elements */
    [[nodiscard]] bool IsEmpty() const { return Elements.empty(); }

    /** True when Index refers to an element */
    [[nodiscard]] bool IsValidIndex(int32 Index) const { return Index >= 0 && Index < Num(); }

    /** Makes room for at least Count elements without changing Num() */
    void Reserve(int32 Count) { Elements.reserve(static_cast<std::size_t>(Count)); }

    /** Grows or shrinks to Count elements. New elements are default-constructed */
    void SetNum(int32 Count) { Elements.resize(static_cast<std::size_t>(Count)); }

    /** Grows or shrinks to Count elements. New elements are copies of Value */
    void SetNum(int32 Count, const ElementType& Value) { Elements.resize(static_cast<std::size_t>(Count), Value); }

    /** Removes every element */
    void Clear() { Elements.clear(); }

    /** The element at Index. Checks that Index is valid */
    [[nodiscard]] ElementType& operator[](int32 Index)
    {
        CheckIndex(Index);
        return Elements[static_cast<std::size_t>(Index)];
    }

    /** The element at Index. Checks that Index is valid */
    [[nodiscard]] const ElementType& operator[](int32 Index) const
    {
        CheckIndex(Index);
        return Elements[static_cast<std::size_t>(Index)];
    }

    /** The first element. Checks that the array is not empty */
    [[nodiscard]] ElementType& First()
    {
        CheckNotEmpty();
        return Elements.front();
    }

    /** The first element. Checks that the array is not empty */
    [[nodiscard]] const ElementType& First() const
    {
        CheckNotEmpty();
        return Elements.front();
    }

    /** The last element. Checks that the array is not empty */
    [[nodiscard]] ElementType& Last()
    {
        CheckNotEmpty();
        return Elements.back();
    }

    /** The last element. Checks that the array is not empty */
    [[nodiscard]] const ElementType& Last() const
    {
        CheckNotEmpty();
        return Elements.back();
    }

    /** Pointer to the first element; null when the array is empty */
    [[nodiscard]] ElementType* GetData() { return Elements.data(); }

    /** Pointer to the first element; null when the array is empty */
    [[nodiscard]] const ElementType* GetData() const { return Elements.data(); }

    /** Adds Item at the end and returns its index */
    int32 Add(const ElementType& Item)
    {
        Elements.push_back(Item);
        return Num() - 1;
    }

    /** Adds Item at the end and returns its index */
    int32 Add(ElementType&& Item)
    {
        Elements.push_back(MoveTemp(Item));
        return Num() - 1;
    }

    /** Builds a new element at the end from Arguments and returns it */
    template <typename... ArgTypes>
    ElementType& Emplace(ArgTypes&&... Arguments)
    {
        return Elements.emplace_back(Forward<ArgTypes>(Arguments)...);
    }

    /** Adds Item unless an equal element exists. Returns the index of Item either way */
    int32 AddUnique(const ElementType& Item)
    {
        const int32 Existing = Find(Item);
        return Existing != IndexNone ? Existing : Add(Item);
    }

    /** Adds every element of Other at the end */
    void Append(const TArray& Other)
    {
        Elements.insert(Elements.end(), Other.Elements.begin(), Other.Elements.end());
    }

    /** Adds the Count elements that start at Items at the end */
    void Append(const ElementType* Items, int32 Count)
    {
        Elements.insert(Elements.end(), Items, Items + Count);
    }

    /** Moves every element of Other to the end, and leaves Other empty */
    void Append(TArray&& Other)
    {
        Elements.insert(Elements.end(), std::make_move_iterator(Other.Elements.begin()),
            std::make_move_iterator(Other.Elements.end()));
        Other.Clear();
    }

    /** Inserts Item so that it ends up at Index. Index may equal Num() */
    void Insert(const ElementType& Item, int32 Index)
    {
        CheckInsertIndex(Index);
        Elements.insert(Elements.begin() + Index, Item);
    }

    /** Inserts Item so that it ends up at Index. Index may equal Num() */
    void Insert(ElementType&& Item, int32 Index)
    {
        CheckInsertIndex(Index);
        Elements.insert(Elements.begin() + Index, MoveTemp(Item));
    }

    /** Removes the element at Index and keeps the order of the others */
    void RemoveAt(int32 Index)
    {
        CheckIndex(Index);
        Elements.erase(Elements.begin() + Index);
    }

    /** Removes the element at Index by swapping in the last one */
    void RemoveAtSwap(int32 Index)
    {
        CheckIndex(Index);
        if (Index != Num() - 1)
        {
            Elements[static_cast<std::size_t>(Index)] = MoveTemp(Elements.back());
        }
        Elements.pop_back();
    }

    /** Removes every element equal to Item, and returns how many were removed */
    int32 Remove(TKeyViewOf<ElementType> Item)
    {
        return static_cast<int32>(std::erase(Elements, Item));
    }

    /** Removes every element for which Predicate(Element) is true, and returns how many were removed */
    template <typename PredicateType>
    int32 RemoveAll(PredicateType Predicate)
    {
        return static_cast<int32>(std::erase_if(Elements, Predicate));
    }

    /** Removes the last element and returns it. Checks that the array is not empty */
    ElementType Pop()
    {
        CheckNotEmpty();
        ElementType Item = MoveTemp(Elements.back());
        Elements.pop_back();
        return Item;
    }

    /** Index of the first element equal to Item, or IndexNone */
    [[nodiscard]] int32 Find(TKeyViewOf<ElementType> Item) const
    {
        const ConstIterator Found = std::find(Elements.begin(), Elements.end(), Item);
        return Found == Elements.end() ? IndexNone : static_cast<int32>(Found - Elements.begin());
    }

    /** Index of the first element for which Predicate(Element) is true, or IndexNone */
    template <typename PredicateType>
    [[nodiscard]] int32 IndexOfByPredicate(PredicateType Predicate) const
    {
        const ConstIterator Found = std::find_if(Elements.begin(), Elements.end(), Predicate);
        return Found == Elements.end() ? IndexNone : static_cast<int32>(Found - Elements.begin());
    }

    /** The first element for which Predicate(Element) is true, or null */
    template <typename PredicateType>
    [[nodiscard]] ElementType* FindByPredicate(PredicateType Predicate)
    {
        const int32 Index = IndexOfByPredicate(Predicate);
        return Index == IndexNone ? nullptr : &Elements[static_cast<std::size_t>(Index)];
    }

    /** The first element for which Predicate(Element) is true, or null */
    template <typename PredicateType>
    [[nodiscard]] const ElementType* FindByPredicate(PredicateType Predicate) const
    {
        const int32 Index = IndexOfByPredicate(Predicate);
        return Index == IndexNone ? nullptr : &Elements[static_cast<std::size_t>(Index)];
    }

    /** True when an element equals Item */
    [[nodiscard]] bool Contains(TKeyViewOf<ElementType> Item) const { return Find(Item) != IndexNone; }

    /** True when Predicate(Element) is true for an element */
    template <typename PredicateType>
    [[nodiscard]] bool ContainsByPredicate(PredicateType Predicate) const
    {
        return IndexOfByPredicate(Predicate) != IndexNone;
    }

    /** Sorts from smallest to largest with operator< */
    void Sort() { std::sort(Elements.begin(), Elements.end()); }

    /** Sorts so that Less(A, B) is true when A comes before B */
    template <typename LessType>
    void Sort(LessType Less)
    {
        std::sort(Elements.begin(), Elements.end(), Less);
    }

    /** Sorts like Sort, and keeps the original order of elements that compare equal */
    template <typename LessType>
    void StableSort(LessType Less)
    {
        std::stable_sort(Elements.begin(), Elements.end(), Less);
    }

    /** Sorts by Less, then keeps one of each run of equal elements */
    template <typename LessType>
    void SortUnique(LessType Less)
        requires std::equality_comparable<ElementType>
    {
        std::sort(Elements.begin(), Elements.end(), Less);
        Elements.erase(std::unique(Elements.begin(), Elements.end()), Elements.end());
    }

    /** Reorders First to End so Nth holds what a sort by Less would put there */
    template <typename LessType>
    void SelectNth(int32 First, int32 Nth, int32 End, LessType Less)
    {
        std::nth_element(Elements.begin() + First, Elements.begin() + Nth, Elements.begin() + End, Less);
    }

    /** True when both arrays hold equal elements in the same order */
    [[nodiscard]] bool operator==(const TArray& Other) const
        requires std::equality_comparable<ElementType>
    {
        return Elements == Other.Elements;
    }

    /** The first element, for range-based for loops */
    [[nodiscard]] Iterator begin() { return Elements.begin(); }

    /** One past the last element, for range-based for loops */
    [[nodiscard]] Iterator end() { return Elements.end(); }

    /** The first element, for range-based for loops */
    [[nodiscard]] ConstIterator begin() const { return Elements.begin(); }

    /** One past the last element, for range-based for loops */
    [[nodiscard]] ConstIterator end() const { return Elements.end(); }

private:
    /** Checks that Index refers to an element */
    void CheckIndex(int32 Index) const
    {
        ENGINE_CHECKF(IsValidIndex(Index), "Array index {} is out of range (Num {}).", Index, Num());
    }

    /** Checks that Index is a valid insert position, from 0 to Num() */
    void CheckInsertIndex(int32 Index) const
    {
        ENGINE_CHECKF(Index >= 0 && Index <= Num(), "Insert index {} is out of range (Num {}).", Index, Num());
    }

    /** Checks that the array has an element */
    void CheckNotEmpty() const
    {
        ENGINE_CHECKF(!IsEmpty(), "The array is empty.");
    }

private: // Variables
    /** The elements, in order */
    std::vector<ElementType> Elements;
};

// Whether a value type is a TArray, and of what
template <typename ValueType>
struct TListOf
{
    static constexpr bool bList = false;
};

template <typename InElementType>
struct TListOf<TArray<InElementType>>
{
    static constexpr bool bList = true;
    using ElementType = InElementType;
};
