#include "GameUI/FGameUIAssetKinds.h"

#include "Assets/MAssetKinds.h"

void FGameUIAssetKinds::Register(MAssetKinds& Kinds)
{
    Kinds.Register({.Name = Font, .Extensions = {"ttf"}, .Icon = EUIIcon::Type, .Hue = EUIHue::Gray, .Summary = "TrueType font", .Order = 5});
    Kinds.Register({.Name = Widget, .Extensions = {"widget"}, .Icon = EUIIcon::LayoutPanelTop, .Hue = EUIHue::Pink, .Tone = EUITone::Special, .Summary = "a screen of game UI", .Order = 8});
    Kinds.Register({.Name = Style, .Extensions = {"style"}, .Icon = EUIIcon::Palette, .Hue = EUIHue::Sand, .Tone = EUITone::Special, .Summary = "fonts and colors for game UI", .Order = 9});
}
