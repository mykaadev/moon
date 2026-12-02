#pragma once

#include "Misc/Library/FCheck.h"
#include "Templates/Utility.h"

#include <functional>
#include <type_traits>

template <typename SignatureType>
class TFunction;

// Holds any callable with a matching signature: a lambda, a free function, or an object
// with operator(). Copyable
//
//     TFunction<int32(int32, int32)> Add = [](int32 A, int32 B) { return A + B; };
//     int32 Sum = Add(2, 3);
//
// Calling an empty TFunction is a checked error. Test with IsSet() first when it can be
// empty
template <typename ReturnType, typename... ParamTypes>
class TFunction<ReturnType(ParamTypes...)> final
{
public: // Functions
    /** Constructor */
    TFunction() = default;

    /** Constructor */
    TFunction(decltype(nullptr))
    {
    }

    /** Constructor. Stores a copy of Functor */
    template <typename FunctorType>
        requires(!std::is_same_v<std::remove_cvref_t<FunctorType>, TFunction>
            && std::is_invocable_r_v<ReturnType, FunctorType&, ParamTypes...>)
    TFunction(FunctorType&& Functor)
        : Callable(Forward<FunctorType>(Functor))
    {
    }

    /** Calls the stored callable. Checks that one is set */
    ReturnType operator()(ParamTypes... Parameters) const
    {
        ENGINE_CHECKF(IsSet(), "An empty TFunction was called.");
        return Callable(Forward<ParamTypes>(Parameters)...);
    }

    /** True when a callable is stored */
    [[nodiscard]] bool IsSet() const { return static_cast<bool>(Callable); }

    /** True when a callable is stored */
    explicit operator bool() const { return IsSet(); }

    /** Removes the stored callable */
    void Reset() { Callable = nullptr; }

private: // Variables
    /** The stored callable */
    std::function<ReturnType(ParamTypes...)> Callable;
};
