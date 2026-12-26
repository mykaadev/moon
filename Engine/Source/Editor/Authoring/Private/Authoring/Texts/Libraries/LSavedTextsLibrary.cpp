#include "Authoring/Texts/Libraries/LSavedTextsLibrary.h"

#include "Assets/Types/AssetsTypes.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Authoring/Commands/Libraries/LSavedValuesLibrary.h"
#include "World/Registries/MComponentRegistry.h"

FFoundTexts LSavedTextsLibrary::FindInObject(FStringView Text, const MComponentRegistry& Types)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text);
    if (Root.IsError())
    {
        return MakeUnread(Root.GetError().Message);
    }
    FFoundTexts Found;
    const FTomlNode Header = (*Root)["Object"];
    FTextPlace Place;
    Place.Name = Header["Name"].GetString().Get(FString());
    Place.Entity = FEntityId::Parse(Header["Id"].GetString().Get(FString())).Get(FEntityId());
    const auto AddValue = [&Found, &Place](const FSavedValue& Value)
    {
        Add(Found, Value, Place, nullptr);
    };
    LSavedValuesLibrary::VisitComponents((*Root)["Components"], &Types, AddValue);

    // What an instance changes on the other entities of its prefab
    const FEntityId Instance = Place.Entity;
    const FString InstanceName = Place.Name;
    const FTomlNode Overrides = (*Root)["Overrides"];
    for (const FString& Path : Overrides.GetKeys())
    {
        Place.Entity = FEntityId::Derive(Instance, Path);
        Place.Name = Overrides[Path]["Name"].GetString().Get(InstanceName);
        LSavedValuesLibrary::VisitComponents(Overrides[Path]["Components"], &Types, AddValue);
    }
    return Found;
}

FFoundTexts LSavedTextsLibrary::FindInFile(FStringView Text, FStringView File, const FAssetTypeDesc& Type, const MComponentRegistry& Types)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text);
    if (Root.IsError())
    {
        return MakeUnread(Root.GetError().Message);
    }
    FFoundTexts Found;
    if (Type.GetTables)
    {
        const TResult<TArray<FAssetTable>> Tables = Type.GetTables(*Root, File);
        if (Tables.IsError())
        {
            return MakeUnread(Tables.GetError().Message);
        }
        for (const FAssetTable& Table : *Tables)
        {
            LSavedValuesLibrary::VisitTable(Table.Table, nullptr, Table.Struct, Table.Struct != nullptr, [&Found, &Table](const FSavedValue& Value)
            {
                FTextPlace Place;
                Place.Name = Table.Name;
                Add(Found, Value, Place, &Table);
            });
        }
        return Found;
    }

    // A table of a data asset is a struct of some module; the tables of other types are their own
    const bool bData = Type.Name == FAssetsAssetTypes::Data;
    LSavedValuesLibrary::VisitFile(*Root, &Types, [&Found, bData](const FSavedValue& Value)
    {
        if (Value.bKnownType || bData)
        {
            Add(Found, Value, FTextPlace(), nullptr);
        }
    });
    return Found;
}

FFoundTexts LSavedTextsLibrary::MakeUnread(FString Message)
{
    FFoundTexts Found;
    FTextProblem& Problem = Found.Problems.Emplace();
    Problem.Message = MoveTemp(Message);
    Problem.bUnread = true;
    return Found;
}

void LSavedTextsLibrary::Add(FFoundTexts& Found, const FSavedValue& Value, const FTextPlace& Place, const FAssetTable* Table)
{
    const bool bText = Value.Property != nullptr && !Value.Property->LocalizedCategory.IsEmpty();
    if (!bText && Value.bKnownType)
    {
        return;
    }
    const FString Words = Value.Node.GetString().Get(FString());
    if (Words.IsEmpty())
    {
        return;
    }
    FTextPlace Whole = Place;
    Whole.Property = Value.Path.ToText(true);
    if (Table != nullptr && Whole.Property == Table->MainProperty)
    {
        Whole.Property.Clear();
    }
    if (!bText)
    {
        Found.Unknown.Add(FUnknownText(Words, MoveTemp(Whole)));
        return;
    }
    const FString& Category = Table != nullptr && !Table->Category.IsEmpty() ? Table->Category : Value.Property->LocalizedCategory;
    Found.Texts.Add(FFoundText(FString(), Category, Words, MoveTemp(Whole)));
}
