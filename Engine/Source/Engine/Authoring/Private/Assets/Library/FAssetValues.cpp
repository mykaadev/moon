#include "Assets/Library/FAssetValues.h"

#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Components/MComponentRegistry.h"
#include "DataFiles/Library/FDataFiles.h"
#include "Reflection/Library/FPropertyIds.h"
#include "Transactions/Library/FFileEdits.h"

TResult<MStructObject> FAssetValues::Read(const MAssetRegistry& Assets, const MComponentRegistry& Types, FAssetId Asset)
{
    const FAssetEntry* const Entry = Assets.FindAsset(Asset);
    if (Entry == nullptr)
    {
        return MakeError("The asset is gone.");
    }
    const TResult<FString> Text = FFileEdits::ReadPart(Entry->File, false);
    ENGINE_RETURN_IF_ERROR(Text);
    return Parse(Assets, Types, *Entry, *Text);
}

TResult<void> FAssetValues::Change(MTransactions& Transactions, MAssetRegistry& Assets, const MComponentRegistry& Types,
    FStringView Title, FAssetId Asset, const TFunction<TResult<void>(const MStructObject& Values)>& Edit)
{
    const FAssetEntry* const Entry = Assets.FindAsset(Asset);
    if (Entry == nullptr)
    {
        return MakeError("The asset is gone.");
    }
    const TResult<FString> Saved = FFileEdits::ChangeAsset(
        Transactions, Assets, Title, Asset, Entry->Type, [&Assets, &Types, Entry, &Edit](const FString& Before) -> TResult<FString>
    {
        const TResult<MStructObject> Values = Parse(Assets, Types, *Entry, Before);
        ENGINE_RETURN_IF_ERROR(Values);
        ENGINE_RETURN_IF_ERROR(Edit(*Values));
        FPropertyIds::Fill(*Values->GetStruct(), Values->Get());
        return FDataFiles::Write(*Values->GetStruct(), Values->Get(), Before);
    });
    ENGINE_RETURN_IF_ERROR(Saved);
    return {};
}

TResult<MStructObject> FAssetValues::Parse(
    const MAssetRegistry& Assets, const MComponentRegistry& Types, const FAssetEntry& Entry, FStringView Text)
{
    const FString Name = MAssetRegistry::GetDisplayName(Entry);
    const FAssetTypeDesc* const Type = Assets.GetAssetTypes().FindDesc(Entry.Type);
    const FStructInfo* Struct = Type != nullptr ? Type->Struct : nullptr;
    if (Struct == nullptr && Entry.Type == FAssetsAssetTypes::Data)
    {
        const TResult<const FStructInfo*> Held = FDataFiles::FindStruct(Types, Text, Name);
        ENGINE_RETURN_IF_ERROR(Held);
        Struct = *Held;
    }
    if (Struct == nullptr)
    {
        return MakeError("'{}' is a {}, whose values have a form of their own. Its own window changes them.", Name,
            Type != nullptr ? Type->GetNoun() : FString(Entry.Type.GetText()));
    }
    MStructObject Values = MStructObject(*Struct);
    ENGINE_RETURN_IF_ERROR(FDataFiles::Read(*Struct, Values.Get(), Text, Name));
    return Values;
}
