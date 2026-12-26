#include "Authoring/Commands/Libraries/LSavedValuesLibrary.h"

#include "Core/Reflection/Types/FKindInfo.h"
#include "Core/Toml/Types/FTomlNode.h"
#include "World/Registries/MComponentRegistry.h"

void LSavedValuesLibrary::VisitComponents(const FTomlNode& Components, const MComponentRegistry* Types, const FVisitor& Visit)
{
    for (const FString& Key : Components.GetKeysInOrder())
    {
        FValuePath Path;
        Path.Key = Key;
        const FComponentType* const Type = Types != nullptr ? Types->FindPartType(Key) : nullptr;
        VisitTable(Components[Key], &Path, Type != nullptr ? Type->Struct : nullptr, Type != nullptr, Visit);
    }
}

void LSavedValuesLibrary::VisitFile(const FTomlNode& Root, const MComponentRegistry* Types, const FVisitor& Visit)
{
    for (const FString& Key : Root.GetKeysInOrder())
    {
        FValuePath Path;
        Path.Key = Key;
        const FTomlNode Node = Root[Key];
        const FStructInfo* const Struct = Types != nullptr && Node.IsTable() ? Types->FindStruct(Key) : nullptr;
        if (Struct != nullptr)
        {
            VisitTable(Node, &Path, Struct, true, Visit);
        }
        else
        {
            VisitValue(Node, Path, nullptr, false, Visit);
        }
    }
}

void LSavedValuesLibrary::VisitTable(const FTomlNode& Table, const FValuePath* Outer, const FStructInfo* Struct, bool bKnownType, const FVisitor& Visit)
{
    for (const FString& Key : Table.GetKeysInOrder())
    {
        const FPropertyInfo* const Property = Struct == nullptr ? nullptr
            : Struct->Properties.FindByPredicate([&Key](const FPropertyInfo& Declared)
        {
            return Declared.Name == Key || (!Declared.Redirect.IsEmpty() && Declared.Redirect == Key);
        });
        FValuePath Path;
        Path.Outer = Outer;
        Path.Key = Key;
        VisitValue(Table[Key], Path, Property, bKnownType, Visit);
    }
}

void LSavedValuesLibrary::VisitValue(const FTomlNode& Node, const FValuePath& Path, const FPropertyInfo* Property, bool bKnownType, const FVisitor& Visit)
{
    if (Node.IsTable())
    {
        // A value of any type says which type it is of
        const FStructInfo* Struct = Property != nullptr ? Property->Struct : nullptr;
        bool bKnown = bKnownType;
        if (Property != nullptr && Property->Kind != nullptr)
        {
            const FString Name = Node[FKindEntry::TypeKey].GetString().Get(FString());
            const FKindEntry* const Entry = Property->Kind->Find(Name);
            Struct = Entry != nullptr ? Entry->Type->Struct : nullptr;
            bKnown = bKnownType && (Entry != nullptr || Name.IsEmpty());
        }
        VisitTable(Node, &Path, Struct, bKnown, Visit);
    }
    else if (Node.IsArray())
    {
        const FPropertyInfo* const Element = Property != nullptr && Property->List != nullptr ? &Property->List->Element : nullptr;
        const TArray<FTomlNode> Items = Node.GetItems();
        for (int32 Index = 0; Index < Items.Num(); ++Index)
        {
            FValuePath Item;
            Item.Outer = &Path;
            Item.Index = Index;
            VisitValue(Items[Index], Item, Element, bKnownType, Visit);
        }
    }
    else
    {
        Visit(FSavedValue(Node, Path, Property, bKnownType));
    }
}
