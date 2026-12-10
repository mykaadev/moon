#include "Modules/MRegistries.h"

#include "Commands/MCommands.h"

MRegistries::MRegistries()
{
    Add<MCommands>();
}

MRegistries::~MRegistries()
{
    // A registry made later may refer to an earlier one, so it goes first
    while (!Entries.IsEmpty())
    {
        Entries.RemoveAt(Entries.Num() - 1);
    }
}

void MRegistries::ValidateAndFreeze()
{
    for (const FEntry& Entry : Entries)
    {
        Entry.Registry->Validate(*this);
    }
    bFrozen = true;
}

MRegistry* MRegistries::FindRegistry(const void* Key) const
{
    for (const FEntry& Entry : Entries)
    {
        if (Entry.Key == Key)
        {
            return Entry.Registry.Get();
        }
    }
    return nullptr;
}
