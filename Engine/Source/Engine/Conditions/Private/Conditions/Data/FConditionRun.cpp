#include "Conditions/Data/FConditionRun.h"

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
    if (Name.IsEmpty() || !Entity.IsValid())
    {
        return Entity;
    }
    const MEntity Child = Entity.FindChild(Name);
    return Child.IsValid() ? Child : Entity.GetWorld()->FindEntity(Name);
}
