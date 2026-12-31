#include "Authoring/Assets/Libraries/LAssetValuesLibrary.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Authoring/Transactions/Objects/MHistory.h"
#include "Core/Reflection/Libraries/LPropertyIdsLibrary.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"
#include "World/Registries/MComponentRegistry.h"

TResult<MStructObject> LAssetValuesLibrary::Read(const MAssetRegistry& Assets, const MComponentRegistry& Types, FAssetId Asset)
{
    const FAssetEntry* const Entry = Assets.FindAsset(Asset);
    if (Entry == nullptr)
    {
        return MakeError("The asset is gone.");
    }
    const TResult<FString> Text = LFileEditsLibrary::ReadPart(Entry->File, false);
    ENGINE_RETURN_IF_ERROR(Text);
    return Parse(Assets, Types, *Entry, *Text);
}

TResult<void> LAssetValuesLibrary::Change(MHistory& History, MAssetRegistry& Assets, const MComponentRegistry& Types,
    FStringView Title, FAssetId Asset, const TFunction<TResult<void>(const MStructObject& Values)>& Edit)
{
    const FAssetEntry* const Entry = Assets.FindAsset(Asset);
    if (Entry == nullptr)
    {
        return MakeError("The asset is gone.");
    }
    const TResult<FString> Saved = LFileEditsLibrary::ChangeAsset(
        History, Assets, Title, Asset, Entry->Type, [&Assets, &Types, Entry, &Edit](const FString& Before) -> TResult<FString>
    {
        const TResult<MStructObject> Values = Parse(Assets, Types, *Entry, Before);
        ENGINE_RETURN_IF_ERROR(Values);
        ENGINE_RETURN_IF_ERROR(Edit(*Values));
        LPropertyIdsLibrary::Fill(*Values->GetStruct(), Values->Get());
        return LDataFilesLibrary::Write(*Values->GetStruct(), Values->Get(), Before);
    });
    ENGINE_RETURN_IF_ERROR(Saved);
    return {};
}

TResult<const FStructInfo*> LAssetValuesLibrary::FindStruct(
    const MAssetRegistry& Assets, const MComponentRegistry& Types, FName Type, FStringView Text, FStringView Name)
{
    // All files of such a type hold the same one; a data file names its own
    const FAssetTypeDesc* const Desc = Assets.GetAssetTypes().FindDesc(Type);
    if (Desc != nullptr && Desc->Struct != nullptr)
    {
        return Desc->Struct;
    }
    if (Type == FAssetsAssetTypes::Data)
    {
        return LDataFilesLibrary::FindStruct(Types, Text, Name);
    }
    return MakeError("'{}' is a {}, whose values have a form of their own. Its own window changes them.", Name,
        Desc != nullptr ? Desc->GetNoun() : FString(Type.GetText()));
}

TResult<MStructObject> LAssetValuesLibrary::Parse(
    const MAssetRegistry& Assets, const MComponentRegistry& Types, const FAssetEntry& Entry, FStringView Text)
{
    const FString Name = MAssetRegistry::GetDisplayName(Entry);
    const TResult<const FStructInfo*> Struct = FindStruct(Assets, Types, Entry.Type, Text, Name);
    ENGINE_RETURN_IF_ERROR(Struct);
    MStructObject Values = MStructObject(**Struct);
    ENGINE_RETURN_IF_ERROR(LDataFilesLibrary::Read(**Struct, Values.Get(), Text, Name));
    return Values;
}
