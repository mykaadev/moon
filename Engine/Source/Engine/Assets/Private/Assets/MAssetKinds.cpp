#include "Assets/MAssetKinds.h"

const FAssetKindDesc* MAssetKinds::FindByExtension(FStringView Extension) const
{
    for (const FAssetKindDesc& Kind : GetAll())
    {
        for (const FStringView Known : Kind.Extensions)
        {
            if (Extension.Equals(Known, ECaseSensitivity::Insensitive))
            {
                return &Kind;
            }
        }
    }
    return nullptr;
}

TArray<const FAssetKindDesc*> MAssetKinds::GetSorted() const
{
    TArray<const FAssetKindDesc*> Sorted;
    for (const FAssetKindDesc& Kind : GetAll())
    {
        Sorted.Add(&Kind);
    }
    Sorted.StableSort([](const FAssetKindDesc* Left, const FAssetKindDesc* Right)
    {
        return Left->Order < Right->Order;
    });
    return Sorted;
}

void MAssetKinds::Validate(const MRegistries& /*Registries*/) const
{
    for (const FAssetKindDesc& Kind : GetAll())
    {
        for (const FStringView Extension : Kind.Extensions)
        {
            const FAssetKindDesc* const Owner = FindByExtension(Extension);
            ENGINE_CHECKF(Owner == &Kind, "The asset kinds '{}' and '{}' both claim the extension '{}'.",
                Owner->Name.GetText(), Kind.Name.GetText(), Extension);
        }
    }
}
