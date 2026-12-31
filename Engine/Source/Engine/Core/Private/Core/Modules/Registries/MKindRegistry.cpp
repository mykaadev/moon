#include "Core/Modules/Registries/MKindRegistry.h"

MKindRegistry::~MKindRegistry()
{
    for (const FAdded& Each : Added)
    {
        Each.Kind->Remove(*Each.Struct);
    }
}

TArray<const FStructInfo*> MKindRegistry::GetStructs() const
{
    TArray<const FStructInfo*> Structs;
    for (const FAdded& Each : Added)
    {
        Structs.Add(Each.Struct);
    }
    return Structs;
}

void MKindRegistry::Add(FKindInfo& Kind, const FKindType& Type, FName Name, const TArray<FName>& OldNames)
{
    ENGINE_CHECKF(LReflectionLibrary::FindProperty(*Type.Struct, FKindEntry::TypeKey) == nullptr,
        "{} has a property named '{}', which files use for the name of the type. Give the property another name.",
        Type.Struct->Name, FKindEntry::TypeKey);
    ENGINE_CHECKF(!Added.ContainsByPredicate([&Kind, &Type](const FAdded& Each)
    {
        return Each.Kind == &Kind && Each.Struct == Type.Struct;
    }), "{} is in its kind already. The build adds the types of an MSTRUCT(Kind) by itself, so take its Register call out.", Type.Struct->Name);
    const FPropertyInfo* const Shown = LReflectionLibrary::FindProperty(*Type.Struct, Type.Struct->Shows);
    ENGINE_CHECKF(Type.Struct->Shows.IsEmpty() || (Shown != nullptr && Shown->Type == EPropertyType::AnyOf),
        "{} says Shows(\"{}\"), which must be the name of a TAnyOf that it holds.", Type.Struct->Name, Type.Struct->Shows);
    CheckName(Kind, Name);
    FKindEntry Entry;
    Entry.Name = FString(Name.GetText());
    Entry.Type = &Type;
    FAdded New;
    New.Kind = &Kind;
    New.Struct = Type.Struct;
    New.Names.Add(Entry.Name);
    for (const FName OldName : OldNames)
    {
        CheckName(Kind, OldName);
        Entry.OldNames.Add(FString(OldName.GetText()));
        New.Names.Add(Entry.OldNames.Last());
    }
    New.Module = FString(GetRegisteringModule());
    Added.Add(MoveTemp(New));
    Kind.Add(MoveTemp(Entry));
}

void MKindRegistry::CheckName(const FKindInfo& Kind, FName Name) const
{
    for (const FAdded& Each : Added)
    {
        for (const FString& Taken : Each.Names)
        {
            const FName TakenName = FName::FromRuntime(Taken);
            if (Each.Kind == &Kind && TakenName == Name)
            {
                CheckRegister(Name, &TakenName, Each.Module);
            }
        }
    }
    CheckRegister(Name, nullptr, FStringView());
}
