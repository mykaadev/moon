#include "Conditions/Types/FConditionRun.h"

#include "Conditions/Objects/MKnownEntities.h"
#include "World/Objects/MWorld.h"

const FNamedValue* FConditionRun::FindValue(FStringView Name) const
{
    for (const FNamedValue& Value : Values)
    {
        if (Value.Name == Name)
        {
            return &Value;
        }
    }
    return nullptr;
}

FEntity FConditionRun::FindEntity(FStringView Name) const
{
    if (Name.IsEmpty())
    {
        return Entity;
    }
    for (const FNamedEntity& Role : Roles)
    {
        if (Role.Name == Name)
        {
            return Role.Entity;
        }
    }
    const FEntity Child = Entity.IsValid() ? Entity.FindChild(Name) : FEntity();
    MWorld* const Searched = World != nullptr ? World : Entity.IsValid() ? Entity.GetWorld() : nullptr;
    if (Child.IsValid() || Searched == nullptr)
    {
        return Child;
    }
    return Known != nullptr ? Known->Find(*Searched, Name) : Searched->FindEntity(Name);
}
