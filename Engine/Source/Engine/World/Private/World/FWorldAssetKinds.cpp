#include "World/FWorldAssetKinds.h"

#include "Assets/MAssetKinds.h"

void FWorldAssetKinds::Register(MAssetKinds& Kinds)
{
    Kinds.Register({.Name = Scene, .Extensions = {"scene"}, .bFolderAsset = true, .Icon = EUIIcon::Map, .Hue = EUIHue::Blue, .Order = 0});
    Kinds.Register({.Name = Prefab, .Extensions = {"prefab"}, .bFolderAsset = true, .Icon = EUIIcon::Layers, .Hue = EUIHue::Cyan, .Order = 1});
    Kinds.Register({.Name = Flipbook, .Extensions = {"flipbook"}, .Icon = EUIIcon::Film, .Hue = EUIHue::Teal, .Order = 3});
}
