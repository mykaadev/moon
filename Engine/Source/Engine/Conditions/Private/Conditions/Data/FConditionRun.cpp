#include "Conditions/Data/FConditionRun.h"

#include "Conditions/MKnownEntities.h"
#include "World/MWorld.h"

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

MEntity FConditionRun::FindEntity(FStringView Name) const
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
    const MEntity Child = Entity.IsValid() ? Entity.FindChild(Name) : MEntity();
    MWorld* const Searched = World != nullptr ? World : Entity.IsValid() ? Entity.GetWorld() : nullptr;
    if (Child.IsValid() || Searched == nullptr)
    {
        return Child;
    }
    return Known != nullptr ? Known->Find(*Searched, Name) : Searched->FindEntity(Name);
}
