#pragma once

#include "Core/Types/CoreTypes.h"

#include <type_traits>
#include <utility>

// A list of types, such as the member types of a struct
template <typename... Types>
struct TTypeList final
{
    static constexpr size_t Num = sizeof...(Types);
};

// The member types of Type in order; its members must be public and in one class
template <typename Type>
using TMemberTypes = decltype([](Type& Value)
{
    auto& [... Members] = Value;
    return TTypeList<std::remove_cvref_t<decltype(Members)>...>();
}(std::declval<Type&>()));
