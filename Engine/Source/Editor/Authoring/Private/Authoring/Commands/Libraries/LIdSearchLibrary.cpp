#include "Authoring/Commands/Libraries/LIdSearchLibrary.h"

#include "Authoring/Commands/Libraries/LSavedValuesLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"
#include "World/Registries/MComponentRegistry.h"

TResult<TArray<FFoundId>> LIdSearchLibrary::FindInObject(FStringView Text, EPropertyType Kind, const MComponentRegistry* Types)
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
    const auto Add = [&Search](const FSavedValue& Value)
    {
        AddId(Search, Value);
    };
    LSavedValuesLibrary::VisitComponents((*Root)["Components"], Types, Add);

    // What an instance changes on the other entities of its prefab
    const FTomlNode Overrides = (*Root)["Overrides"];
    for (const FString& Path : Overrides.GetKeys())
    {
        LSavedValuesLibrary::VisitComponents(Overrides[Path]["Components"], Types, Add);
    }
    const FString Name = Header["Name"].GetString().Get(FString());
    for (FFoundId& Found : Search.Found)
    {
        Found.ObjectName = Name;
    }
    return MoveTemp(Search.Found);
}

TResult<TArray<FFoundId>> LIdSearchLibrary::FindInFile(FStringView Text, const MComponentRegistry* Types)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text);
    ENGINE_RETURN_IF_ERROR(Root);
    FSearch Search;
    LSavedValuesLibrary::VisitFile(*Root, Types, [&Search](const FSavedValue& Value)
    {
        AddId(Search, Value);
    });
    return MoveTemp(Search.Found);
}

void LIdSearchLibrary::AddId(FSearch& Search, const FSavedValue& Value)
{
    if (Value.Property != nullptr && Value.Property->Type != Search.Kind)
    {
        return;
    }

    // Only an id needs the text of its path, and all elements of a list are one field
    if (Value.Node.GetString().IsSet())
    {
        AddId(Search, Value.Node, Value.Path.ToText(false));
    }
}

void LIdSearchLibrary::AddId(FSearch& Search, const FTomlNode& Node, const FString& Field)
{
    const TOptional<FString> Text = Node.GetString();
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

TArray<FAssetId> LIdSearchLibrary::FindAssetIds(TArrayView<const uint8> Bytes)
{
    // An id is 36 letters with a dash at four places, wherever it is
    static constexpr int32 Length = 36;
    TArray<FAssetId> Ids;
    const char* const Text = reinterpret_cast<const char*>(Bytes.GetData());
    for (int32 At = 8; At + Length - 8 <= Bytes.Num(); ++At)
    {
        if (Text[At] == '-' && Text[At + 5] == '-' && Text[At + 10] == '-' && Text[At + 15] == '-')
        {
            if (const TOptional<FAssetId> Id = FAssetId::Parse(FStringView(Text + At - 8, Length)); Id.IsSet())
            {
                Ids.AddUnique(Id.GetValue());
            }
        }
    }
    return Ids;
}

TArray<FAssetId> LIdSearchLibrary::FindAssetIds(FStringView Text)
{
    return FindAssetIds(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Text.GetData()), Text.Len()));
}
