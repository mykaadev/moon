#include "GameUI/FGameUIAssetKinds.h"

#include "Assets/MAssetKinds.h"

void FGameUIAssetKinds::Register(MAssetKinds& Kinds)
{
    Kinds.Register({.Name = Font, .Extensions = {"ttf"}, .Icon = EUIIcon::Type, .Hue = EUIHue::Gray, .Order = 5});
    Kinds.Register({.Name = Widget, .Extensions = {"widget"}, .Icon = EUIIcon::LayoutPanelTop, .Hue = EUIHue::Pink, .Order = 8});
    Kinds.Register({.Name = Style, .Extensions = {"style"}, .Icon = EUIIcon::Palette, .Hue = EUIHue::Sand, .Order = 9});
}
