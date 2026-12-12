#include "World/FWorldAssetTypes.h"

#include "Assets/MAssetTypes.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FScene.h"

void FWorldAssetTypes::Register(MAssetTypes& AssetTypes)
{
    AssetTypes.Register({.Name = Scene, .Extensions = {FScene::FileExtension}, .bFolderAsset = true, .Icon = EUIIcon::Map, .Hue = EUIHue::Blue, .Tone = EUITone::Accent, .Order = 0});
    AssetTypes.Register({.Name = Prefab, .Extensions = {MPrefabLibrary::FileExtension}, .bFolderAsset = true, .Icon = EUIIcon::Layers, .Hue = EUIHue::Cyan, .Tone = EUITone::Code, .Order = 1});
    AssetTypes.Register({.Name = Flipbook, .Extensions = {"flipbook"}, .Icon = EUIIcon::Film, .Hue = EUIHue::Teal, .Tone = EUITone::Ok, .Summary = "frames of a sprite sheet", .Order = 3});
}
