#include "Commands/MFreeNames.h"

#include "Commands/Data/FNumberedName.h"
#include "Components/Data/Components.h"
#include "World/MWorld.h"

MFreeNames::MFreeNames(MWorld& World)
{
    World.Each<FNameComponent>([this](MEntity, const FNameComponent& Name)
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
        FTakenNumbers& Taken = TakenNumbers.FindOrAdd(FString(Parts.Stem));
        int32 First = Parts.Number + 1;
        int32 Number = First;
        do
        {
            if (Number >= Taken.First && Number <= Taken.Last)
            {
                Number = Taken.Last + 1;
            }
            Name = FString::Format("{} {}", Parts.Stem, Number);
            ++Number;
        } while (Uses.FindRef(Name) > 0);

        // All from First on are taken now, and those known before when they touch
        if (First > Taken.First && First <= Taken.Last + 1)
        {
            First = Taken.First;
        }
        Taken.First = First;
        Taken.Last = Number - 1;
    }
    ++Uses.FindOrAdd(Name);
    return Name;
}

void MFreeNames::Rename(MEntity Entity)
{
    const FString Own(Entity.GetName());
    int32& Count = Uses.FindOrAdd(Own);
    if (Count > 1)
    {
        --Count;
        Entity.SetName(Take(Own));
    }
}
