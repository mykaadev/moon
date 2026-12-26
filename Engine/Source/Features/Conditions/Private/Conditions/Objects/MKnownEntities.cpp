#include "Conditions/Objects/MKnownEntities.h"

#include "World/Objects/MWorld.h"

FEntity MKnownEntities::Find(MWorld& World, FStringView Name)
{
    FKnown* Found = Known.FindByPredicate([Name](const FKnown& Each) { return Each.Name == Name; });
    if (Found == nullptr)
    {
        Found = &Known.Emplace();
        Found->Name = FString(Name);
    }
    else if (Found->bNone ? Found->Changes == World.GetNameChanges() : Found->Entity.IsValid() && Found->Entity.GetName() == Name)
    {
        return Found->Entity;
    }
    Found->Entity = World.FindEntity(Name);
    Found->bNone = !Found->Entity.IsValid();
    Found->Changes = World.GetNameChanges();
    return Found->Entity;
}
