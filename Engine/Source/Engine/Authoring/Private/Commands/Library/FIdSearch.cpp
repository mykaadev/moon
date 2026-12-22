#include "Commands/Library/FIdSearch.h"

#include "Components/MComponentRegistry.h"
#include "Reflection/Data/FKindInfo.h"
#include "Toml/FTomlNode.h"

TResult<TArray<FFoundId>> FIdSearch::FindInObject(FStringView Text, EPropertyType Kind, const MComponentRegistry* Types)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text);
    ENGINE_RETURN_IF_ERROR(Root);

    // Of the header only the prefab names an asset
    FSearch Search;
    Search.Kind = Kind;
    const FTomlNode Header = (*Root)["Object"];
    if (Kind == EPropertyType::AssetId)
    {
        AddId(Search, Header["Prefab"], "Prefab");
    }
    AddComponents(Search, (*Root)["Components"], Types);

    // What an instance changes on the other entities of its prefab
    const FTomlNode Overrides = (*Root)["Overrides"];
    for (const FString& Path : Overrides.GetKeys())
    {
        AddComponents(Search, Overrides[Path]["Components"], Types);
    }
    const FString Name = Header["Name"].GetString().Get(FString());
    for (FFoundId& Found : Search.Found)
    {
        Found.ObjectName = Name;
    }
    return MoveTemp(Search.Found);
}

TResult<TArray<FFoundId>> FIdSearch::FindInFile(FStringView Text, const MComponentRegistry* Types)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text);
    ENGINE_RETURN_IF_ERROR(Root);
    FSearch Search;
    for (const FString& Key : Root->GetKeys())
    {
        const FTomlNode Value = (*Root)[Key];
        if (Value.IsTable())
        {
            AddTable(Search, Value, Key, Types != nullptr ? Types->FindStruct(Key) : nullptr);
        }
        else
        {
            AddValue(Search, Value, Key, nullptr);
        }
    }
    return MoveTemp(Search.Found);
}

void FIdSearch::AddComponents(FSearch& Search, const FTomlNode& Table, const MComponentRegistry* Types)
{
    for (const FString& Key : Table.GetKeys())
    {
        const FComponentType* const Type = Types != nullptr ? Types->FindPartType(Key) : nullptr;
        AddTable(Search, Table[Key], Key, Type != nullptr ? Type->Struct : nullptr);
    }
}

void FIdSearch::AddTable(FSearch& Search, const FTomlNode& Table, const FString& Field, const FStructInfo* Struct)
{
    for (const FString& Key : Table.GetKeys())
    {
        const FPropertyInfo* const Property = Struct == nullptr ? nullptr
            : Struct->Properties.FindByPredicate([&Key](const FPropertyInfo& Declared)
        {
            return Declared.Name == Key || (!Declared.Redirect.IsEmpty() && Declared.Redirect == Key);
        });
        AddValue(Search, Table[Key], FString::Format("{}.{}", Field, Key), Property);
    }
}

void FIdSearch::AddValue(FSearch& Search, const FTomlNode& Value, const FString& Field, const FPropertyInfo* Property)
{
    if (Value.IsTable())
    {
        // A value of any type says which type it is of
        const FStructInfo* Struct = Property != nullptr ? Property->Struct : nullptr;
        if (Property != nullptr && Property->Kind != nullptr)
        {
            const FKindEntry* const Entry = Property->Kind->Find(Value[FKindEntry::TypeKey].GetString().Get(FString()));
            Struct = Entry != nullptr ? Entry->Type->Struct : nullptr;
        }
        AddTable(Search, Value, Field, Struct);
    }
    else if (Value.IsArray())
    {
        const FPropertyInfo* const Element = Property != nullptr && Property->List != nullptr ? &Property->List->Element : nullptr;
        for (const FTomlNode& Item : Value.GetItems())
        {
            AddValue(Search, Item, Field, Element);
        }
    }
    else if (Property == nullptr || Property->Type == Search.Kind)
    {
        AddId(Search, Value, Field);
    }
}

void FIdSearch::AddId(FSearch& Search, const FTomlNode& Value, const FString& Field)
{
    const TOptional<FString> Text = Value.GetString();
    const TOptional<FGuid> Id = Text.IsSet() ? FGuid::Parse(*Text) : TOptional<FGuid>();
    if (!Id.IsSet() || !Id->IsValid())
    {
        return;
    }
    const bool bFound = Search.Found.ContainsByPredicate([&Id, &Field](const FFoundId& Other)
    {
        return Other.Id == *Id && Other.Field == Field;
    });
    if (!bFound)
    {
        Search.Found.Add(FFoundId(*Id, Field, FString()));
    }
}
