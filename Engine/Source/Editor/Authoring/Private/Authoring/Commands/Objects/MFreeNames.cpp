#include "Authoring/Commands/Objects/MFreeNames.h"

#include "Authoring/Commands/Types/FNumberedName.h"
#include "World/Components/CNameComponent.h"
#include "World/Objects/MWorld.h"

MFreeNames::MFreeNames(MWorld& World)
{
    World.Each<CNameComponent>([this](FEntity, const CNameComponent& Name)
    {
        ++Uses.FindOrAdd(Name.Name);
    });
}

FString MFreeNames::Take(FStringView Base)
{
    FString Name(Base);
    if (Uses.FindRef(Name) > 0)
    {
        const FNumberedName Parts(Base, ' ');
        const auto GetName = [&Parts](int32 Number)
        {
            return FString::Format("{} {}", Parts.Stem, Number);
        };
        Name = GetName(TakenNumbers.FindOrAdd(FString(Parts.Stem)).Take(Parts.Number + 1, [this, &GetName](int32 Number)
        {
            return Uses.FindRef(GetName(Number)) > 0;
        }));
    }
    ++Uses.FindOrAdd(Name);
    return Name;
}

void MFreeNames::Rename(FEntity Entity)
{
    const FString Own(Entity.GetName());
    int32& Count = Uses.FindOrAdd(Own);
    if (Count > 1)
    {
        --Count;
        Entity.SetName(Take(Own));
    }
}
