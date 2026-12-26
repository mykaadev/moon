#pragma once

#include "Core/Misc/Libraries/LCheckLibrary.h"
#include "Core/Templates/Types/Utility.h"

#include <functional>
#include <type_traits>

template <typename SignatureType>
class TFunction;

// Holds any callable with a matching signature; calling an empty one is a checked error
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
