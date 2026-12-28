#include "Authoring/Commands/Objects/MAssetMentions.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LIdSearchLibrary.h"

bool MAssetMentions::MayMention(FAssetId Holder, TArrayView<const FAssetId> Ids) const
{
    const TArray<FAssetId>* const Found = Mentioned.Find(Holder);
    return Found == nullptr || Found->ContainsByPredicate([&Ids](FAssetId Id) { return Ids.Contains(Id); });
}

void MAssetMentions::Keep(FAssetId Holder, TArrayView<const FString> Texts)
{
    TSet<FAssetId> Found;
    for (const FString& Text : Texts)
    {
        for (const FAssetId Id : LIdSearchLibrary::FindAssetIds(Text))
        {
            Found.Add(Id);
        }
    }
    TArray<FAssetId> Ids;
    for (const FAssetId Id : Found)
    {
        Ids.Add(Id);
    }
    Mentioned.Add(Holder, MoveTemp(Ids));
}

void MAssetMentions::ForgetChanged(const MAssetRegistry& Assets)
{
    for (const FAssetId Changed : Assets.GetChangedAssets(Changes))
    {
        Mentioned.Remove(Changed);
    }
    Changes = Assets.GetChangeCount();
}
