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

TResult<MStructObject> LAssetValuesLibrary::Parse(
    const MAssetRegistry& Assets, const MComponentRegistry& Types, const FAssetEntry& Entry, FStringView Text)
{
    const FString Name = MAssetRegistry::GetDisplayName(Entry);
    const FAssetTypeDesc* const Type = Assets.GetAssetTypes().FindDesc(Entry.Type);
    const FStructInfo* Struct = Type != nullptr ? Type->Struct : nullptr;
    if (Struct == nullptr && Entry.Type == FAssetsAssetTypes::Data)
    {
        const TResult<const FStructInfo*> Held = LDataFilesLibrary::FindStruct(Types, Text, Name);
        ENGINE_RETURN_IF_ERROR(Held);
        Struct = *Held;
    }
    if (Struct == nullptr)
    {
        return MakeError("'{}' is a {}, whose values have a form of their own. Its own window changes them.", Name,
            Type != nullptr ? Type->GetNoun() : FString(Entry.Type.GetText()));
    }
    MStructObject Values = MStructObject(*Struct);
    ENGINE_RETURN_IF_ERROR(LDataFilesLibrary::Read(*Struct, Values.Get(), Text, Name));
    return Values;
}
