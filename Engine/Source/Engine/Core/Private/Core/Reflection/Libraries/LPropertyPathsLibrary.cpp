#include "Core/Reflection/Libraries/LPropertyPathsLibrary.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Reflection/Types/FAnyValue.h"

TResult<FPropertyTarget> LPropertyPathsLibrary::Find(const FStructInfo& Struct, void* Object, FStringView Path)
{
    // Each name is a property, with a bracketed index for lists
    const TArray<FString> Names = FString(Path).Split(".");
    FPropertyTarget Target;
    Target.Owner = &Struct;
    Target.Object = Object;
    for (int32 Index = 0; Index < Names.Num(); ++Index)
    {
        FStringView Name = Names[Index].View();
        TOptional<int32> Element;
        if (const int32 Bracket = Name.FindChar('['); Bracket != IndexNone && Name.EndsWith("]"))
        {
            const TOptional<int64> Number = Name.Mid(Bracket + 1, Name.Len() - Bracket - 2).ToInt64();
            if (!Number.IsSet() || Number.GetValue() < 0)
            {
                return MakeError("'{}' must give an element's number in brackets, such as Meshes[0].", Name);
            }
            Element = static_cast<int32>(Number.GetValue());
            Name = Name.Left(Bracket);
        }
        Target.Property = LReflectionLibrary::FindProperty(*Target.Owner, Name);
        if (Target.Property == nullptr)
        {
            return MakeError("{} has no property named '{}'.", Target.Owner->DisplayName, Name);
        }
        if (Element.IsSet())
        {
            ENGINE_RETURN_IF_ERROR(EnterElement(Target, Name, Element.GetValue()));
        }
        if (Index + 1 < Names.Num())
        {
            ENGINE_RETURN_IF_ERROR(EnterProperty(Target, Name));
        }
    }
    return Target;
}

TResult<void> LPropertyPathsLibrary::EnterProperty(FPropertyTarget& Target, FStringView Name)
{
    void* const Value = Target.Property->GetAddress(Target.Object);
    if (Target.Property->Type == EPropertyType::Struct)
    {
        Target.Object = Value;
        Target.Owner = Target.Property->Struct;
        return {};
    }
    if (Target.Property->Type != EPropertyType::AnyOf)
    {
        return MakeError("{} holds no properties of its own.", Name);
    }
    FAnyValue& Any = *static_cast<FAnyValue*>(Value);
    if (!Any.IsSet())
    {
        return MakeError("{} holds nothing. Give it a type first, such as {{ Type = \"Name\" }}.", Name);
    }
    Target.Object = Any.GetAddress();
    Target.Owner = Any.GetStruct();
    return {};
}

TResult<void> LPropertyPathsLibrary::EnterElement(FPropertyTarget& Target, FStringView Name, int32 Element)
{
    const FListInfo* const List = Target.Property->List;
    void* const Value = Target.Property->GetAddress(Target.Object);
    if (List == nullptr)
    {
        return MakeError("{} is not a list, so it has no elements.", Name);
    }
    if (Element >= List->GetNum(Value))
    {
        return MakeError("{} has {} elements, so it has no element {}.", Name, List->GetNum(Value), Element);
    }
    Target.Property = &List->Element;
    Target.Object = List->GetElement(Value, Element);
    Target.Owner = nullptr;
    return {};
}
