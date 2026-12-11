#pragma once

#include "CoreTypes.h"

#include <cstddef>
#include <type_traits>

/**
 * Marks a value as movable: the receiver may take its contents and leave it empty
 *
 *     TArray<FString> Names = MoveTemp(OtherNames);
 */
template <typename ValueType>
[[nodiscard]] constexpr std::remove_reference_t<ValueType>&& MoveTemp(ValueType&& Value) noexcept
{
    return static_cast<std::remove_reference_t<ValueType>&&>(Value);
}

/** Passes on an argument with the value category it arrived with, inside templates that take `ArgTypes&&... Arguments` */
template <typename ValueType>
[[nodiscard]] constexpr ValueType&& Forward(std::remove_reference_t<ValueType>& Value) noexcept
{
    return static_cast<ValueType&&>(Value);
}

/** Passes on a temporary argument as a temporary */
template <typename ValueType>
[[nodiscard]] constexpr ValueType&& Forward(std::remove_reference_t<ValueType>&& Value) noexcept
{
    static_assert(!std::is_lvalue_reference_v<ValueType>, "Forward cannot turn a temporary into a reference.");
    return static_cast<ValueType&&>(Value);
}

/** Exchanges the contents of A and B */
template <typename ValueType>
constexpr void Swap(ValueType& A, ValueType& B)
{
    ValueType Temporary = MoveTemp(A);
    A = MoveTemp(B);
    B = MoveTemp(Temporary);
}

/** ValueType without its reference, const and volatile: the plain type a forwarded argument holds */
template <typename ValueType>
using TRemoveCVRef = std::remove_cvref_t<ValueType>;

/** True when ValueType is const, such as a read-only object a container holds */
template <typename ValueType>
inline constexpr bool TIsConst = std::is_const_v<ValueType>;

/**
 * The number of elements in a built-in array, such as a table with one entry for each value of an enum
 *
 *     static constexpr FStringView Names[] = {"Left", "Right"};
 *     static_assert(GetArrayCount(Names) == static_cast<int32>(ESide::Count));
 */
template <typename ElementType, std::size_t Count>
[[nodiscard]] constexpr int32 GetArrayCount(const ElementType (&)[Count])
{
    return static_cast<int32>(Count);
}

/** True when DerivedType is BaseType or a class derived from it, for the checks of templates that take a kind of class */
template <typename DerivedType, typename BaseType>
inline constexpr bool TIsDerivedFrom = std::is_base_of_v<BaseType, DerivedType>;

/** True when ValueType is an aggregate: a struct with public members and no constructors, made with braces */
template <typename ValueType>
inline constexpr bool TIsAggregate = std::is_aggregate_v<ValueType>;

/** True when ValueType has standard layout, so a pointer to it is a pointer to its first member */
template <typename ValueType>
inline constexpr bool TIsStandardLayout = std::is_standard_layout_v<ValueType>;
