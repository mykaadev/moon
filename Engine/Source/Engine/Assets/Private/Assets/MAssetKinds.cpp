#include "Assets/MAssetKinds.h"

void MAssetKinds::RegisterAssets()
{
    Register({.Name = Texture, .Extensions = {"png"}, .Icon = EUIIcon::Image, .Hue = EUIHue::Green, .Tone = EUITone::Ok, .Order = 2});
    Register({.Name = Data, .Extensions = {"toml"}, .Icon = EUIIcon::Braces, .Hue = EUIHue::Amber, .Tone = EUITone::Normal, .Summary = "authored values", .Order = 6});
    Register({.Name = Mesh, .Extensions = {"gltf", "glb"}, .Icon = EUIIcon::Package, .Hue = EUIHue::Steel, .Tone = EUITone::Normal, .Summary = "a 3D model", .Order = 10});
}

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
