#include "World/Types/FEntitySearch.h"

#include "World/Objects/MKnownEntities.h"
#include "World/Objects/MWorld.h"

FEntity FEntitySearch::FindEntity(FStringView Name) const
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
    MWorld* const Searched = FindWorld();
    if (Child.IsValid() || Searched == nullptr)
    {
        return Child;
    }
    return Known != nullptr ? Known->Find(*Searched, Name) : Searched->FindEntity(Name);
}
