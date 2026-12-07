#pragma once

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

/** True when DerivedType is BaseType or a class derived from it, for the checks of templates that take a kind of class */
template <typename DerivedType, typename BaseType>
inline constexpr bool TIsDerivedFrom = std::is_base_of_v<BaseType, DerivedType>;
