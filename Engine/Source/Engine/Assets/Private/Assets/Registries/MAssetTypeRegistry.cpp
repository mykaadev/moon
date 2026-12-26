#include "Assets/Registries/MAssetTypeRegistry.h"

const FAssetTypeDesc* MAssetTypeRegistry::FindByExtension(FStringView Extension) const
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

bool MAssetTypeRegistry::IsA(FName Type, FName Base) const
{
    if (Type == Base)
    {
        return true;
    }
    const FAssetTypeDesc* const Desc = FindDesc(Type);
    return Desc != nullptr && !Desc->Base.IsEmpty() && IsA(Desc->Base, Base);
}

TArray<const FAssetTypeDesc*> MAssetTypeRegistry::GetSorted() const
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

TArray<FString> MAssetTypeRegistry::GetFileExtensions() const
{
    TArray<FString> Extensions;
    for (const FAssetTypeDesc* const Type : GetSorted())
    {
        for (const FStringView Extension : Type->Extensions)
        {
            Extensions.Add(FString(Extension));
        }
    }
    return Extensions;
}

void MAssetTypeRegistry::Validate(const MRegistries& /*Registries*/) const
{
    for (const FAssetTypeDesc& Type : GetAll())
    {
        ENGINE_CHECKF(Type.Base.IsEmpty() || (Type.Base != Type.Name && FindDesc(Type.Base) != nullptr),
            "The asset type '{}' is a kind of '{}', which no linked module registers.", Type.Name.GetText(), Type.Base.GetText());
        for (const FStringView Extension : Type.Extensions)
        {
            const FAssetTypeDesc* const Owner = FindByExtension(Extension);
            ENGINE_CHECKF(Owner == &Type, "The asset types '{}' and '{}' both claim the extension '{}'.",
                Owner->Name.GetText(), Type.Name.GetText(), Extension);
        }
    }
}
