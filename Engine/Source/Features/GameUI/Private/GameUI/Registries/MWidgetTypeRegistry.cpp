#include "GameUI/Registries/MWidgetTypeRegistry.h"

void MWidgetTypeRegistry::Add(const FStructInfo& Struct, FWidgetObject (*Make)())
{
    const FString Name = MComponentRegistry::GetKey(Struct);
    const FWidgetType* const Found = FindType(Name);
    const FName Key = FName::FromRuntime(Name);
    CheckRegister(Key, Found != nullptr ? &Key : nullptr, Found != nullptr ? FStringView(Found->Module) : FStringView());
    Types.Add(FWidgetType(Name, FString(GetRegisteringModule()), &Struct, Make));
}

const MWidgetTypeRegistry::FWidgetType* MWidgetTypeRegistry::FindType(FStringView Name) const
{
    return Types.FindByPredicate([Name](const FWidgetType& Type)
    {
        return Type.Name == Name;
    });
}

TArray<FString> MWidgetTypeRegistry::GetNames() const
{
    TArray<FString> Names;
    for (const FWidgetType& Type : Types)
    {
        Names.Add(Type.Name);
    }
    return Names;
}

FWidgetObject MWidgetTypeRegistry::Make(FStringView Name) const
{
    const FWidgetType* const Type = FindType(Name);
    return Type != nullptr ? Type->Make() : FWidgetObject();
}

const FStructInfo* MWidgetTypeRegistry::FindStruct(FStringView Name) const
{
    const FWidgetType* const Type = FindType(Name);
    return Type != nullptr ? Type->Struct : nullptr;
}

TArray<const FStructInfo*> MWidgetTypeRegistry::GetStructs() const
{
    TArray<const FStructInfo*> Structs;
    for (const FWidgetType& Type : Types)
    {
        Structs.Add(Type.Struct);
    }
    return Structs;
}
