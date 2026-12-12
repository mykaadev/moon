#include "World/FWorldAssetKinds.h"

#include "Assets/MAssetKinds.h"

void FWorldAssetKinds::Register(MAssetKinds& Kinds)
{
    Kinds.Register({.Name = Scene, .Extensions = {"scene"}, .bFolderAsset = true, .Icon = EUIIcon::Map, .Hue = EUIHue::Blue, .Tone = EUITone::Accent, .Order = 0});
    Kinds.Register({.Name = Prefab, .Extensions = {"prefab"}, .bFolderAsset = true, .Icon = EUIIcon::Layers, .Hue = EUIHue::Cyan, .Tone = EUITone::Code, .Order = 1});
    Kinds.Register({.Name = Flipbook, .Extensions = {"flipbook"}, .Icon = EUIIcon::Film, .Hue = EUIHue::Teal, .Tone = EUITone::Ok, .Summary = "frames of a sprite sheet", .Order = 3});
}
