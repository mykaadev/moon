#pragma once

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Reflection/Types/FAnyValue.h"

// One value of any type of a kind, or nothing: the types that modules registered for the struct BaseType
template <typename BaseType>
class TAnyOf final : public FAnyValue
{
public: // Functions
    /** Holds nothing */
    TAnyOf() = default;

    /** Holds Value */
    template <typename Type>
        requires(TIsDerivedFrom<Type, BaseType> && !std::is_same_v<Type, BaseType>)
    TAnyOf(Type Value)
    {
        (void)Set<Type>(MoveTemp(Value));
    }

    /** Holds Value from now on, and gives it back to be changed */
    template <typename Type>
        requires(TIsDerivedFrom<Type, BaseType> && !std::is_same_v<Type, BaseType>)
    Type& Set(Type Value = Type())
    {
        Type* const NewObject = new Type(MoveTemp(Value));
        SetObject(LReflectionLibrary::GetKindType<BaseType, Type>(), NewObject);
        return *NewObject;
    }

    /** The value when it is of exactly the type Type, or null */
    template <typename Type>
        requires TIsDerivedFrom<Type, BaseType>
    [[nodiscard]] Type* Find()
    {
        return GetStruct() == &LReflectionLibrary::GetStruct<Type>() ? static_cast<Type*>(GetAddress()) : nullptr;
    }

    /** The value when it is of exactly the type Type, or null */
    template <typename Type>
        requires TIsDerivedFrom<Type, BaseType>
    [[nodiscard]] const Type* Find() const
    {
        return const_cast<TAnyOf*>(this)->template Find<Type>();
    }

    /** The value as the base struct of the kind, or null */
    [[nodiscard]] BaseType* Get()
    {
        return IsSet() ? static_cast<BaseType*>(GetType()->GetBase(GetAddress())) : nullptr;
    }

    /** The value as the base struct of the kind, or null */
    [[nodiscard]] const BaseType* Get() const { return const_cast<TAnyOf*>(this)->Get(); }
};

template <typename BaseType>
struct TPropertyType<TAnyOf<BaseType>>
{
    static constexpr EPropertyType Type = EPropertyType::AnyOf;

    /** The kind whose types it can hold */
    [[nodiscard]] static const FKindInfo& GetKind() { return LReflectionLibrary::GetKind<BaseType>(); }
};
