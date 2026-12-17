#include "Assets/MAssetTypes.h"

const FAssetTypeDesc* MAssetTypes::FindByExtension(FStringView Extension) const
{
    for (const FAssetTypeDesc& Type : GetAll())
    {
        for (const FStringView Known : Type.Extensions)
        {
            if (Extension.Equals(Known, ECaseSensitivity::Insensitive))
            {
                return &Type;
            }
        }
    }
    return nullptr;
}

TArray<const FAssetTypeDesc*> MAssetTypes::GetSorted() const
{
    TArray<const FAssetTypeDesc*> Sorted;
    for (const FAssetTypeDesc& Type : GetAll())
    {
        Sorted.Add(&Type);
    }
    Sorted.StableSort([](const FAssetTypeDesc* Left, const FAssetTypeDesc* Right)
    {
        return Left->Order < Right->Order;
    });
    return Sorted;
}

TArray<FString> MAssetTypes::GetFileExtensions() const
{
    TArray<FString> Extensions;
    for (const FAssetTypeDesc* const Type : GetSorted())
    {
        for (const FStringView Extension : Type->Extensions)
        {
            if (!Type->bFolderAsset)
            {
                Extensions.Add(FString(Extension));
            }
        }
    }
    return Extensions;
}

void MAssetTypes::Validate(const MRegistries& /*Registries*/) const
{
    for (const FAssetTypeDesc& Type : GetAll())
    {
        for (const FStringView Extension : Type.Extensions)
        {
            const FAssetTypeDesc* const Owner = FindByExtension(Extension);
            ENGINE_CHECKF(Owner == &Type, "The asset types '{}' and '{}' both claim the extension '{}'.",
                Owner->Name.GetText(), Type.Name.GetText(), Extension);
        }
    }
}
