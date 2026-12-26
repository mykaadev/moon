#include "Core/Reflection/Libraries/LPropertyIdsLibrary.h"

#include "Core/Misc/Types/FGuid.h"
#include "Core/Reflection/Types/FAnyValue.h"

FString LPropertyIdsLibrary::Make()
{
    return FString::Format("{:08x}", FGuid::NewGuid().A);
}

void LPropertyIdsLibrary::Fill(const FStructInfo& Struct, void* Object)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        void* const Value = Property.GetAddress(Object);
        if (Property.bAutoId && Property.Type == EPropertyType::String)
        {
            FString& Id = *static_cast<FString*>(Value);
            Id = Id.IsEmpty() ? Make() : Id;
            continue;
        }
        FillValue(Property, Value);
    }
}

void LPropertyIdsLibrary::FillValue(const FPropertyInfo& Property, void* Value)
{
    if (Property.Type == EPropertyType::Struct)
    {
        Fill(*Property.Struct, Value);
    }
    else if (Property.Type == EPropertyType::AnyOf)
    {
        FAnyValue& Any = *static_cast<FAnyValue*>(Value);
        if (Any.IsSet())
        {
            Fill(*Any.GetStruct(), Any.GetAddress());
        }
    }
    else if (Property.List != nullptr)
    {
        SeparateElements(*Property.List, Value);
        for (int32 Index = 0; Index < Property.List->GetNum(Value); ++Index)
        {
            FillValue(Property.List->Element, Property.List->GetElement(Value, Index));
        }
    }
}

void LPropertyIdsLibrary::SeparateElements(const FListInfo& Info, void* List)
{
    if (Info.Element.Type != EPropertyType::Struct)
    {
        return;
    }
    for (const FPropertyInfo& Property : Info.Element.Struct->Properties)
    {
        if (!Property.bAutoId || Property.Type != EPropertyType::String)
        {
            continue;
        }
        TMap<FString, bool> Taken;
        for (int32 Index = 0; Index < Info.GetNum(List); ++Index)
        {
            FString& Id = *static_cast<FString*>(Property.GetAddress(Info.GetElement(List, Index)));
            if (!Id.IsEmpty() && Taken.Contains(Id))
            {
                Id = Make();
            }
            Taken.Add(Id, true);
        }
    }
}
