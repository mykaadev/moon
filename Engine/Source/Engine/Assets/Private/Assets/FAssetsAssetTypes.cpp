#include "Assets/FAssetsAssetTypes.h"

#include "Assets/MAssetTypes.h"

void FAssetsAssetTypes::Register(MAssetTypes& AssetTypes)
{
    AssetTypes.Register({.Name = Texture, .Extensions = {"png"}, .Icon = EUIIcon::Image, .Hue = EUIHue::Green, .Tone = EUITone::Ok, .Order = 2});
    AssetTypes.Register({.Name = Data, .Extensions = {"toml"}, .bTextReferences = true, .Icon = EUIIcon::Braces, .Hue = EUIHue::Amber, .Tone = EUITone::Normal, .Summary = "authored values", .Order = 6});
    AssetTypes.Register({.Name = Mesh, .Extensions = {"gltf", "glb"}, .Icon = EUIIcon::Package, .Hue = EUIHue::Steel, .Tone = EUITone::Normal, .Summary = "a 3D model", .Order = 10});
}
