#include "GameUI/Types/FGameUIAssetTypes.h"

#include "Assets/Registries/MAssetTypeRegistry.h"
#include "GameUI/Libraries/LWidgetFileLibrary.h"
#include "GameUI/Registries/MWidgetTypeRegistry.h"

void FGameUIAssetTypes::Register(MAssetTypeRegistry& AssetTypes, const MWidgetTypeRegistry& WidgetTypes)
{
    FAssetTypeDesc FontDesc;
    FontDesc.Name = Font;
    FontDesc.Extensions = {"ttf"};
    FontDesc.Icon = EUIIcon::Type;
    FontDesc.Hue = EUIHue::Gray;
    FontDesc.Summary = "TrueType font";
    FontDesc.Order = 5;
    AssetTypes.Register(FontDesc);

    FAssetTypeDesc WidgetDesc;
    WidgetDesc.Name = Widget;
    WidgetDesc.Extensions = {"widget"};
    WidgetDesc.bTextReferences = true;
    WidgetDesc.Icon = EUIIcon::LayoutPanelTop;
    WidgetDesc.Hue = EUIHue::Pink;
    WidgetDesc.Tone = EUITone::Special;
    WidgetDesc.Summary = "a screen of game UI";
    WidgetDesc.Order = 8;
    WidgetDesc.NewText = FStringView("[Widget]\n");
    WidgetDesc.GetTables = [&WidgetTypes](const FTomlNode& Root, FStringView File)
    {
        return LWidgetFileLibrary::GetTables(Root, File, WidgetTypes);
    };
    WidgetDesc.GetTableTypes = [&WidgetTypes]()
    {
        return WidgetTypes.GetStructs();
    };
    AssetTypes.Register(WidgetDesc);

    FAssetTypeDesc StyleDesc;
    StyleDesc.Name = Style;
    StyleDesc.Extensions = {"style"};
    StyleDesc.bTextReferences = true;
    StyleDesc.Icon = EUIIcon::Palette;
    StyleDesc.Hue = EUIHue::Sand;
    StyleDesc.Tone = EUITone::Special;
    StyleDesc.Summary = "fonts and colors for game UI";
    StyleDesc.Order = 9;
    StyleDesc.NewText = FStringView("[[Style]]\nName = \"Text\"\n");
    AssetTypes.Register(StyleDesc);
}
