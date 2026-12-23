#include "GameUI/MWidgetTypes.h"

void MWidgetTypes::Add(FStringView Name, FWidgetObject (*Make)())
{
    const FWidgetType* const Found = FindType(Name);
    const FName Key = FName::FromRuntime(Name);
    CheckRegister(Key, Found != nullptr ? &Key : nullptr, Found != nullptr ? FStringView(Found->Module) : FStringView());
    Types.Add(FWidgetType(FString(Name), FString(GetRegisteringModule()), Make));
}

const MWidgetTypes::FWidgetType* MWidgetTypes::FindType(FStringView Name) const
{
    return Types.FindByPredicate([Name](const FWidgetType& Type)
    {
        return Type.Name == Name;
    });
}

TArray<FString> MWidgetTypes::GetNames() const
{
    TArray<FString> Names;
    for (const FWidgetType& Type : Types)
    {
        Names.Add(Type.Name);
    }
    return Names;
}

FWidgetObject MWidgetTypes::Make(FStringView Name) const
{
    const FWidgetType* const Type = FindType(Name);
    return Type != nullptr ? Type->Make() : FWidgetObject();
}
