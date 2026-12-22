#include "Modules/MRegistries.h"

#include "Commands/MCommands.h"
#include "Modules/MKindRegistry.h"
#include "Settings/MSettings.h"

MRegistries::MRegistries()
{
    AddRegistry<MCommands>();
    AddRegistry<MSettings>();
    AddRegistry<MKindRegistry>();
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

    // What the program adds as it runs, such as a tool's commands, is the program's
    RegisteringModule = "Program";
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
