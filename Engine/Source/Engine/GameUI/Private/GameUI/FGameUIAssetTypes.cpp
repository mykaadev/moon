#include "GameUI/FGameUIAssetTypes.h"

#include "Assets/MAssetTypes.h"

void FGameUIAssetTypes::Register(MAssetTypes& AssetTypes)
{
    AssetTypes.Register({.Name = Font, .Extensions = {"ttf"}, .Icon = EUIIcon::Type, .Hue = EUIHue::Gray, .Summary = "TrueType font", .Order = 5});
    AssetTypes.Register({.Name = Widget, .Extensions = {"widget"}, .Icon = EUIIcon::LayoutPanelTop, .Hue = EUIHue::Pink, .Tone = EUITone::Special, .Summary = "a screen of game UI", .Order = 8});
    AssetTypes.Register({.Name = Style, .Extensions = {"style"}, .Icon = EUIIcon::Palette, .Hue = EUIHue::Sand, .Tone = EUITone::Special, .Summary = "fonts and colors for game UI", .Order = 9});
}
