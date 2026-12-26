#include "Authoring/Texts/Libraries/LDefaultTextsLibrary.h"

#include "Core/Reflection/Types/FAnyValue.h"
#include "World/Registries/MComponentRegistry.h"

FFoundTexts LDefaultTextsLibrary::Find(TArray<const FStructInfo*>& Types)
{
    // Types grows while it is walked
    FFoundTexts Found;
    for (int32 Index = 0; Index < Types.Num(); ++Index)
    {
        const FStructInfo& Struct = *Types[Index];
        AddObject(Found, Types, Struct, Struct.Defaults, MComponentRegistry::GetKey(Struct));
    }
    return Found;
}

void LDefaultTextsLibrary::AddObject(FFoundTexts& Found, TArray<const FStructInfo*>& Types, const FStructInfo& Struct, const void* Object, const FString& Path)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        AddValue(Found, Types, Property, Property.GetAddress(const_cast<void*>(Object)), FString::Format("{}.{}", Path, Property.Name));
    }
}

void LDefaultTextsLibrary::AddValue(FFoundTexts& Found, TArray<const FStructInfo*>& Types, const FPropertyInfo& Property, const void* Value, const FString& Path)
{
    switch (Property.Type)
    {
    case EPropertyType::String:
        if (const FString& Words = *static_cast<const FString*>(Value); !Property.LocalizedCategory.IsEmpty() && !Words.IsEmpty())
        {
            FTextPlace Place;
            Place.Property = Path;
            Found.Texts.Add(FFoundText(FString(), Property.LocalizedCategory, Words, MoveTemp(Place)));
        }
        break;
    case EPropertyType::Struct:
        AddObject(Found, Types, *Property.Struct, Value, Path);
        break;
    case EPropertyType::List:
        // A new element has the defaults of its own type
        if (Property.List->Element.Type == EPropertyType::Struct)
        {
            Types.AddUnique(Property.List->Element.Struct);
        }
        else if (Property.List->Element.Type == EPropertyType::AnyOf)
        {
            for (const FKindEntry& Entry : Property.List->Element.Kind->GetEntries())
            {
                Types.AddUnique(Entry.Type->Struct);
            }
        }
        for (int32 Index = 0; Index < Property.List->GetNum(Value); ++Index)
        {
            const void* const Element = Property.List->GetElement(const_cast<void*>(Value), Index);
            AddValue(Found, Types, Property.List->Element, Element, FString::Format("{}[{}]", Path, Index));
        }
        break;
    case EPropertyType::AnyOf:
        for (const FKindEntry& Entry : Property.Kind->GetEntries())
        {
            Types.AddUnique(Entry.Type->Struct);
        }
        if (const FAnyValue& Any = *static_cast<const FAnyValue*>(Value); Any.IsSet())
        {
            AddObject(Found, Types, *Any.GetStruct(), Any.GetAddress(), Path);
        }
        break;
    default:
        break;
    }
}
