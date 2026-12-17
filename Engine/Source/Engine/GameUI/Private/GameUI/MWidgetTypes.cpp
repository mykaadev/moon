#include "GameUI/MWidgetTypes.h"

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
    const FWidgetType* const Type = Types.FindByPredicate([Name](const FWidgetType& Entry)
    {
        return Entry.Name == Name;
    });
    return Type != nullptr ? Type->Make() : FWidgetObject();
}
