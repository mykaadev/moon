#include "Assets/FAssetsAssetKinds.h"

#include "Assets/MAssetKinds.h"

void FAssetsAssetKinds::Register(MAssetKinds& Kinds)
{
    Kinds.Register({.Name = Texture, .Extensions = {"png"}, .Icon = EUIIcon::Image, .Hue = EUIHue::Green, .Tone = EUITone::Ok, .Order = 2});
    Kinds.Register({.Name = Data, .Extensions = {"toml"}, .bTextReferences = true, .Icon = EUIIcon::Braces, .Hue = EUIHue::Amber, .Tone = EUITone::Normal, .Summary = "authored values", .Order = 6});
    Kinds.Register({.Name = Mesh, .Extensions = {"gltf", "glb"}, .Icon = EUIIcon::Package, .Hue = EUIHue::Steel, .Tone = EUITone::Normal, .Summary = "a 3D model", .Order = 10});
}
