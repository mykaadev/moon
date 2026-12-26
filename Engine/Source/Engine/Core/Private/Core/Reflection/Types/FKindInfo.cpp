#include "Core/Reflection/Types/FKindInfo.h"

const FKindEntry* FKindInfo::Find(FStringView Name) const
{
    // A name of today wins over one that another type had before
    for (const FKindEntry& Entry : Entries)
    {
        if (Entry.Name.Equals(Name, ECaseSensitivity::Insensitive))
        {
            return &Entry;
        }
    }
    for (const FKindEntry& Entry : Entries)
    {
        for (const FString& OldName : Entry.OldNames)
        {
            if (OldName.Equals(Name, ECaseSensitivity::Insensitive))
            {
                return &Entry;
            }
        }
    }
    return nullptr;
}

const FKindEntry* FKindInfo::FindByStruct(const FStructInfo& Struct) const
{
    return Entries.FindByPredicate([&Struct](const FKindEntry& Entry)
    {
        return Entry.Type->Struct == &Struct;
    });
}

void FKindInfo::Add(FKindEntry Entry)
{
    FKindEntry* const Found = const_cast<FKindEntry*>(FindByStruct(*Entry.Type->Struct));
    if (Found == nullptr)
    {
        Entries.Add(MoveTemp(Entry));
    }
    ++(Found != nullptr ? *Found : Entries.Last()).Uses;
}

void FKindInfo::Remove(const FStructInfo& Struct)
{
    FKindEntry* const Found = const_cast<FKindEntry*>(FindByStruct(Struct));
    if (Found != nullptr && --Found->Uses == 0)
    {
        Entries.RemoveAt(static_cast<int32>(Found - Entries.GetData()));
    }
}
